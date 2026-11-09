#!/usr/bin/env bash
set -euo pipefail

# Optional encrypted off-host copy.  This is intentionally NOT enabled until a
# private OSS bucket, a least-privilege rclone remote and an age recipient have
# been provisioned.  It never uploads the unencrypted dump.

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="${KIDE_BACKUP_DIR:-/opt/kide/backups}"
REMOTE="${KIDE_BACKUP_RCLONE_REMOTE:?set KIDE_BACKUP_RCLONE_REMOTE, e.g. oss:kide-account-backups}"
RECIPIENT="${KIDE_BACKUP_AGE_RECIPIENT:?set KIDE_BACKUP_AGE_RECIPIENT to the age public key}"
LOG="${BACKUP_DIR}/backup-offsite.log"

command -v age >/dev/null || { echo "age is required" >&2; exit 1; }
command -v rclone >/dev/null || { echo "rclone is required" >&2; exit 1; }

"${SCRIPT_DIR}/backup.sh"
dump="$(ls -1t "${BACKUP_DIR}"/kide-*.dump | head -1)"
[ -n "$dump" ] || { echo "no local dump" >&2; exit 1; }

tmp="$(mktemp "${BACKUP_DIR}/.offsite-XXXXXX.age")"
trap 'rm -f -- "$tmp"' EXIT
age --recipient "$RECIPIENT" --output "$tmp" "$dump"
rclone copyto "$tmp" "${REMOTE%/}/$(basename "$dump").age"
rclone delete "$REMOTE" --min-age 30d --include 'kide-*.dump.age' || true
printf '%s offsite_ok file=%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
    "${REMOTE%/}/$(basename "$dump").age" >> "$LOG"
