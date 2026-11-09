# KIDE public account service

Go + PostgreSQL + Caddy deployment for the KIDE account API.

The server does **not** compile C++ or run online judging. The KIDE client keeps
local compilation/running and continues to use the existing third-party OJ for
submissions.

## Production endpoint

- Public HTTPS: `https://api.kide-dev.com.cn`
- Public IP: `47.93.142.205`
- API paths: `/v1/auth/register`, `/v1/auth/login`, `/v1/auth/me`,
  `/v1/auth/logout`
- Caddy is the only public listener. PostgreSQL and the Go API have no host
  ports and stay on the internal Compose network.
- TLS is obtained and renewed automatically by Caddy from a publicly trusted
  ACME CA (Let's Encrypt). The old `kide.internal` local CA is only for the
  loopback-only tunnel test and must never be used by a public release.

## Security model

- PostgreSQL is reachable only over the Compose `internal` network.
- The API has no host port. Only Caddy publishes ports 80 and 443.
- Port 8443 is bound to `127.0.0.1` only for internal regression tests.
- Public traffic is HTTPS only; port 80 exists only for ACME HTTP-01 and
  redirects to HTTPS.
- Caddy overwrites `X-Forwarded-For` with the actual remote address; the API
  only trusts that header from the private Docker proxy network. A forged XFF
  or `Forwarded` header cannot bypass per-IP rate limiting.
- Caddy access logging redacts `Authorization` and does not log request bodies,
  passwords, or tokens.
- Secrets live in `/opt/kide/deploy/.env` with mode `0600`; never commit it.
- SSH/sshd is intentionally unchanged so the Alibaba Workbench recovery path
  remains available. Do not open PostgreSQL, the Go API, Docker API, or 8443 to
  the Internet.

## Layout

```text
deploy/
  compose.yaml
  compose.public.yaml       # public ports 80/443, Caddyfile.public
  Caddyfile                 # loopback internal CA (rollback/tunnel test)
  Caddyfile.public          # production API + loopback internal site
  Caddyfile.public.example  # generic example retained for reference
  backup.sh                 # verified local PostgreSQL dump
  kide-backup.service
  kide-backup.timer
  .env.example
server/
  cmd/kide-api/
  internal/...              # API, storage, auth, config
  internal/pq/              # vendored pure-Go PostgreSQL driver
  Dockerfile
```

## Deploy / update

On the server as `kide-deploy`:

```bash
cd /opt/kide/deploy
docker compose -f compose.yaml -f compose.public.yaml up -d
docker compose -f compose.yaml -f compose.public.yaml ps
```

The public override replaces the Caddy ports and Caddyfile, while keeping the
same PostgreSQL volume and the same Go API container. Never use
`docker compose down -v`, and never delete the `kide_pgdata` volume.

The Caddy certificate/state volumes `kide_caddy_data` and `kide_caddy_config`
must be preserved so the issued certificate can renew without reissuing from
scratch.

## DNS and Alibaba Cloud security group

DNS A record:

```text
api.kide-dev.com.cn -> 47.93.142.205
```

Required inbound security-group rules on the ECS instance's security group:

| Protocol | Port | Source | Purpose |
|---|---|---|---|
| TCP | 80 | 0.0.0.0/0 | ACME HTTP-01 and HTTP→HTTPS redirect |
| TCP | 443 | 0.0.0.0/0 | public KIDE HTTPS API |
| TCP | 22 | administrator source | SSH/Workbench recovery (keep) |

Do **not** add inbound rules for 5432, 8080, 8443, 2375, or 2376. If using the
Alibaba console: ECS → Instances → the ECS instance → Security Groups →
Configure Rules → Inbound → Add Rule. No Alibaba AccessKey is needed on the
server.

Verify from an external Windows machine:

```powershell
Test-NetConnection api.kide-dev.com.cn -Port 80
Test-NetConnection api.kide-dev.com.cn -Port 443
curl.exe https://api.kide-dev.com.cn/healthz
```

## TLS verification

Never use `curl -k`, `ignoreSslErrors()`, or a private CA for the public
endpoint. Verify the production certificate with the system trust store:

```bash
curl -sS -o /dev/null -w '%{http_code} %{ssl_verify_result}\n' \
  https://api.kide-dev.com.cn/healthz
openssl s_client -connect api.kide-dev.com.cn:443 \
  -servername api.kide-dev.com.cn -CAfile /etc/ssl/certs/ca-certificates.crt
```

Expected: HTTP 200, verify result 0, certificate SAN
`api.kide-dev.com.cn`, and a public issuer such as Let's Encrypt. Caddy renews
the certificate automatically before expiry; do not replace it with the
internal `kide.internal` certificate.

## API

All request bodies are JSON. Authenticated endpoints use
`Authorization: Bearer <opaque-token>`.

| Method | Path | Description |
| --- | --- | --- |
| GET | `/healthz` | database-backed readiness |
| POST | `/v1/auth/register` | create account; returns user only, not a session |
| POST | `/v1/auth/login` | authenticate and return a session |
| GET | `/v1/auth/me` | current user |
| POST | `/v1/auth/logout` | revoke current session |
| GET | `/v1/account/data` | sync payload |
| PUT | `/v1/account/data` | sync payload, max 1 MiB |

Register body:

```json
{"username":"alice_01","email":"alice@example.com","password":"a-long-password"}
```

Registration requires an email and stores it unverified
(`email_verified_at = NULL`). It does not create a session and does not trigger
the client success animation. The user must then log in through
`/v1/auth/login`.

Passwords are PBKDF2-HMAC-SHA256 (600,000 iterations) with random salts.
Sessions are opaque random tokens; only SHA-256 token digests are stored.
Login/register endpoints are rate limited per client address, with an
additional per-username login limit.

## Client configuration

The Release client has the official API URL compiled in:

```text
https://api.kide-dev.com.cn
```

It uses the Windows system trust store and requires no environment variables,
QSettings, hosts changes, SSH tunnel, or CA installation. Legacy
`kideAccount/apiBaseUrl` and `kideAccount/apiCaFile` settings are ignored in a
production build; the old localhost/private-CA values cannot redirect a
released client. Old session tokens whose stored base URL does not match the
official endpoint are discarded.

Development overrides are explicit only:

```powershell
$env:KIDE_ACCOUNT_API_ALLOW_OVERRIDE = "1"
$env:KIDE_ACCOUNT_API_BASE_URL = "https://localhost:8443"
$env:KIDE_ACCOUNT_API_CA_FILE = "D:\path\to\kide-local-ca.crt"
```

The production build accepts only the official host. Do not enable the override
in a distributed release.

## Internal tunnel regression

The public Caddyfile also keeps a loopback-only `https://localhost:8443` site
using Caddy's internal CA. It is not published on the public IP. This is only
for development/rollback tests; it is not the public account endpoint.

## Local automatic backup

`backup.sh` creates a verified PostgreSQL custom dump under `/opt/kide/backups`,
keeps 14 days, and appends a success line to `backup.log`. It is installed as a
systemd timer at 03:15 local time with a random delay:

```bash
systemctl list-timers kide-backup.timer
systemctl status kide-backup.service
/opt/kide/deploy/backup.sh       # optional manual run
```

The backup is verified with `pg_restore --list` before promotion. A pre-public
database dump and deployment-config archive are retained with mode `0600`.

**Limitations:** the automatic backup is local to the same ECS and is not
encrypted or copied off-host. It protects against an accidental query/migration
but not against loss of the ECS. An encrypted off-host copy requires an
external OSS bucket and credentials that are not available on this server; it
remains a P1 item.

`backup-offsite.sh` is the prepared off-host path. It requires:

1. A private Aliyun OSS bucket and a least-privilege RAM identity limited to
   that bucket.
2. `rclone` configured for the OSS S3-compatible endpoint, with the config file
   readable only by the backup account.
3. `age` installed and an age key pair; only the public recipient is stored on
   the ECS. Keep the private identity offline.
4. Environment variables `KIDE_BACKUP_RCLONE_REMOTE` (for example
   `oss:kide-account-backups`) and `KIDE_BACKUP_AGE_RECIPIENT`.
5. A systemd service/timer or external scheduler that runs the script after the
   local backup, plus a tested restore procedure.

The script encrypts the dump before upload and keeps 30 days remotely. It is
not enabled because those OSS/rclone/age prerequisites and approvals are not
present in this environment.

## Rollback

If the public endpoint must be rolled back while preserving the database:

```bash
cd /opt/kide/deploy
docker compose -f compose.yaml -f compose.public.yaml down
docker compose -f compose.yaml up -d
```

`down` here must not include `-v`. The second command restores the loopback-only
internal Caddyfile and the private CA. The database and volumes remain intact.
The pre-public dumps/config archive under `/opt/kide/backups` are the recovery
point. Do not delete the `kide_pgdata` volume.

## Operations

```bash
cd /opt/kide/deploy
docker compose -f compose.yaml -f compose.public.yaml ps
docker compose -f compose.yaml -f compose.public.yaml logs --tail=100 api
docker compose -f compose.yaml -f compose.public.yaml logs --tail=100 caddy
docker compose exec -T db pg_isready -U kide -d kide
```

Never print `.env`, database passwords, private keys, or full session tokens in
shell output, logs, tickets, or commits.
