#!/usr/bin/env bash
set -euo pipefail

# Local, on-demand-first backup for the KIDE account database.  This keeps a
# verified PostgreSQL custom-format dump on the ECS itself.  It is NOT a
# disaster-recovery substitute for an encrypted off-host copy.

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="${KIDE_BACKUP_DIR:-/opt/kide/backups}"
RETENTION_DAYS="${KIDE_BACKUP_RETENTION_DAYS:-14}"
STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
TMP="${BACKUP_DIR}/.kide-${STAMP}.dump.tmp"
FINAL="${BACKUP_DIR}/kide-${STAMP}.dump"
LOG="${BACKUP_DIR}/backup.log"

cleanup() {
    rm -f -- "$TMP"
}
trap cleanup EXIT

mkdir -p -- "$BACKUP_DIR"
chmod 700 -- "$BACKUP_DIR"
umask 077

cd -- "$SCRIPT_DIR"
docker compose exec -T db pg_dump -U kide -d kide -Fc > "$TMP"
docker run --rm --network none \
    -v "${BACKUP_DIR}:/backup:ro" \
    public.ecr.aws/docker/library/postgres:17-alpine \
    pg_restore --list "/backup/$(basename "$TMP")" >/dev/null
mv -- "$TMP" "$FINAL"
chmod 600 -- "$FINAL"
find "$BACKUP_DIR" -maxdepth 1 -type f -name 'kide-*.dump' \
    -mtime "+${RETENTION_DAYS}" -delete
printf '%s backup_ok file=%s bytes=%s\n' \
    "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$FINAL" "$(stat -c '%s' "$FINAL")" >> "$LOG"
