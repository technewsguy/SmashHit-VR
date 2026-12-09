# SmashHit-VR

An unofficial PC VR runtime for the **Smash Hit** Gear VR build: play it in a PC VR headset through OpenXR (SteamVR
and others), or flat in a window with a mouse. Formerly called ShatterVR Runtime.

**This download contains no game.** No levels, music, art or other game files are included. You need your own copy of
the Gear VR APK, and this project can't provide one. Please don't post or link the APK, or ask for it, in issues.

SmashHit-VR is an independent project. It is not affiliated with, endorsed by or supported by Mediocre, who made
Smash Hit. Smash Hit is their game and their name; it is used here only to say what this software works with.

## Play

You need:
- Windows 10 or 11, 64-bit, or Linux, and a graphics card with OpenGL support (for Linux, see [Linux](#linux))
- For VR: an OpenXR runtime, such as SteamVR, set as the active runtime
- Your own Smash Hit Gear VR APK

Steps:
1. Download the zip from [Releases](../../releases) and extract it to a folder.
2. Copy your APK into that folder and rename it `game.apk`.
3. Optional: double-click **Add to Steam.bat** to add **Smash Hit VR** to Steam and SteamVR (see below).
4. Start your VR software, then play **Smash Hit VR** from Steam, or double-click `SmashHit-VR.exe`. It starts in your
   headset, or in a window if no VR runtime is ready.

Windows may show "Windows protected your PC" because the program isn't code-signed. To run it, choose **More info**,
then **Run anyway**.

To always play in a window, run `SmashHit-VR.exe game.apk` from a terminal in that folder.

### Add to Steam

**Add to Steam.bat** adds **Smash Hit VR** to your Steam library as a non-Steam game, with "Include in VR Library" on,
so it also shows in SteamVR's library. Its cover, banner, background, logo and icon are made on your PC from your
`game.apk`: real frames of the game rendered by SmashHit-VR with the game's own logo on them. No game art ships with
SmashHit-VR, so run it after copying in your APK. A game window opens briefly a few times while the pictures are
made, and Steam closes and restarts while the entry is added.

To remove it, right-click **Smash Hit VR** in Steam > *Manage* > *Remove non-Steam game*. Running
`add-to-steam.ps1 -Remove` also deletes the artwork.

### With UniGetUI or Scoop

SmashHit-VR is also in the [technewsguy/scoop-vr-mods](https://github.com/technewsguy/scoop-vr-mods) bucket, so
[UniGetUI](https://github.com/marticliment/UniGetUI) (formerly WingetUI) or [Scoop](https://scoop.sh) can install it and
keep it up to date:

- **UniGetUI:** Settings > Package managers > Scoop > Buckets, add `vrmods` with the URL
  `https://github.com/technewsguy/scoop-vr-mods`, then search for `smashhit-vr` and install it.
- **Command line:**
  ```powershell
  scoop bucket add vrmods https://github.com/technewsguy/scoop-vr-mods
  scoop install vrmods/smashhit-vr
  ```

Then copy your APK into the install folder as `game.apk`. The install shows the exact path, normally
`%USERPROFILE%\scoop\apps\smashhit-vr\current`. Run **Smash Hit VR - Add to Steam** from the Start menu, or start
**Smash Hit VR** from the Start menu. Your APK is kept when SmashHit-VR updates.

Had the old `shattervr` package? Run `scoop uninstall shattervr`, then install `smashhit-vr` as above. Your APK and
your progress carry over.

### Linux

SmashHit-VR also runs natively on Linux, including SteamOS. It is built in Valve's Steam Runtime SDK with its
libraries included, so it needs only an x86-64 system with glibc 2.31 or newer (from about 2020 on), X11 or
XWayland, and an OpenGL graphics driver. For VR, use SteamVR for Linux or another OpenXR runtime.

1. Download `SmashHit-VR-vX.Y.Z-linux-x64.tar.gz` from [Releases](../../releases) and extract it:
   `tar xzf SmashHit-VR-v*-linux-x64.tar.gz`.
2. Copy your APK into the `SmashHit-VR` folder and rename it `game.apk`.
3. Optional: run `./add-to-steam.sh` to add **Smash Hit VR** to Steam and SteamVR with artwork made from your APK,
   as on Windows. It needs `python3`, and it closes Steam while it edits the library and then starts it again. Run
   `./add-to-steam.sh --remove` to delete the artwork.
4. Optional: run `./add-to-menu.sh` to add **Smash Hit VR** to your desktop's application menu. Right-click the entry
   for **Play in a window**. Run `./add-to-menu.sh --remove` to take it out.
5. Start SteamVR, then play **Smash Hit VR** from Steam, or run `./SmashHit-VR`. As on Windows, it starts in your
   headset, or in a window if no VR runtime is ready.

To always play in a window, run `./SmashHit-VR game.apk`. To insist on VR, run `./SmashHit-VR game.apk --vr`.

If you move the folder, run the two scripts again so Steam and the menu point at the new place. On Linux your progress
is saved in `~/.local/share/SmashHit-VR/SmashHit-VR`.

## Controls

| Action | VR controller | Mouse and keyboard |
|---|---|---|
| Throw a ball, click menus | Trigger | Left click |
| Rapid fire, during the green power-up | Hold the trigger | Hold left click |
| Back, pause; quit from the main menu | B or menu button | Esc |
| Recentre the view | Thumbstick or trackpad click, or C on the keyboard | Not needed |
| Switch the aiming mode | A or X (grip on Vive and Windows MR), or G on the keyboard | Not needed |

The button cycles through three aiming modes, with a short buzz each time:

1. **Hand** (the default): aim and pick menu items with the controller, shown by a red reticle.
2. **Head**: aim and pick by looking, with the red reticle where you look. Either trigger throws.
3. **Head, no reticle**: as the Gear VR original played: aim by looking, with no marker while you play. The reticle
   still shows in the menus and the pause menu.

Your choice is remembered.

## Game modes

Choose a mode with the button at the bottom left of the menu. This build's data turned that button off; SmashHit-VR
turns it back on without changing your APK.

- **Classic** and **Training** play the campaign normally.
- **Mayhem** plays the campaign with its harder settings. Its menu card says "boss challenge", but this build's data
  has no boss rooms in any level, so there are no bosses.
- **Zen** plays without using up balls. Its own levels aren't in this build's data, so Zen plays the campaign's rooms
  instead. If your APK does include them, SmashHit-VR uses them.

## What has been tested

Played with SteamVR on one Windows PC, with Valve Index controllers, and on one Linux PC (Arch, KDE Plasma on
Wayland). Other headsets and controllers have bindings but have not
been tried, and not every level has been played. Water, used only by a room that normal play can't reach, is not
implemented, and the Zen, Training and Mayhem menus have no music of their own in this data. Reports from other setups are welcome: say which headset, controllers and VR runtime you used.

Your progress is saved in `%APPDATA%\SmashHit-VR\SmashHit-VR` (on Linux, `~/.local/share/SmashHit-VR/SmashHit-VR`). Progress from ShatterVR is copied there the first time
you start it.

## Support the project

Donations are entirely optional: [Ko-fi](https://ko-fi.com/technewsguy). They support the time spent on this
independent project. They don't buy the game, any game content or any extra features, and everything here stays free.

## Build from source

Needs VS 2022 Build Tools (C++ workload), CMake 3.25+ and vcpkg:

```powershell
$env:VCPKG_ROOT = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\vcpkg"
cmake --preset default
cmake --build --preset release
ctest --preset release
```

`packaging\package.ps1` builds, tests and makes the release zip in `dist\`.

On Linux, `packaging/linux/build.sh` builds, tests and makes the release `.tar.gz` in `dist/`. It needs podman or
docker: it builds in Valve's Steam Runtime 3 "sniper" SDK container, with SDL3 built from source and the other
libraries from vcpkg, all kept in a cache volume between runs. For a quick build on your own system instead, install
CMake, Ninja, SDL3, the OpenXR loader, miniz, pugixml and stb from your distribution, then run
`cmake --preset linux && cmake --build --preset linux`.

## Licence

The code in this repository is under the [MIT licence](LICENSE). That covers this code only and gives no rights to
Smash Hit or its content. Third-party libraries keep their own licences: see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
