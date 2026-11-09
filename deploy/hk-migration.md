# KIDE account-service migration: Aliyun Beijing → DogYun Hong Kong

Migration branch: `feature/account-server-migration-hk`

## Result

The public endpoint `https://api.kide-dev.com.cn` now resolves to the DogYun
Hong Kong host and is served by Caddy → Go API → PostgreSQL on that host.
The KIDE client remains unchanged; it already uses the official domain and the
public CA trust store.

| Item | Old Aliyun | New DogYun |
|---|---|---|
| Public IPv4 | 47.93.142.205 | 39.109.110.152 |
| Location | Beijing, mainland China | Hong Kong |
| Role after cutover | frozen rollback copy | production account service |
| Deployment | `/opt/kide/deploy` | `/opt/kide/deploy` |
| API | stopped after final backup | running, healthy |
| PostgreSQL | retained, 0 users | restored, 0 users |
| Caddy | retained, returns 502 while API is stopped | running, serves public TLS |

Data at cutover:

```text
users=0
sessions=0
user_data=0
schema_migrations=1,2
```

There were no real users or live sessions to preserve in this migration. The
users/sessions/user_data tables, schema versions, indexes, constraints, and
email fields were nevertheless backed up and restored.

## Backup and hashes

Old server, final pre-DNS dump:

```text
/opt/kide/backups/final-before-dns-20261109T175244Z.dump
sha256 bb342b11a407d0335d56b7d04a577a34d7eb06f345c2516471a64626d3ec47f1
```

Old server, pre-migration dump:

```text
/opt/kide/backups/pre-hk-migration-20261109T172843Z.dump
sha256 493afb247c9ba230c4d66fa2c04de9712bb48fb496223a001332bd4af422df4e
```

New server, post-cutover dump:

```text
/opt/kide/backups/final-hk-post-cutover-20261109T180329Z.dump
sha256 00e4a68c71062723441febb3dfd8a701226e66d42103d4d3a21535f49c6dbf2e
```

The new dump has 34 TOC entries. `pg_restore` into an isolated empty
PostgreSQL 17 container verified:

```text
migrations=1,2
email_columns=3
users=0
```

Caddy certificate/ACME state was copied from the old `kide_kide_caddy_data`
volume to the new volume over the encrypted SSH filesystem channel. It was not
committed and the temporary private-key archive was removed from both servers
after verification.

## Cutover sequence actually used

1. Verified both hosts over SSH; old DB counts rechecked (not assumed).
2. Backed up old PostgreSQL and deployment configs, verified dump TOC.
3. Installed Docker Engine 29.1.3 and Compose 2.40.3 from Ubuntu 26.04 packages.
4. Created a fresh `/opt/kide/deploy/.env` on the new host (mode 0600, generated
   database password, never printed or committed).
5. Deployed PostgreSQL 17, restored the old dump into the empty new DB, checked
   tables/versions/counts.
6. Restored Caddy certificate/state, built the Go API, started the full stack.
7. Tested the new stack before DNS with `curl --resolve`:
   - HTTP 308
   - HTTPS 200, verify=0
   - register 201, login 200, `/me` 200, logout 204, old token 401
8. Stopped the old API container after a final old-server dump, then stopped the
   old Caddy container once the new certificate/state was verified. Only the
   old PostgreSQL container remains up (0 users, 0 sessions, 0 user_data);
   cached DNS no longer reaches a writable old service. The old ECS was not
   released, reinstalled, or deleted.
9. Updated only the `api` A record in DNSPod from `47.93.142.205` to
   `39.109.110.152`; no second A record was added; no `api` AAAA record exists.
   DNS was confirmed from 119.29.29.29, 8.8.8.8, 1.1.1.1, and 223.5.5.5.
10. Verified DNS from Tencent, Google, Cloudflare, and Alibaba resolvers.
11. Ran the unchanged `D:\KIDE-Publish\KIDE.exe` without a tunnel, hosts edit,
    environment variable, private CA, or manual API URL. Registration, login,
    watercolor, session restore, logout, and failed-login paths passed.

## Client compatibility

No client source change was required. The release has the official domain
compiled in and uses the system CA store. There is no old Aliyun IP binding,
certificate pin, private CA, or configuration dependency in the production
path. `D:\KIDE-Publish\KIDE.exe` SHA-256 remained:

```text
6C667B1FE09E99630A814B48F6CBF12387A161A0492D230169910D8F4B4E51D0
```

Final public GUI test, with no SSH tunnel, hosts edit, private CA, or
`KIDE_ACCOUNT_*` environment variable:

- registration through `https://api.kide-dev.com.cn` -> 201; new DB row; email
  unverified; returned to login without watercolor;
- login -> 200; five-color watercolor animation; IDE; real username;
- restart -> “继续使用上次账号” -> public `/me` -> 200 -> IDE;
- logout -> public `/logout` -> 204; Credential Manager token removed;
- nonexistent user -> 401; login page remains; no watercolor/IDE;
- direct HTTPS latency from the current Windows network was approximately
  0.20–0.50 seconds over five samples; verify result 0.

The test user was deleted after verification; final counts are
`users=0/sessions=0/user_data=0`. Old active sessions were also zero before the
migration, so no live token required preservation.

## Rollback

The old ECS is retained with its PostgreSQL volume and final backup.
The old API and Caddy containers are stopped; only the old DB remains up.
The old public 80/443 listeners are gone, so cached DNS cannot write to the old
database.

If rollback is required **before any new-server user data is created**:

```bash
# Old server
cd /opt/kide/deploy
docker compose start api caddy
# DNSPod: change the single api A record back to 47.93.142.205
```

If rollback is required **after the new server has accepted writes**:

1. Take a final new-server PostgreSQL dump and preserve it.
2. Export/copy the new user/session/user_data rows.
3. Do not simply point DNS back to an unsynchronized old database.
4. Merge/reconcile the new data into the old database first, or keep the new
   server as the sole writer.
5. Only then revert DNS.

Never restore the old dump over the live old database and never delete either
PostgreSQL volume. Do not release the old Aliyun ECS without explicit user
approval.

## Environment and security notes

- New server: Ubuntu 26.04 LTS, 2 vCPU, ~1.6 GiB RAM, 512 MiB swap, ~38 GiB
  disk with ~32 GiB free.
- PostgreSQL/API have no host ports. Host listeners are SSH 22, Caddy 80/443,
  and loopback 8443. 5432/8080/8443/2375/2376/2019 are not public.
- The `ufw` service is active but `/etc/ufw/ufw.conf` has `ENABLED=no` and no
  UFW filter rules are loaded. Docker publishes only the intended Caddy ports.
  Do not enable UFW blindly without preserving SSH and testing Docker's rules.
- External checks from Windows: TCP 22/80/443 reachable; 5432/8080/8443/
  2375/2376/2019 unreachable. HTTPS health checks returned 200 with
  `ssl_verify_result=0`; HTTP returned 308.
- XFF regression on the new Caddy: `401` ten times followed by `429`; a forged
  `X-Forwarded-For`/`Forwarded` request also returned `429`.
- The new server's Caddy access log shows `Authorization` as `REDACTED`.
- The initial root password was displayed in the provider console. It must be
  rotated from the noVNC console with `passwd`; do not send it in chat or commit
  it. Root password login is currently enabled.
- 213 Ubuntu package updates were pending at migration time; they were not
  installed and the ECS was not rebooted.
- Local automatic PostgreSQL backups are enabled with `kide-backup.timer` and
  verified with `pg_restore --list`. External encrypted backups are not enabled
  because no OSS/rclone/age credentials are available.
- The temporary migration `NOPASSWD` sudoers file was removed; `kide-deploy`
  retains the Docker group for the backup service.

## Verification commands

`verify-hk.sh` in this directory performs DNS, HTTPS, certificate, and health
checks without disabling TLS verification. It is intended to be run from a
machine with `dig`, `curl`, and `openssl`.
