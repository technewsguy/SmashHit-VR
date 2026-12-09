#!/usr/bin/env python3
# Adds (or updates) one non-Steam game in Steam's shortcuts.vdf, keeping every other entry byte-for-byte.
# The Linux counterpart of packaging/steam/SteamShortcut.cs.
# Usage: steam_shortcut.py <shortcuts.vdf> <AppName> <exe> <startDir> <icon> <launchOptions> <openvr 0|1>
# Prints the shortcut's 32-bit app id (used for the artwork file names in config/grid). Steam must be closed.
import os
import struct
import sys
import zlib


class Node:
    def __init__(self, type_, name):
        self.type = type_  # 0 = map, 1 = string, 2 = int32, 3 = float (raw), 7 = uint64 (raw)
        self.name = name
        self.str = ""
        self.int = 0
        self.raw = b""
        self.kids = []

    def find(self, name):
        for k in self.kids:
            if k.name.lower() == name.lower():
                return k
        return None


def read_z(data, pos):
    end = data.index(b"\0", pos)
    return data[pos:end].decode("utf-8", "surrogateescape"), end + 1


def read_map(data, pos):
    out = []
    while True:
        t = data[pos]
        pos += 1
        if t == 8:
            return out, pos
        name, pos = read_z(data, pos)
        n = Node(t, name)
        if t == 0:
            n.kids, pos = read_map(data, pos)
        elif t == 1:
            n.str, pos = read_z(data, pos)
        elif t == 2:
            (n.int,) = struct.unpack_from("<i", data, pos)
            pos += 4
        elif t == 3:
            n.raw = data[pos:pos + 4]
            pos += 4
        elif t == 7:
            n.raw = data[pos:pos + 8]
            pos += 8
        else:
            raise ValueError(f"unknown VDF type {t}")
        out.append(n)


def write_map(nodes):
    out = bytearray()
    for n in nodes:
        out.append(n.type)
        out += n.name.encode("utf-8", "surrogateescape") + b"\0"
        if n.type == 0:
            out += write_map(n.kids)
        elif n.type == 1:
            out += n.str.encode("utf-8", "surrogateescape") + b"\0"
        elif n.type == 2:
            out += struct.pack("<i", n.int)
        else:
            out += n.raw
    out.append(8)
    return bytes(out)


def set_value(entry, type_, name, value):
    n = entry.find(name)
    if n is None:
        n = Node(type_, name)
        entry.kids.append(n)
    n.type = type_
    if type_ == 1:
        n.str = value
    else:
        n.int = value


def main(a):
    if len(a) != 7:
        print(__doc__ or "usage: steam_shortcut.py <vdf> <name> <exe> <startDir> <icon> <launchOptions> <openvr>", file=sys.stderr)
        return 2
    path, name, exe, start, icon, opts, openvr = a
    exe, start, openvr = f'"{exe}"', f'"{start}"', int(openvr)

    root = []
    if os.path.exists(path) and os.path.getsize(path) > 0:
        with open(path, "rb") as f:
            root, _ = read_map(f.read(), 0)
    shortcuts = root[0] if root else None
    if shortcuts is None:
        shortcuts = Node(0, "shortcuts")
        root.append(shortcuts)

    entry = None
    for e in shortcuts.kids:
        an = e.find("AppName")
        if an is not None and an.str.lower() == name.lower():
            entry = e
            break
    appid = zlib.crc32((exe + name).encode("utf-8")) | 0x80000000
    to_signed = lambda u: u - (1 << 32) if u >= 1 << 31 else u
    if entry is None:
        entry = Node(0, str(len(shortcuts.kids)))
        shortcuts.kids.append(entry)
        set_value(entry, 2, "appid", to_signed(appid))
    else:
        n = entry.find("appid")
        if n is not None:
            appid = n.int & 0xFFFFFFFF
        else:
            set_value(entry, 2, "appid", to_signed(appid))
    set_value(entry, 1, "AppName", name)
    set_value(entry, 1, "Exe", exe)
    set_value(entry, 1, "StartDir", start)
    set_value(entry, 1, "icon", icon)
    if entry.find("ShortcutPath") is None:
        set_value(entry, 1, "ShortcutPath", "")
    set_value(entry, 1, "LaunchOptions", opts)
    for key, value in (("IsHidden", 0), ("AllowDesktopConfig", 1), ("AllowOverlay", 1)):
        if entry.find(key) is None:
            set_value(entry, 2, key, value)
    set_value(entry, 2, "OpenVR", openvr)
    if entry.find("Devkit") is None:
        set_value(entry, 2, "Devkit", 0)
    if entry.find("DevkitGameID") is None:
        set_value(entry, 1, "DevkitGameID", "")
    for key in ("DevkitOverrideAppID", "LastPlayTime"):
        if entry.find(key) is None:
            set_value(entry, 2, key, 0)
    if entry.find("tags") is None:
        entry.kids.append(Node(0, "tags"))

    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(write_map(root))
    os.replace(tmp, path)
    print(appid)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
