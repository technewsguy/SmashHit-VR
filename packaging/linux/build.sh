#!/bin/bash
# Builds SmashHit-VR for Linux (Release) and packages dist/SmashHit-VR-v<version>-linux-x64.tar.gz:
#   SmashHit-VR/SmashHit-VR, add-to-steam.sh, add-to-menu.sh, steam_shortcut.py, README.md, LICENSE, THIRD-PARTY-NOTICES.md
# The Linux counterpart of packaging/package.ps1.
#
# The build runs in Valve's Steam Runtime 3 "sniper" SDK container (glibc 2.31, GCC 14), so the program runs on SteamOS
# and on most desktop Linux systems from the last few years. SDL3, the OpenXR loader, miniz, pugixml, Lua and the C++
# runtime are linked in; it needs only glibc, X11 and OpenGL (the graphics driver), and loads Wayland, PipeWire,
# PulseAudio or ALSA when there.
#
# Needs podman or docker. The first run downloads the SDK image (about 1.5 GB) and builds SDL3 and the vcpkg
# libraries into a cache volume; later runs reuse them.
# Usage: packaging/linux/build.sh
set -euo pipefail
root=$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)
image=registry.gitlab.steamos.cloud/steamrt/sniper/sdk:latest
sdl_tag=release-3.4.18

if [[ ${SMASHHIT_VR_IN_SDK:-} != 1 ]]; then
    engine=$(command -v podman || command -v docker || true)
    [[ -n $engine ]] || { echo 'error: podman or docker is needed' >&2; exit 1; }
    "$engine" volume inspect smashhit-vr-sdk-cache >/dev/null 2>&1 || "$engine" volume create smashhit-vr-sdk-cache >/dev/null
    # As root in the container (podman: the user outside); with docker the files come out owned by root.
    exec "$engine" run --rm -e SMASHHIT_VR_IN_SDK=1 --security-opt label=disable \
        -v "$root:/src" -v smashhit-vr-sdk-cache:/cache -w /src "$image" packaging/linux/build.sh
fi

# --- In the SDK container from here. ---
export VCPKG_ROOT=/cache/vcpkg VCPKG_DEFAULT_BINARY_CACHE=/cache/vcpkg-binaries VCPKG_DISABLE_METRICS=1
export SDL3_PREFIX=/cache/sdl3 CC=gcc-14 CXX=g++-14
mkdir -p "$VCPKG_DEFAULT_BINARY_CACHE"
baseline=$(sed -n 's/.*"builtin-baseline": *"\([0-9a-f]*\)".*/\1/p' vcpkg.json)
if [[ ! -x $VCPKG_ROOT/vcpkg ]]; then
    rm -rf "$VCPKG_ROOT"
    git clone -q https://github.com/microsoft/vcpkg "$VCPKG_ROOT"
    "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics
fi
git -C "$VCPKG_ROOT" cat-file -e "$baseline^{commit}" 2>/dev/null || git -C "$VCPKG_ROOT" fetch -q origin
# SDL3 from source: vcpkg's sdl3 port needs meson, which needs a newer Python than the SDK has. Static, with X11,
# Wayland and the sound systems loaded at run time.
if [[ ! -f $SDL3_PREFIX/.tag || $(cat "$SDL3_PREFIX/.tag") != "$sdl_tag" ]]; then
    rm -rf /tmp/sdl /tmp/sdl-build "$SDL3_PREFIX"
    git clone -q --depth 1 -b "$sdl_tag" https://github.com/libsdl-org/SDL.git /tmp/sdl
    cmake -S /tmp/sdl -B /tmp/sdl-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON \
        -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX="$SDL3_PREFIX"
    ninja -C /tmp/sdl-build install
    echo "$sdl_tag" > "$SDL3_PREFIX/.tag"
fi

ver=$(sed -n 's/.*"ProductVersion", "\([^"]*\)".*/\1/p' packaging/smashhit-vr.rc)
[[ -n $ver ]] || { echo 'error: no ProductVersion in packaging/smashhit-vr.rc' >&2; exit 1; }
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release

stage=dist/linux/SmashHit-VR
rm -rf dist/linux
mkdir -p "$stage"
install -m 755 build-linux-release/SmashHit-VR packaging/linux/add-to-steam.sh packaging/linux/add-to-menu.sh \
    packaging/linux/steam_shortcut.py "$stage/"
install -m 644 README.md LICENSE THIRD-PARTY-NOTICES.md "$stage/"
strip "$stage/SmashHit-VR"
out="dist/SmashHit-VR-v$ver-linux-x64.tar.gz"
tar -C dist/linux --owner=0 --group=0 --numeric-owner -czf "$out" SmashHit-VR
rm -rf dist/linux
echo "Packaged $out"
sha256sum "$out" | cut -d' ' -f1
