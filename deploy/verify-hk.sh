#!/usr/bin/env bash
set -euo pipefail

# Read-only public acceptance checks for the Hong Kong account service.
# Never uses -k / insecure TLS.

DOMAIN="${1:-api.kide-dev.com.cn}"
EXPECTED_IP="${2:-39.109.110.152}"

fail() {
    printf 'FAIL: %s\n' "$*" >&2
    exit 1
}

printf '== DNS ==\n'
for resolver in 119.29.29.29 8.8.8.8 1.1.1.1 223.5.5.5; do
    got="$(dig +short "@${resolver}" "${DOMAIN}" A | tail -n1)"
    [ "$got" = "$EXPECTED_IP" ] || fail "resolver ${resolver} returned '${got}', expected ${EXPECTED_IP}"
    printf '%s -> %s\n' "$resolver" "$got"
done
[ -z "$(dig +short "${DOMAIN}" AAAA)" ] || fail "unexpected AAAA record for ${DOMAIN}"

printf '\n== HTTPS ==\n'
code="$(curl -sS -o /tmp/kide-health.$$ -w '%{http_code}' "https://${DOMAIN}/healthz")"
[ "$code" = "200" ] || fail "healthz HTTP ${code}"
grep -q '"status":"ok"' "/tmp/kide-health.$$" || fail "unexpected healthz body"
rm -f "/tmp/kide-health.$$"

printf '\n== HTTP redirect ==\n'
redirect="$(curl -sS -o /dev/null -w '%{http_code}' "http://${DOMAIN}/healthz")"
[ "$redirect" = "308" ] || fail "expected 308 redirect, got ${redirect}"

printf '\n== Certificate ==\n'
echo | openssl s_client -connect "${DOMAIN}:443" -servername "${DOMAIN}" \
    -CAfile /etc/ssl/certs/ca-certificates.crt 2>/dev/null \
    | openssl x509 -noout -subject -issuer -dates -ext subjectAltName

printf '\nAll public checks passed.\n'
