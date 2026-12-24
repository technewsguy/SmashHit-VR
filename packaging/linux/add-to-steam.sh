#!/bin/bash
# Adds "Smash Hit VR" to the Steam library as a non-Steam game with "Include in VR Library" on (so it is in SteamVR's
# library too), with artwork made from YOUR game_vr.apk: the cover, banner and background are frames of the game rendered
# by SmashHit-VR with the game's own logo on them, plus the logo and the app icon. No game art ships with SmashHit-VR;
# it is made on your PC from your APK. The Linux counterpart of add-to-steam.ps1.
# Steam must be closed while its shortcut list is edited: this script closes Steam and starts it again.
# Usage: ./add-to-steam.sh             add or update the entry
#        ./add-to-steam.sh --remove    remove the artwork (remove the entry in Steam: right-click > Manage > Remove non-Steam game)
# Testing: STEAM_DIR=<folder> uses that folder as Steam (its userdata/<id>/config) and leaves the Steam program alone.
set -euo pipefail
name='Smash Hit VR'
here=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
exe="$here/SmashHit-VR"
apk="$here/game_vr.apk"
art="${XDG_DATA_HOME:-$HOME/.local/share}/SmashHit-VR/steam-art"
die() { echo "error: $*" >&2; exit 1; }

remove=0
[[ ${1:-} == --remove ]] && remove=1

if [[ -n ${STEAM_DIR:-} ]]; then
    steam=$STEAM_DIR manage_steam=0
else
    manage_steam=1 steam=
    for d in "$HOME/.steam/steam" "$HOME/.local/share/Steam" "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"; do
        [[ -d $d/userdata ]] && { steam=$(readlink -f "$d"); break; }
    done
    [[ -n $steam ]] || die 'Steam is not installed (no userdata folder found).'
fi

# The Steam user: the most recent login in loginusers.vdf (MostRecent, else the latest timestamp; it has 64-bit Steam
# ids, userdata uses the low 32 bits), else the first user folder.
user=
if [[ -f $steam/config/loginusers.vdf ]]; then
    user=$(python3 -I - "$steam/config/loginusers.vdf" <<'EOF'
import re, sys
text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
users = []
for sid, body in re.findall(r'"(\d{17})"\s*\{([^}]*)\}', text):
    recent = re.search(r'"MostRecent"\s*"1"', body, re.I) is not None
    stamp = re.search(r'"timestamp"\s*"(\d+)"', body, re.I)
    users.append((recent, int(stamp.group(1)) if stamp else 0, int(sid) - 76561197960265728))
if users:
    print(max(users)[2])
EOF
)
fi
if [[ -z $user || ! -d $steam/userdata/$user ]]; then
    user=$(find "$steam/userdata" -mindepth 1 -maxdepth 1 -type d ! -name 0 -printf '%f\n' | head -n1)
fi
[[ -n $user ]] || die "No Steam user found in $steam/userdata. Log in to Steam once, then run this again."
cfg="$steam/userdata/$user/config"
id_file="$art/steam_appid.txt"

if (( remove )); then
    if [[ -f $id_file ]]; then
        id=$(tr -d '[:space:]' < "$id_file")
        rm -f "$cfg/grid/$id".* "$cfg/grid/${id}"p.* "$cfg/grid/${id}"_*.*
    fi
    rm -rf "$art"
    echo "Removed the artwork. Remove '$name' in Steam: right-click it > Manage > Remove non-Steam game."
    exit 0
fi

[[ -x $exe ]] || die "SmashHit-VR not found in $here"
[[ -f $apk ]] || die "Copy your own Smash Hit Gear VR APK to $apk first, then run this again."
command -v python3 >/dev/null || die 'python3 is needed to edit Steam'"'"'s shortcut list.'

# 1. The artwork, from the APK: the logo and icon, then the night room of the first level as the cover (600x900),
#    banner (920x430) and background (1920x620), with the logo on the first two.
mkdir -p "$art"
echo 'Making the artwork from your game_vr.apk (a game window opens briefly a few times)...'
"$exe" "$apk" --export-art "$art" >/dev/null || die 'Reading the logo and icon from game_vr.apk failed.'
shot() {
    "$exe" "$apk" --room 3 --frames 300 --mute --no-hud --size "$1" ${3:+--logo "$3"} --screenshot "$art/$2" >/dev/null ||
        die "Rendering $2 failed."
}
shot 600x900 capsule.png 0.85:0.10
shot 920x430 header.png 0.70:0.09
shot 1920x620 hero.png

# 2. The Steam entry (Steam closed while shortcuts.vdf is edited), then the artwork under its id.
steam_running() { pgrep -x steam >/dev/null || pgrep -f '/steam\.sh( |$)' >/dev/null; }
was_running=0
if (( manage_steam )) && steam_running; then
    was_running=1
    echo 'Closing Steam...'
    if command -v steam >/dev/null; then steam -shutdown >/dev/null 2>&1 & else "$steam/steam.sh" -shutdown >/dev/null 2>&1 & fi
    for _ in $(seq 60); do steam_running || break; sleep 1; done
    steam_running && die 'Steam did not close; close it and run this again.'
fi
mkdir -p "$cfg/grid"
if [[ -f $cfg/shortcuts.vdf && ! -f $cfg/shortcuts.vdf.smashhitvr-backup ]]; then
    cp "$cfg/shortcuts.vdf" "$cfg/shortcuts.vdf.smashhitvr-backup"
fi
id=$(python3 -I "$here/steam_shortcut.py" "$cfg/shortcuts.vdf" "$name" "$exe" "$here" "$art/icon.png" '' 1) ||
    die 'Adding the Steam shortcut failed.'
echo "$id" > "$id_file"
cp -f "$art/header.png" "$cfg/grid/$id.png"
cp -f "$art/capsule.png" "$cfg/grid/${id}p.png"
cp -f "$art/hero.png" "$cfg/grid/${id}_hero.png"
cp -f "$art/logo.png" "$cfg/grid/${id}_logo.png"
cp -f "$art/icon.png" "$cfg/grid/${id}_icon.png"
echo "Added '$name' to Steam and SteamVR with artwork from your game (shortcut id $id)."
if (( was_running )); then
    echo 'Starting Steam...'
    if command -v steam >/dev/null; then setsid steam >/dev/null 2>&1 < /dev/null & else setsid "$steam/steam.sh" >/dev/null 2>&1 < /dev/null & fi
fi
