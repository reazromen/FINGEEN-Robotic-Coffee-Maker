#!/usr/bin/env bash
set -euo pipefail

# Deploy only the firmware console subpath. Customer /vending/ files are untouched.
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SOURCE="${REPO_ROOT}/control-panel"
WEBROOT="${FINGEEN_VENDING_WEBROOT:-/home/romen/services/hserver-caddy/www/vending}"
DESTINATION="${WEBROOT}/control"
CADDYFILE="${FINGEEN_CADDYFILE:-/home/romen/services/hserver-caddy/Caddyfile}"
CADDY_CONTAINER="${FINGEEN_CADDY_CONTAINER:-hserver-caddy}"
MARKER="# FINGEEN_VENDING_DASHBOARD_V1"
ROUTE_MARKER="# FINGEEN_VENDING_CONTROL_V1"
STAMP="$(date +%Y%m%d-%H%M%S)"
BACKUP_ROOT="${HOME}/backups/fingeen-vending-control/${STAMP}"

for file in index.html app.js styles.css README.md; do
  [[ -s "${SOURCE}/${file}" ]] || { echo "Missing required source: ${SOURCE}/${file}" >&2; exit 1; }
done
[[ -f "${CADDYFILE}" ]] || { echo "Caddyfile not found: ${CADDYFILE}" >&2; exit 1; }

mkdir -p "${BACKUP_ROOT}" "${DESTINATION}"
if [[ -d "${DESTINATION}" ]] && find "${DESTINATION}" -mindepth 1 -print -quit | grep -q .; then
  cp -a "${DESTINATION}" "${BACKUP_ROOT}/control"
fi
cp -a "${CADDYFILE}" "${BACKUP_ROOT}/Caddyfile"

# Publish only /vending/control/ static files.
rsync -a --delete "${SOURCE}/" "${DESTINATION}/"

# Add a more-specific authenticated route before the existing customer /vending route.
python3 - "${CADDYFILE}" "${MARKER}" "${ROUTE_MARKER}" <<'PY'
from pathlib import Path
import sys

path = Path(sys.argv[1])
anchor = sys.argv[2]
marker = sys.argv[3]
text = path.read_text()
if marker in text:
    print("Dedicated FINGEEN control route already exists; leaving it unchanged.")
    raise SystemExit(0)
if anchor not in text:
    raise SystemExit(f"Expected insertion anchor not found: {anchor}. Caddyfile left unchanged.")
block = """            # FINGEEN_VENDING_CONTROL_V1 — authenticated firmware console.
            handle /vending/control {
                redir /vending/control/ 308
            }
            handle /vending/control/* {
                route {
                    import authn
                    uri strip_prefix /vending/control
                    root * /srv/www/vending/control
                    header Cache-Control "no-store"
                    header X-Robots-Tag "noindex, nofollow"
                    header X-Content-Type-Options "nosniff"
                    header X-Frame-Options "DENY"
                    header Referrer-Policy "same-origin"
                    header Content-Security-Policy "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'self'"
                    try_files {path} {path}/ /index.html
                    file_server
                }
            }

"""
path.write_text(text.replace(anchor, block + anchor, 1))
print("Dedicated route inserted before the existing vending route.")
PY

# Validate first. If invalid, restore the prior Caddyfile and leave app files as a harmless nested static folder.
if ! docker exec "${CADDY_CONTAINER}" caddy validate --config /etc/caddy/Caddyfile; then
  cp -a "${BACKUP_ROOT}/Caddyfile" "${CADDYFILE}"
  echo "Caddy validation failed; original Caddyfile restored." >&2
  exit 1
fi

docker exec "${CADDY_CONTAINER}" caddy reload --config /etc/caddy/Caddyfile

# Verify deployed source and origin response without treating Authelia's 302 as a page failure.
test -s "${DESTINATION}/index.html"
test -s "${DESTINATION}/app.js"
test -s "${DESTINATION}/styles.css"
HTTP_CODE="$(curl -kLsS -o /tmp/fingeen-control-response.html -w '%{http_code}' https://ops.reazromen.com/vending/control/ || true)"
echo "Public route HTTP status: ${HTTP_CODE}"
if [[ "${HTTP_CODE}" == "200" ]] && grep -q "FIRMWARE CONTROL" /tmp/fingeen-control-response.html; then
  echo "Dashboard body verified at https://ops.reazromen.com/vending/control/"
elif [[ "${HTTP_CODE}" == "302" || "${HTTP_CODE}" == "303" ]]; then
  echo "Origin reaches the authenticated route. Complete browser sign-in to verify page rendering."
else
  echo "Route needs further inspection. Response body saved to /tmp/fingeen-control-response.html" >&2
  exit 1
fi

echo "Customer ordering directory was not changed: ${WEBROOT}/index.html"
echo "Backup: ${BACKUP_ROOT}"
