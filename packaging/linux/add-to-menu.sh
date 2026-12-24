#!/bin/bash
# Adds "Smash Hit VR" to the desktop's application menu, with the game's icon from YOUR game_vr.apk. It starts in your
# headset when a VR runtime is ready, else in a window; right-click it for "Play in a window".
# Usage: ./add-to-menu.sh             add or update the entry
#        ./add-to-menu.sh --remove    remove it
set -euo pipefail
here=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
exe="$here/SmashHit-VR"
apk="$here/game_vr.apk"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
icon="$data/SmashHit-VR/icon.png"
desktop="$data/applications/smashhit-vr.desktop"
die() { echo "error: $*" >&2; exit 1; }

if [[ ${1:-} == --remove ]]; then
    rm -f "$desktop" "$icon"
    echo 'Removed Smash Hit VR from the application menu.'
    exit 0
fi
[[ -x $exe ]] || die "SmashHit-VR not found in $here"
[[ -f $apk ]] || die "Copy your own Smash Hit Gear VR APK to $apk first, then run this again."

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"$exe" "$apk" --export-art "$tmp" >/dev/null || die 'Reading the icon from game_vr.apk failed.'
mkdir -p "$(dirname "$icon")" "$(dirname "$desktop")"
cp -f "$tmp/icon.png" "$icon"

# Desktop entries quote arguments with double quotes; escape \ " ` $ inside them.
q() { local s=${1//\\/\\\\}; s=${s//\"/\\\"}; s=${s//\`/\\\`}; s=${s//\$/\\\$}; printf '"%s"' "$s"; }
cat > "$desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Smash Hit VR
Comment=Smash Hit in a VR headset or a window (unofficial; your own APK)
Exec=$(q "$exe")
Path=$here
Icon=$icon
Terminal=false
Categories=Game;ActionGame;
Actions=window;

[Desktop Action window]
Name=Play in a window
Exec=$(q "$exe") $(q "$apk")
EOF
command -v update-desktop-database >/dev/null && update-desktop-database "$(dirname "$desktop")" >/dev/null 2>&1 || true
echo 'Added Smash Hit VR to the application menu.'
