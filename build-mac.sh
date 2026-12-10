#!/bin/bash
# Builds LiquidFVD on this Mac from the newest source on GitHub and installs it into /Applications.
# For when GitHub's build servers are not available:
#   curl -fsSL https://raw.githubusercontent.com/Vivent-Group/LiquidFVD/master/build-mac.sh | bash
# Needs the Xcode command line tools and Homebrew (the script says what to do if one is missing).
set -euo pipefail

SRC="${LIQUIDFVD_SRC:-$HOME/Library/Caches/LiquidFVD-build}"
BRANCH="${LIQUIDFVD_BRANCH:-master}"

say() { printf '\n\033[1;35m==> %s\033[0m\n' "$*"; }

if [ "$(uname -s)" != Darwin ]; then echo "Nur für macOS." >&2; exit 1; fi

if ! xcode-select -p >/dev/null 2>&1; then
  say "Die Xcode-Befehlszeilenwerkzeuge fehlen. Es öffnet sich ein Installationsfenster."
  xcode-select --install </dev/null || true
  echo "Nach der Installation diesen Befehl einfach noch einmal ausführen."
  exit 1
fi

BREW=""
for b in /opt/homebrew/bin/brew /usr/local/bin/brew "$(command -v brew 2>/dev/null || true)"; do
  [ -n "$b" ] && [ -x "$b" ] && BREW="$b" && break
done
if [ -z "$BREW" ]; then
  say "Homebrew fehlt. Bitte zuerst installieren (Anleitung: https://brew.sh), danach diesen Befehl erneut ausführen."
  exit 1
fi
eval "$("$BREW" shellenv)"

say "Qt 5 (Homebrew) – beim ersten Mal dauert das ein paar Minuten"
brew list qt@5 >/dev/null 2>&1 || brew install qt@5 </dev/null   # must not eat the piped script
QT="$(brew --prefix qt@5)"
export PATH="$QT/bin:$PATH"

say "Quellcode holen ($BRANCH)"
if [ -d "$SRC/.git" ]; then
  git -C "$SRC" fetch -q --depth 1 origin "$BRANCH"
  git -C "$SRC" reset -q --hard FETCH_HEAD
  git -C "$SRC" clean -qfdx -e deps
else
  rm -rf "$SRC"
  git clone -q --depth 1 --branch "$BRANCH" https://github.com/Vivent-Group/LiquidFVD.git "$SRC"
fi
cd "$SRC"
[ -d deps/glm ] || git clone -q --depth 1 --branch 0.9.5.4 https://github.com/g-truc/glm.git deps/glm

say "Bauen"
qmake fvd.pro CONFIG+=release CONFIG+=no3ds "GLM_DIR=$PWD/deps/glm"
make -j"$(sysctl -n hw.ncpu)" > build.log 2>&1 || { tail -40 build.log; echo "Build fehlgeschlagen (build.log in $SRC)." >&2; exit 1; }

V="$(tr -d '[:space:]' < version.txt).0"
plutil -replace CFBundleShortVersionString -string "$V" LiquidFVD.app/Contents/Info.plist
plutil -replace CFBundleVersion -string "$V" LiquidFVD.app/Contents/Info.plist
# uses the Qt from Homebrew directly (no bundling), signed for this Mac
codesign --force --deep --sign - LiquidFVD.app

say "Installieren nach /Applications"
osascript -e 'tell application id "com.viventgroup.LiquidFVD" to quit' >/dev/null 2>&1 || true
pkill -x LiquidFVD 2>/dev/null || true
sleep 1
SUDO=""
[ -w /Applications ] && { [ ! -e /Applications/LiquidFVD.app ] || [ -w /Applications/LiquidFVD.app ]; } || SUDO="sudo"
$SUDO rm -rf /Applications/LiquidFVD.app
$SUDO ditto LiquidFVD.app /Applications/LiquidFVD.app
$SUDO xattr -dr com.apple.quarantine /Applications/LiquidFVD.app 2>/dev/null || true

say "LiquidFVD $V ist installiert."
open /Applications/LiquidFVD.app
