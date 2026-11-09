# KIDE remote account service

Minimal Go + PostgreSQL + Caddy deployment for the KIDE account service.

The server does **not** compile C++ or run online judging. KIDE clients keep
local compilation/running and continue to use the existing third-party OJ for
submissions.

## Security model

- Docker images come from `public.ecr.aws/docker/library/*` because Docker Hub
  is not reachable from this ECS network.
- PostgreSQL has no host port and is reachable only over the Compose `internal`
  network.
- The API has no host port. Caddy listens only on `127.0.0.1:8443`.
- There is **no public HTTPS endpoint without a domain**. Caddy uses its local
  CA (`tls internal`) and is reached through an SSH tunnel for verification.
  Do not send real account passwords over this internal-CA endpoint from a
  public client.
- After a real domain is available, switch to `Caddyfile.public.example` and a
  public Compose override. Caddy will then obtain a publicly trusted
  certificate; never use `-k`/`InsecureSkipVerify` in a client.
- Secrets live in `/opt/kide/.env` with mode `0600`; never commit that file.
- SSH sshd configuration is intentionally unchanged so the Alibaba Workbench
  recovery path remains available.

## Layout

```
deploy/
  compose.yaml
  Caddyfile                    # internal CA, loopback only
  Caddyfile.public.example     # future real-domain TLS
  .env.example
server/
  cmd/kide-api/
  internal/...                 # API, storage, auth, config
  internal/pq/                 # vendored pure-Go PostgreSQL driver
  Dockerfile
```

## First deployment

On the server as `kide-deploy`:

```bash
sudo install -d -o kide-deploy -g kide-deploy /opt/kide
# copy deploy/ and server/ into /opt/kide
cd /opt/kide/deploy
umask 077
if [ ! -f .env ]; then
  pw="$(openssl rand -hex 32)"
  cat > .env <<EOF
POSTGRES_DB=kide
POSTGRES_USER=kide
POSTGRES_PASSWORD=$pw
KIDE_DATABASE_URL=postgres://kide:$pw@db:5432/kide?sslmode=disable
KIDE_SESSION_TTL=720h
EOF
fi
docker compose up -d --build
docker compose ps
```

The Compose API image is built locally from `server/`; no Go toolchain is
installed on the host.

## Verify through SSH only

From Windows:

```powershell
ssh -N -L 8443:127.0.0.1:8443 `
  -i "$env:USERPROFILE\.ssh\kide_dsh_ed25519" `
  -o IdentitiesOnly=yes kide-deploy@47.93.142.205
```

Caddy listens internally for both `kide.internal` and `localhost`.  The
localhost SAN lets the Qt client verify TLS through the tunnel without
editing the Windows hosts file:

On the server, export Caddy's local CA certificate without exposing any
private key:

```bash
cd /opt/kide/deploy
docker compose cp caddy:/data/caddy/pki/authorities/local/root.crt ./kide-local-ca.crt
```

Copy that public CA certificate to the test machine and verify TLS explicitly:

```powershell
curl.exe --cacert .\kide-local-ca.crt `
  https://localhost:8443/healthz
```

The Qt client uses the same CA file and verifies the `localhost` certificate;
it never disables certificate or hostname validation.  The development build
accepts only `localhost`, loopback, and `kide.internal` API hosts by default;
setting any other host requires the explicit
`KIDE_ACCOUNT_API_ALLOW_OVERRIDE=1` development opt-in.  A future public
release must use the official production host rather than a user-supplied URL.

The API intentionally does not bind a public port; `ss -ltnp` should show
only SSH 22 and `127.0.0.1:8443`.

## API

All request bodies are JSON. Authenticated endpoints use
`Authorization: Bearer <opaque-token>`.

| Method | Path | Description |
| --- | --- | --- |
| GET | `/healthz` | database-backed readiness |
| POST | `/v1/auth/register` | create account and return a session |
| POST | `/v1/auth/login` | login and return a session |
| GET | `/v1/auth/me` | current user |
| POST | `/v1/auth/logout` | revoke current session |
| GET | `/v1/account/data` | future sync payload |
| PUT | `/v1/account/data` | future sync payload, max 1 MiB |

Register body:

```json
{"username":"alice_01","password":"a-long-password"}
```

Passwords are PBKDF2-HMAC-SHA256 (600,000 iterations) with random salts.
Sessions are opaque random tokens; only SHA-256 token digests are stored.
Login/register are rate limited per client address.

## Client configuration

The KIDE client reads `KIDE_ACCOUNT_API_BASE_URL` from the environment, or
the `kideAccount/apiBaseUrl` client setting, and accepts **HTTPS only**. A
local CA can be supplied through `KIDE_ACCOUNT_API_CA_FILE` for
the SSH-tunnel test. The default is empty so a client cannot accidentally
send credentials to an unconfigured/insecure endpoint.

Example for the SSH-tunnel test:

```powershell
$env:KIDE_ACCOUNT_API_BASE_URL = "https://localhost:8443"
$env:KIDE_ACCOUNT_API_CA_FILE = "D:\path\to\kide-local-ca.crt"
```

For production, set the base URL to the future HTTPS domain and use the
system trust store. Never set it to plain HTTP.

## Future public domain

1. Point a DNS A record at `47.93.142.205`.
2. Copy `Caddyfile.public.example` to `Caddyfile.public`, set
   `KIDE_DOMAIN` in `.env`, and use the supplied public override:

   ```bash
   docker compose -f compose.yaml -f compose.public.yaml up -d
   ```

3. Allow the Caddy container outbound access for ACME and inbound 80/443 in
   the cloud security group.
4. Verify with the domain's publicly trusted certificate; do not disable TLS
   verification.
5. Update KIDE's `KIDE_ACCOUNT_API_BASE_URL` to the HTTPS domain.

## Local automatic backup

`backup.sh` creates a verified PostgreSQL custom dump under
`/opt/kide/backups`, keeps 14 days, and appends a success line to
`backup.log`.  It is installed as a systemd timer at 03:15 local time with a
random delay:

```bash
systemctl list-timers kide-backup.timer
systemctl status kide-backup.service
/opt/kide/deploy/backup.sh       # optional manual run
```

The backup is verified with `pg_restore --list` before it is promoted.
The migration and post-migration dumps can be restored into an isolated
PostgreSQL container; a production restore drill must be performed before any
real user data is entrusted to the service.

**Limitations:** backups are local to the same ECS and are not encrypted or
copied to external object storage.  The timer therefore provides recoverability
against an accidental migration/query but not against loss of the ECS itself.
An encrypted off-host copy is still a P1 item for production disaster
recovery.

## Operations

```bash
cd /opt/kide/deploy
docker compose ps
docker compose logs --tail=100 api
docker compose logs --tail=100 caddy
docker compose exec -T db pg_isready -U kide -d kide
```

Never print `.env`, database passwords, private keys, or full session tokens
in shell output, logs, tickets, or commits.
