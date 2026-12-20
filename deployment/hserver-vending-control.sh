#!/usr/bin/env bash
set -euo pipefail

# Deploy only the firmware console subdirectory. Never touch /vending/ customer UI.
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SOURCE="${REPO_ROOT}/control-panel"
DESTINATION="${FINGEEN_VENDING_CONTROL_WEBROOT:-/home/romen/services/hserver-caddy/www/vending/control}"

if [[ ! -f "${SOURCE}/index.html" || ! -f "${SOURCE}/app.js" || ! -f "${SOURCE}/styles.css" ]]; then
  echo "Control panel source is incomplete." >&2
  exit 1
fi

mkdir -p "${DESTINATION}"
rsync -a --delete "${SOURCE}/" "${DESTINATION}/"
echo "FINGEEN control panel copied to: ${DESTINATION}"
echo "Expected URL: https://ops.reazromen.com/vending/control/"
echo "Caddy route and Authelia protection must be configured and verified separately."
