# Installing Chupathingy

New here? [Getting started](play/getting-started.md) has the short version.

How to get the game, where it keeps your files, and which build to pick. The short version is on the [front page](../README.md#get-started).

## Download

Get the latest release from the [Releases page](https://github.com/ChupathingyCE/chupathingyce/releases/latest):

| Platform | Download | Notes |
| --- | --- | --- |
| Windows (64-bit) | `chupathingyce-windows64-release.zip` | Windows 10 or later, 64-bit. |
| Windows (32-bit) | `chupathingyce-windows-release.zip` | 64-bit Windows 10 or later. On a 32-bit Windows PC, use [Chupathingy32](https://github.com/ChupathingyCE/chupathingy32/releases). |
| Linux (64-bit), AppImage | `chupathingyce-linux64-release.AppImage` | One file: make it executable and run it. glibc 2.31 or later. Updates itself. |
| Linux (64-bit) | `chupathingyce-linux64-release.zip` | glibc 2.31 or later (Debian 11, Ubuntu 20.04). Brings its own SDL3. See [port/linux/README.md](../port/linux/README.md). |
| Linux (32-bit, older systems) | `chupathingyce-linux-release.zip` | glibc 2.31 or later (32-bit). Brings its own SDL3. See [port/linux/README.md](../port/linux/README.md). |
| Android | `chupathingyce-android-release.zip` | Android 9 or later, 64-bit. See [port/android/README.md](../port/android/README.md). |
| Android, native 64-bit (experimental) | `chupathingyce-android64-release.zip` | The same app built as native 64-bit code. It installs over the other one and keeps your data. See [port/android/README.md](../port/android/README.md#the-native-64-bit-build-experimental). |
| Mac | `chupathingyce-macos-release.zip` | macOS 13 or later, Apple silicon or Intel. |
| FreeBSD (64-bit) | `chupathingyce-freebsd64-release.zip` | FreeBSD 15 or later, amd64, with `pkg install sdl3`. See [port/unix/README.md](../port/unix/README.md). |

The game checks for new releases when it starts and asks before updating. The Linux AppImage updates itself too: the new AppImage replaces the old file.

RecompLauncher can install, update and start Chupathingy too. Every desktop
download has a `recomplauncher.json` beside the game for it.
The Windows and Linux builds are for x86 and x64 PCs; there are no ARM builds of
the game for them yet.

The 64-bit builds draw with Direct3D 12 on Windows, Metal on a Mac and Vulkan on
Linux, FreeBSD and Android. OpenGL 3.3 (OpenGL ES 3 on Android) is the fallback,
one choice away on the setup screen's **RENDERER** row. The 32-bit builds use
OpenGL.

The builds aren't code signed yet, so the first start on Windows and on a
Mac needs one extra step. See [Getting started](#getting-started).

## Package managers

A build from a package manager marks the game as a packaged install. Then
the game never updates itself, and tells you to update Chupathingy with
your package manager when a new version is out. On Linux, your maps, settings and logs go in
`~/.local/share/chupathingyce` (or `$XDG_DATA_HOME/chupathingyce`) with your
saves, since the game's own folder can't be written. Packagers can turn it on
without rebuilding our signed executable: put a file named `packaged` next to
the executable, or start the game with `HALO_PACKAGED=1`. A build of your own
can use `configure.py --packaged`.

## You need your own copy of Halo

Chupathingy doesn't include the game's maps, sounds or art. You need an Xbox
disc image (`.iso` or `.xiso`) of Halo: Combat Evolved. Any region works.

1. Start Chupathingy.
2. The first time, a Welcome screen (**ADD YOUR MAPS**) opens. Pick
   **COPY FROM MY XBOX DISC IMAGE** and choose your image.
3. It copies the disc's `maps` folder into `assets_halo/maps` (about 2 GB).
   Then the game goes to **PLAY**.

The same screen takes the Halo PC disc and the Custom Edition installer: see [docs/maps.md](maps.md#importing-at-first-start).

## Getting started

Step by step for Windows, Mac, Linux, Steam Deck, Android and FreeBSD:
[Getting started](play/getting-started.md).

## Where your files go

The maps are in `assets_halo` in the game's folder: the Xbox maps in
`assets_halo/maps`, and each other kind of map in a folder of its own beside
them ([docs/maps.md](maps.md#the-data-folder)). Stubbs the Zombie's go in
`assets_stubbs/maps`, and **ADD SHADOWRUN MAPS** puts the Shadowrun prototype's
in `assets_shadowrun`, `assets_shadowrun_2005` and `assets_shadowrun_r6` ([Stubbs](stubbs.md), [Shadowrun](shadowrun.md)). Before 0.9.3 these were `maps`, `maps_ce` and so on, next
to each other. The first start of 0.9.3 moves them into `assets_halo` and
`assets_stubbs`, without copying or deleting anything, leaves a link at each
old name so older versions sharing the folder still find the maps, and lists
what it moved in `data/assets_moved.txt`. It only moves a folder the game
has used before, never a Halo PC or Custom Edition install, and nothing where
links can't be made ([docs/maps.md](maps.md#the-data-folder)).

On Android, copy the disc image to your phone first; the maps, settings and
saves go in `/sdcard/Android/data/dev.horrible.chupathingyce/files`. On a
Mac, the maps, settings and saves go in
`~/Library/Application Support/ChupathingyCE`.
On Linux, the maps and settings (`config.toml`) go next to the `halo`
executable, and the saves in `~/.local/share/chupathingyce` (or
`$XDG_DATA_HOME/chupathingyce`). On Windows, the saves go in
`%APPDATA%\ChupathingyCE`. The first start copies your profiles, saved games
and game types from the folder earlier versions used (`halo-linux`, on Linux
and on a Mac, or `%APPDATA%\halo` on Windows), which is left as it was. The 64-bit and
32-bit builds use the same places, so switching from one to the other keeps
your saves and settings.

**Common mistake:** the `assets_halo/maps` folder must hold the Xbox maps from your disc
image, not Halo PC's. Halo PC maps go in folders of their own beside it:
`assets_halo/ce`, `assets_halo/md` and `assets_halo/pc` ([docs/maps.md](maps.md)). On Windows, Mac
and Linux, if `assets_halo/maps` holds Halo PC maps or has no `ui.map`, the game opens
the setup screen on MAPS and says what's wrong.

Beside `assets_halo`, the game keeps folders of its own:

| Folder | What is in it |
| --- | --- |
| `logs` (beside `assets_halo`) | The game's logs: `debug.txt`, crash reports waiting to be sent, and on Windows `halo.log`. Attach these to a bug report ([Send your logs](play/fixing-problems.md#send-your-logs)). If you set a custom save folder (`paths.saves`), the logs go in its `logs` folder instead. |
| `screenshots` | Your screenshots (F9). |
| `clips` | Your clips (F10, when clips are on). |
| `data` (beside `assets_halo`) | Things you add that are not maps: your own font in `data/fonts` (`display.high_res_font`). |
| `cache` (in the save folder) | What the game can make again; safe to delete. |

Until 0.8.0, `debug.txt` was beside `maps` (and on Windows `halo.log` beside
`halo.exe`). The game leaves an old one where it is.

## Which build

- **Releases** are the stable builds, on the [Releases page](https://github.com/ChupathingyCE/chupathingyce/releases/latest). The game updates itself from them.
- **Nightly** is the [`nightly` pre-release](https://github.com/ChupathingyCE/chupathingyce/releases/tag/nightly): main, built every day at 04:00 UTC when it has changed. For early birds.
- **Testing** builds come before a release, for testers. They're pre-releases named "(test builds)" on the [Releases page](https://github.com/ChupathingyCE/chupathingyce/releases).

### Update channels

The update channel picks which builds the game updates to. Set it in Settings > Network Setup > Updates, on the setup screen's Updates tab, or as `channel` in the `[update]` section of `config.toml`:

| Channel | Gets |
|---|---|
| `release` (the default) | releases |
| `testing` | test builds and releases |
| `nightly` | nightlies, test builds and releases |

A test build or a nightly starts on its own channel. Each channel offers the newest build it can get, and never one older than the build you have. So switching from Testing back to Release keeps your test build until the next release that is newer. The consoles don't update themselves and have no channels.

What's coming is on the [milestones](https://github.com/ChupathingyCE/chupathingyce/milestones). Past releases' notes are in [release-notes](release-notes).
