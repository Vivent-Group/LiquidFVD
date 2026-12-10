#!/bin/bash
# Installs (or updates) LiquidFVD into /Applications.
#   curl -fsSL https://raw.githubusercontent.com/Vivent-Group/LiquidFVD/master/install.sh | bash
# curl does not set the macOS quarantine flag, so the app starts without the Gatekeeper block
# that a browser download of the (not notarized) app gets.
set -euo pipefail

URL="${LIQUIDFVD_ZIP_URL:-https://github.com/Vivent-Group/LiquidFVD/releases/latest/download/LiquidFVD-macOS.zip}"
DEST="${LIQUIDFVD_DEST:-/Applications}"

if [ "$(uname -s)" != Darwin ]; then echo "LiquidFVD: dieses Skript ist nur für macOS." >&2; exit 1; fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

echo "LiquidFVD wird heruntergeladen …"
curl -fL --progress-bar -o "$TMP/LiquidFVD.zip" "$URL"
ditto -x -k "$TMP/LiquidFVD.zip" "$TMP/x"
[ -d "$TMP/x/LiquidFVD.app" ] || { echo "Download enthält keine LiquidFVD.app" >&2; exit 1; }

# a running copy would crash when its files are replaced
osascript -e 'tell application id "com.viventgroup.LiquidFVD" to quit' >/dev/null 2>&1 || true
pkill -x LiquidFVD 2>/dev/null || true
sleep 1

SUDO=""
if [ ! -w "$DEST" ] || { [ -e "$DEST/LiquidFVD.app" ] && [ ! -w "$DEST/LiquidFVD.app" ]; }; then
  echo "Für $DEST wird dein Mac-Passwort benötigt."
  SUDO="sudo"
fi
$SUDO rm -rf "$DEST/LiquidFVD.app"
$SUDO ditto "$TMP/x/LiquidFVD.app" "$DEST/LiquidFVD.app"
# also clear a quarantine flag left over from an earlier browser download
$SUDO xattr -dr com.apple.quarantine "$DEST/LiquidFVD.app" 2>/dev/null || true

V=$(defaults read "$DEST/LiquidFVD.app/Contents/Info" CFBundleShortVersionString 2>/dev/null || echo "?")
echo "LiquidFVD $V ist installiert in $DEST."
[ -n "${LIQUIDFVD_NO_OPEN:-}" ] || open "$DEST/LiquidFVD.app"
