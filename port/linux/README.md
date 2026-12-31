# Linux

`ninja linux` compiles the game with clang for 32-bit x86 Linux. The result
is a native executable, `build/linux/halo`. The game shows its graphics with
OpenGL 4.5, or OpenGL 3.3 to 4.4 on an older driver (the path macOS's
OpenGL 4.1 takes; `HALO_GL_LEGACY=1` forces it, to test). It plays sound
through SDL3. It accepts keyboard, mouse and
gamepad input.

The game was 32-bit code first because its data (tags, cache files, saved
games) contains 32-bit pointers, as on the Xbox. Most players now use the
64-bit build, `ninja linux64` (refer to "64-bit" below). The 32-bit build
is for older systems.

## Requirements

You do not need the Xbox SDK. The declarations that the game uses are in
`port/include/xdk`.

To build:

- Python and ninja (`python3` and `ninja-build` on Debian and Ubuntu,
  `python` and `ninja` on Arch Linux).
- clang and lld. A release build is optimised with the profiles in `pgo/`
  only with clang 22, the version that wrote them; with an older clang it
  is built without them. Debian and Ubuntu get clang 22 from
  [apt.llvm.org](https://apt.llvm.org) (`clang-22`, `lld-22`, `llvm-22`);
  put `/usr/lib/llvm-22/bin` first on `PATH`, or give `configure.py` the
  compiler with `--linux-cc clang-22`. Arch Linux has it as `clang` and
  `lld`. The option `--linux-cc` of `configure.py` selects a different
  compiler.
- The 32-bit glibc development files: `gcc-multilib` and `libc6-dev-i386`
  on Debian and Ubuntu, `lib32-glibc` on Arch Linux.
- The 32-bit SDL3: `libsdl3-dev:i386` on Debian and Ubuntu, `lib32-sdl3` on
  Arch Linux. The portable build does not need it: refer to "Portable
  build".
- The 32-bit static C++ library (`libstdc++.a`), which the ragdolls' Jolt
  Physics is linked with: `g++-multilib` on Debian and Ubuntu, `gcc` on
  Arch Linux (its 32-bit libraries come with it). The portable build does
  not need it: its own system root has one. Players need no 32-bit C++
  library either way.

To start the game:

- glibc 2.31 or later (32-bit), for the builds from GitHub Actions, which
  are built against glibc 2.31. They should start on Debian 11, Ubuntu
  20.04, Fedora 32 and later distributions. A build that you
  make without `--portable` needs the glibc of the computer that built it,
  or a later one.
- The 32-bit OpenGL libraries: `libgl1:i386` and `libgl1-mesa-dri:i386`
  on Debian and Ubuntu, `lib32-mesa` on Arch Linux.
- The 32-bit PipeWire or PulseAudio client libraries:
  `libpipewire-0.3-0:i386` or `libpulse0:i386` on Debian and Ubuntu,
  `lib32-pipewire` or `lib32-libpulse` on Arch Linux.
- The 32-bit X11 libraries: `libx11-6:i386` and `libxext6:i386` on Debian
  and Ubuntu, `lib32-libx11` and `lib32-libxext` on Arch Linux. In a
  Wayland session, the game uses them through XWayland. SDL uses Wayland
  itself only if the 32-bit Wayland libraries are version 1.20 or later
  (`libwayland-client0:i386`, `libwayland-cursor0:i386`,
  `libwayland-egl1:i386` and `libxkbcommon0:i386` on Debian and Ubuntu,
  `lib32-wayland` and `lib32-libxkbcommon` on Arch Linux; Debian 11,
  Ubuntu 20.04 and Fedora 32 have older ones) and the compositor has the
  fifo-v1 protocol. On GNOME, the window then has borders only with the
  32-bit libdecor (`libdecor-0-0:i386` on Debian and Ubuntu,
  `lib32-libdecor` on Arch Linux).

On Debian and Ubuntu, the 32-bit packages need the i386 architecture
first: `sudo dpkg --add-architecture i386 && sudo apt update`. The builds
from GitHub Actions need no SDL3 package: they bring their own
(`libSDL3.so.0`, next to the executable).

### Portable build

The builds from GitHub Actions are portable builds (`--portable`; refer to
"Useful `configure.py` options" in [docs/building.md](../../docs/building.md)). The portable build
starts on more systems than the build machine's:

- It is compiled and linked against the glibc 2.31 of Debian 11, the glibc
  of the Steam Runtime 3 ("sniper"), not against the glibc of the build
  machine. An executable needs the glibc version that it was built against,
  or a later one.
- It brings SDL 3 (`libSDL3.so.0`), built from source against the same
  glibc. The executable looks for it in its own folder first (a `DT_RPATH`
  of `$ORIGIN`, which comes before `LD_LIBRARY_PATH`), so that it uses this
  SDL even when Steam sets `LD_LIBRARY_PATH`. Few distributions have a
  32-bit SDL 3. This SDL loads X11, Wayland, libdecor, PipeWire, PulseAudio
  and ALSA when it starts, so it starts with whichever of them the system
  has. It is linked only to glibc. Its license is in `THIRD-PARTY-NOTICES.txt`.
- It links Debian 11's 32-bit C++ library (GCC 10's `libstdc++.a`)
  statically, for the ragdolls' Jolt Physics, so the build machine needs no
  32-bit C++ library of its own.

The 64-bit build (`ninja linux64`, below) is portable the same way, with
Debian 11's 64-bit (amd64) packages, but for the C++ library: it uses the
system's 64-bit one, which every distribution has.

At the first build, `tools/linux_sysroot.py` downloads the Debian packages
(about 25 MB) and the source of SDL. Each package comes from
`archive.debian.org` or `deb.debian.org`, or else from
`snapshot.debian.org`; the source of SDL comes from GitHub or from
`libsdl.org`. It checks each download against its SHA-256 sum. The system
root is in `build/linux/third_party/sysroot` (`build/linux64/third_party/sysroot`
for the 64-bit build). `tools/linux_sysroot.cmake` (`tools/linux64_sysroot.cmake`)
builds SDL against it.

To make the portable build you need, in addition to the tools above,
CMake, `pkg-config` and `wayland-scanner`: `cmake`, `pkg-config` and
`libwayland-bin` on Debian and Ubuntu, `cmake`, `pkgconf` and `wayland` on
Arch Linux. You do not need the
system's SDL3. You need the 32-bit glibc only for the tests. Keep the
checkout in a folder whose path has no spaces: SDL's build takes the system
root's include folders from `pkg-config`, which splits a path at its spaces,
so the portable build stops with a message there.

To see the glibc version that a build needs, enter
`readelf -V build/linux/halo | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1`.
`tools/linux_glibc_check.py`, which the GitHub Actions builds run on every
Linux executable and library they make, fails on any version later than
2.31.

## Build the game

1. Install the tools. On Debian and Ubuntu, after adding apt.llvm.org's
   `llvm-toolchain-<release>-22` repository (its instructions are at
   [apt.llvm.org](https://apt.llvm.org); its script does it with
   `sudo ./llvm.sh 22`), enter:

   ```sh
   sudo apt install clang-22 lld-22 llvm-22 gcc-multilib libc6-dev-i386 \
     python3 ninja-build cmake pkg-config libwayland-bin
   export PATH=/usr/lib/llvm-22/bin:$PATH
   ```

   On Arch Linux, enable the multilib repository and enter
   `sudo pacman -S clang lld lib32-glibc python ninja cmake pkgconf wayland`.
   GitHub Actions builds on Ubuntu 24.04 this way
   (`.github/workflows/build.yml`).
2. Go to the root folder of the repository.
3. Enter `python3 configure.py` (with `--portable` for a build that
   starts on other computers, as the releases are: "Portable build").
4. Enter `ninja linux`.

### 64-bit

`ninja linux64` builds the same game as native x86-64 code,
`build/linux64/halo`, the way the macOS build does (the 64-bit build in
[port/macos/README.md](../macos/README.md): `HALO_64BIT` and the `long`
rewrite, `tools/lp64_build.py`). It needs the 64-bit glibc and SDL3
development files (`libsdl3-dev` on Debian 13 and Ubuntu 25.04 or later,
`sdl3` on Arch Linux) instead of the 32-bit ones, and the 64-bit OpenGL and
sound libraries to start. An SDL3 built by hand is found through
`LIBRARY_PATH` when linking and `LD_LIBRARY_PATH` when starting. With
`--portable`, as the releases are built, it needs neither: it is built
against Debian 11's 64-bit glibc 2.31 and brings its own SDL3, as the 32-bit
portable build does (refer to "Portable build"). It is not
optimised with a profile (the committed profiles are the 32-bit build's).
Its releases are their own download, `chupathingyce-linux64-release.zip`,
which its self-updater asks for. It plays Halo PC's maps (`assets_halo/ce/`,
`assets_halo/md/`, `assets_halo/pc/`) and plays with the 32-bit builds and the other ports over the
network, and it is a dedicated server too (`server/README.md`).

## Start the game

Enter `build/linux/halo`.

The Steam Deck is not a supported platform yet. The Linux build may run
on it: unpack `chupathingyce-linux64-release.zip` into a folder (in Desktop
Mode), and add `halo` to Steam as a non-Steam game ("Add a Game" in the
Games menu of Steam). Reports are welcome in #bug-reports on the Discord.

The game data is the folder that contains `assets_halo/maps`, from an Xbox disc image
of any version of the game. The game looks for this folder in this
sequence:

1. `paths.data` in `config.toml`.
2. The current folder.
3. The folder of the executable.
4. `assets/` in the current folder, and `assets/` in the repository that
   contains the executable.

If the game finds no data (or finds an empty `assets_halo/maps`), it asks where to
get it. This occurs at the first start, on the setup screen's Welcome
(launcher.c, in the game's window, before any map loads; builds without
the game browser show the same choices in message boxes):

- "Copy from my Xbox disc image" opens a file picker. Select an Xbox disc
  image (`.xiso` or `.iso`). The game copies the disc's maps into `assets_halo/maps` next to the executable
  and shows the progress. It also copies the disc's Bink movies (the `.bik`
  files) into `assets_halo/bink/`, only the ones it lacks.
- "Add Halo PC or Custom Edition too" opens the same picker for optional
  extras: a Halo PC CD image (`.iso`) fills `assets_halo/pc/` (pc_disc.c), and
  Custom Edition's installer (`halocesetup_en_1.00.exe`) fills `assets_halo/ce/`
  (ce_installer.c). Both read the Microsoft cabinets the maps are packed in
  (cabinet.c). Only maps the folder lacks are written. The game still needs
  the Xbox maps, so it asks again afterward.
- "Make the folders" makes empty `assets_halo/maps`, `assets_halo/ce/`, `assets_halo/pc/` and
  `assets_halo/md/`, each with a note saying what goes in it, and opens the folder.
  "Check again" looks for the maps.
- "I already have a maps folder" picks a folder elsewhere; `paths.data` is
  set to it.
- B (Backspace or Escape) quits.

A maps folder that isn't the Xbox maps later (Halo PC's ui.map, or none)
opens the setup screen on Maps instead of a message and a quit. Held Shift
or a controller's Back at start, `--setup`, or `launcher.show_at_start =
"always"` open it too, and so does ADVANCED SETUP in the menus' settings
(SETUP in the Xbox menus; `launcher.menu_entry`). In Steam Deck Game Mode it opens only when asked
for: Back held at start, `--setup`, or SETUP. Runs nobody watches
(`debug.hidden_window`, `debug.exit_after`, the null renderer) never show it.
`debug.launcher_test` scripts it for tests and screenshots.

Its Play section picks the mode: vanilla, or a pack with its own `ui.map`,
played as `game.pack_menus` for that run. With two or more installed, the
game asks once (`launcher.mode`: "ask", or the mode to start in); "ask"
opens Play at every start. Once a mode
skips the setup screen (Halo CE+ Xbox's menus have no way back of their own),
held Shift or a controller's Back at start opens it again, and the screen
says so. `--play` starts
the default mode and `--mode <id>` that mode, neither asking. A player who
never answered keeps what `game.pack_menus` says, and `HALO_PACK_MENUS` wins
for its run.

Play is a list by default. GAME LIST in the setup screen's SETTINGS (DISPLAY
tab), `launcher.game_list = "shelf"`, shows it as a shelf instead: a banner
for the title picked (the one played last from the shelf when Play opens)
with its PLAY, or INSTALL FROM MAPS for one that isn't installed, and a
banner for each title below, the installed ones first, four to a line. The
D-pad, the arrow keys and the mouse move between them; A or Enter plays, and
a click on the banner picked plays it too. Y (BANNERS FOLDER) makes the
`banners` folder in the game data folder if it isn't there and opens it.

Each banner is drawn in the title's own colors with its tag, unless there
is a picture for it. Pictures are PNG or JPEG files you put in `banners`
yourself, named for the title's mode id: `vanilla` for Halo, `cex` for Halo
CE+ Xbox, `spv3`, `stubbs`, `s` for Shadowrun, `halo2` and `halo3`, or a
pack's folder name without `maps_`:

- `banners/<id>.png` (or `.jpg`): the small banner, about 460x215, and the
  wide one too when there is no `_hero` file.
- `banners/<id>_hero.png` (or `.jpg`): the wide banner over PLAY, about
  1920x620.

Pictures are cut to the banner's shape, never stretched, and read where
they are each run. You can make your own or use community art (from
SteamGridDB, for example); Chupathingy never comes with or hosts any. A
title played from MCC's own files in a Steam
library (Halo 2 and Halo 3 from your MCC install) with no picture of yours
shows the art Steam's library already keeps for MCC on your computer, read
in place from Steam's `appcache/librarycache` (its library hero for the
wide banner, its header for the small one). Nothing is copied or downloaded
for it. Titles played from your own Xbox files never use Steam's art. The
title played last is kept in the save folder's `launcher_last_played.txt`.

GET ART fetches a title's banners from SteamGridDB with your own API key.
It is off until you add a key:

1. Sign in at SteamGridDB and make an API key in your preferences.
2. Copy the key, then pick STEAMGRIDDB KEY in the setup screen's SETTINGS
   (DISPLAY tab, with GAME LIST on Shelf) and press A to paste it. The key
   is kept in the save folder's `steamgriddb_key`, readable by you alone,
   and is shown only by its last four letters. Y there forgets it.

With a key, Y on the shelf is GET ART for Halo, Halo CE+ Xbox, Halo 2,
Halo 3, Stubbs and SPV3. GET ART FROM STEAMGRIDDB asks SteamGridDB for the
title's top banner and hero (no adult, joke or flashing art) and saves them
in `banners` as `<id>` and `<id>_hero`. A picture already there is never
replaced: delete it to get SteamGridDB's instead. Only the title's
SteamGridDB game number and your key go to SteamGridDB; nothing about you
is sent. The art is made by SteamGridDB's community and stays on your
computer.

Stubbs mode is in the Play section too, for testing, when an `assets_stubbs/maps/`
folder beside `assets_halo` holds your own Stubbs the Zombie Xbox maps (no game
files come with Chupathingy). It plays as a pack, `game.pack_menus =
"stubbs"`. Its row says "(Beta)": the menus and the campaign
run, the levels load in order, and much of the game is still missing or
rough. Halo and the packs are not changed by it.

Either picker finds out what a file is from its contents, not its name.

The game writes the copy to `assets_halo/maps.partial`. When the copy is complete, the
game changes the name to `assets_halo/maps`. If the copy stops before it is complete,
the game asks for the disc image again at the next start. The movies follow
the maps, each written as `<name>.partial` first. A movie that is already in
`assets_halo/bink/` is never replaced, and a movie that can't be copied does not stop the
extraction.

### Steam Deck

Do the set-up in Desktop Mode: unpack the release, put `maps/` next to
`halo` (or start the game one time to copy it from a disc image), and add
`halo` to Steam. Then start the game from the library in Game Mode.

- Screen: the game fills the screen without borders (`display.mode` empty,
  thus borderless). The 3D view and the HUD have the shape of the screen
  (16:10) and are drawn at its resolution; the menus are at the center.
- Controls: Steam Input gives the game a virtual controller, which the game
  operates as the controller of the Xbox. With the template that Steam selects
  ("Gamepad With Joystick Trackpad"), the buttons, sticks and triggers have
  the functions of the same controls on an Xbox controller, the right
  trackpad operates as the right stick, and the back buttons (L4, L5, R4,
  R5) do nothing until you assign them in the controller settings of the
  game in Steam. With a template that makes a trackpad a mouse, the mouse
  aims in the game and moves the pointer in the menus.
- Text: names of profiles and gametypes use the keyboard of the game, which
  the controller operates. The text fields of the menus (the name and the
  password in Server Setup, and the password of a game in the server
  browser) open the keyboard of Steam. Type the text, then select Enter on
  that keyboard.
- Frame rate: the game shows one frame for each refresh of the display. It
  follows the refresh rate and the frame limit of Quick Access >
  Performance (40 to 60 Hz on the LCD model, up to 90 Hz on the OLED model).
  The world is calculated at 30 Hz at all rates. Keep `display.vsync =
  true`. Refer to "Frame rate".
- Sleep: the clocks of the game do not count the time that the Deck sleeps,
  so the game continues from where it stopped. A network game does not
  wait: the host drops a machine that it has not heard from for 15 seconds,
  and while a Deck that hosts sleeps, the other players have no host.

### NVIDIA on Wayland

The game is a 32-bit program. NVIDIA's driver draws OpenGL into a Wayland
window through its `egl-wayland` library, which most distributions only
ship 64-bit (Arch and its derivatives have no 32-bit package of it). A
32-bit OpenGL window on Wayland then falls back to Mesa's `llvmpipe`, which
draws on the processor: the log shows `OpenGL ... on llvmpipe`, and the
game is slow or never finishes loading.

So on a Wayland desktop with NVIDIA's driver loaded, the game opens its
window through XWayland (X11), where the 32-bit driver draws, unless a
32-bit `egl-wayland` is installed. The log says so ("video: NVIDIA's
driver ..."). `SDL_VIDEO_DRIVER=wayland` or `SDL_VIDEO_DRIVER=x11` chooses
the video driver yourself.

## Files and folders

| Xbox drive | Folder |
| --- | --- |
| `d:\` | The data root: the folder that contains `assets_halo/maps`. A path's first folder is named as before 0.9.3 (`d:\maps`, `d:\maps_ce`, `d:\maps_<pack>`, `d:\bink`); each is found in its game's folder (`assets_halo/maps`, `assets_halo/ce`, `assets_halo/<pack>`, `assets_halo/bink`, `assets_stubbs/maps` for `maps_stubbs`), else where it was (port/linux/game/game_assets.h). In a data folder OpenCE uses too, `maps` and `bink` stay where they are. |
| `z:\` | `z/` in the save root. This folder contains the cache (approximately 800 MB of map data) and the saved games. |
| `u:\` | `u/` in the save root. This folder contains the user data. |

The save root is `paths.saves` in `config.toml`. If that setting is empty,
the save root is `$XDG_DATA_HOME/fractum-halo` (usually
`~/.local/share/fractum-halo`). The first time the game starts with that
save root, it copies the saves from the folder earlier versions used
(`$XDG_DATA_HOME/halo-linux` or `~/.local/share/halo-linux`), without the
map cache, which it rebuilds. That folder is left as it was. The file
`shared_saves_checked.txt` in the save root records that the copy was done;
delete it to copy again. A save root set in `paths.saves` or
`HALO_SAVE_ROOT` is never copied into. On macOS, the save root is
`~/Library/Application Support/ChupathingyCE/saves`, and the saves are
copied into it once from the same `halo-linux` folder.

The game makes the folders when it needs them. Names of files and folders
are not case-sensitive, as on the Xbox.

Beside the maps and the saves, the game keeps folders of its own
(`port/linux/src/port_folders.h`), the same on every platform:

| Folder | Contents |
| --- | --- |
| `logs/` in the data root | The logs: `debug.txt`, `halo.log` (Windows) and `crashes/`. Zip this folder for a bug report. `paths.logs` (`HALO_LOG_ROOT`) puts it elsewhere; a save root you name (`paths.saves`, `HALO_SAVE_ROOT`) gets its own `logs/` (with `paths.saves` set only in `config.toml`, the few lines written while the game reads that file still go to the usual place). |
| `data/` in the data root | What a player adds that is not a map: `data/fonts/` holds the player's own fonts (`display.high_res_font`). |
| `cache/` in the save root | What the game can make again; safe to delete. `paths.cache` (`HALO_CACHE_ROOT`) puts it elsewhere. |
| `private/` in the save root | What is the player's alone. |

Until 0.8.0, `debug.txt` and `crashes/` were in the data root itself. The
game does not move or delete them: crash reports waiting there are still
sent, and an old `debug.txt` there is left as it was. An update never
touches these folders.

On Windows and Linux the save root also has `shader_cache/`: one file for
each graphics driver (named by a hash of its vendor, renderer and version),
with the GPU programs the game has linked on it (`display.shader_cache`).
The first time a material or an effect comes into view the driver links its
program, which can stop the game for a frame of 30 to 90 ms (more on
integrated graphics); after that the program is loaded from this file in
under 2 ms, in that game and the next. The files grow to 64 MB at most (a
large map's programs take some 2 MB). Delete the folder to clear them.

These files are in the data root:

| File | Contents |
| --- | --- |
| `logs/debug.txt` | The log of the game. At start-up, the game shows the logs folder and the data root in the terminal. A crash writes its report (the faulting address and the calls that led to it) here as well; the `reference address` line at the top of each session places those addresses in the build. |
| `logs/crashes/` | Crash reports that wait to be sent (Linux, macOS and Android; refer to "Crash reports"). |
| `init.txt` | Console commands that the game does at start-up. For example, `map_name levels\a10\a10` starts the first campaign level. |
| `mods/` | Mods: folders of Halo PC tag files whose sounds, bitmaps, text and models play over the maps' on this machine, in the order of the main menu's Mods (`load_order.toml`). Refer to [docs/mods.md](../../docs/mods.md). |

The settings are in `config.toml` next to the executable. Refer to
"Settings". Internet play's MQTT brokers are in `brokers.txt` next to it
(`network.brokers_file`).

If the game stops because of a fatal signal, it writes the address and a
backtrace to the standard error. To find the function at the address, enter
`addr2line -e build/linux/halo <address>`.

### Crash reports

Releases and nightlies on Linux, macOS and Android (the 64-bit app) also
write a crash report when
the game stops because of `SIGSEGV`, `SIGBUS`, `SIGILL`, `SIGFPE` or
`SIGABRT` (`port/linux/src/posix_crash.c`). The report goes to `crashes/`
in the logs folder (`logs/crashes/`; reports from before 0.8.0 wait in
`crashes/` in the data root and are sent from there). When the game starts
the next time, it does what
`crash_reports.upload` says: `"yes"` sends the reports to the Chupathingy
site (`network.browser_url`, `POST /v1/crash`) in the background, `"no"`
deletes them, and `"ask"` asks the player first. `crashes/` keeps at most 8
reports.

A report has the same format as on Windows
(`port/linux/src/crash_report.h`), without a minidump: the build, the
system, the signal, up to 32 calls (each a module and an offset in it, for
example `halo+0x2715b4`), and the last 200 lines of `debug.txt` from before
the crash, with each public IP address replaced with `[address]`. To find
the function of a call on macOS, enter `atos -o halo -l 0x100000000
0x1002715b4` (the offset plus `0x100000000`); on Linux, enter
`addr2line -e halo 0x2715b4`.

Local builds send no crash reports. To test the crash reports with such a
build, set the `HALO_CRASH_REPORTS_ANY_BUILD` environment variable. The older Android build and the dedicated server have no crash reports.

## Controls

The keyboard and the mouse are a control scheme of their own for the player
of controller 1: each action has up to two keys or mouse buttons, which
Settings > Controls > Keyboard (or `[controls]` in `config.toml`) changes. The
game adds the input of the first gamepad to controller 1. The other
gamepads operate controllers 2 to 4. While one person plays, every gamepad
drives their player in the game as in the menus. With two or more players on this
computer (co-op, or split screen in a network game) and only one gamepad,
that gamepad is controller 2 (player 2) and the keyboard and mouse stay
controller 1; with more gamepads, SPACE on the ADD PLAYER screen does the
same for the first (refer to the network games' split screen below). The gamepad changes controller only when none of its buttons
is held. The profile's button layout (Settings > Controls, DEVICE: GAMEPAD)
is the gamepads' only. Besides the Xbox's five, it has the Master Chief
Collection's Bumper Jumper: jump on the left bumper, melee on the right,
switching grenades on A, action and reload on B and the flashlight on X.
Fishsticks has zoom on the left trigger and melee on the right stick's
button, the grenade thrown with the right bumper, crouch on B and grenades
switched with the pad's left direction (which then does not strafe or turn).

Controls Setup (Settings > Controls, or the Xbox menus' pause
menu's CONTROLS) has
every device's controls in one list: DEVICE chooses KEYBOARD/MOUSE or
GAMEPAD (the device used last when it opens), and SHOW chooses the keys'
groups or the mouse's settings, or the controller's settings or buttons.
The controller's BUTTONS
sets each action's button on the controller, named as that controller
names it (RB, R1, Black...): A on an action, then the button wanted; the
action that had it takes the old one, and A confirms. That makes the
profile's button layout Custom, kept in `controls.controller_layout`. A
build without Custom reads it as the default layout. The HUD's and the
menus' button prompts follow the layout. With the Xbox menus, the pause
menu's CONTROLS shows the same two screens (the controller's and the
keyboard's), drawn in the Xbox menus' look.

| Action | Keys and buttons (default) |
| --- | --- |
| move | W, A, S, D |
| aim | mouse (direct aim) |
| fire | left mouse button |
| throw a grenade | right mouse button, G |
| jump (and skip a cutscene) | space |
| crouch | left ctrl, C (C alone in the browser builds, where Ctrl+W closes the tab) |
| melee | F, mouse button 4 |
| reload | R |
| action (pick up, hold to swap weapons, enter or leave a vehicle; never reloads) | E |
| change the weapon | mouse wheel, 1 |
| change the grenade | X |
| flashlight | Q |
| zoom | Z, middle mouse button |
| show the scores (hold) | tab |
| pause menu | escape |
| screenshot | F10 |
| talk in voice chat (hold) | V |
| say a line to everyone (text chat) | T |
| say a line to your team | Y |
| vote yes in the vote running (to kick a player, to end the game) | F1 (a controller: the D-pad's left, while the vote runs) |
| vote no in the vote running | F2 (a controller: the D-pad's right, while the vote runs) |
| the chat's recent lines and players (M mutes one for you) | H |
| talk in voice chat (hold, with `audio.voice_chat = "push_to_talk"`) | V |
| switch the voice channel | B |
| open or close the Delta Guide | F3 (on a Mac, F3 or backslash) |
| take a screenshot | F9, Print Screen |
| save a clip (with `clips.enabled`) | F10 |

Always: \` opens the developer console, F12 releases or captures the mouse,
F11 changes between fullscreen and window. Screenshot (default F10,
rebindable under Controls Setup > Actions, below Pause Menu; not on Android or in the browser) saves a PNG of the completed
frame to `screenshots/` beside `maps/`, named `YYYY-MM-DD_HH.MM.SS.png` in
local time, and prints the filename in the console. Captures in the same
second get a numeric suffix so previous screenshots are preserved.

One movement of the mouse wheel changes the weapon one time. A second
movement after a short pause changes it again.

The debug camera (in a game you play alone or host, not one you joined):
hold backspace for a second to change between the first-person, flying
and following cameras (the controller's black button, RB, does this only
outside a game: in a game it is the player's, #2471). On the
flying camera, hold the middle mouse button to fly it, as in Custom
Edition and Sapien: your movement keys move it, the mouse looks (with your
sensitivity and inversion), R raises it, F lowers it, and the wheel changes
its speed (up is faster). Let go and it stops; the player doesn't move
while you fly. On a controller, click the right stick to fly and again to
stop: the sticks move and look, the triggers (or R and F) raise and lower
it, and the D-pad's up and down change its speed. `debug_camera_save` in
the developer console writes the view to `camera.txt` in the save folder,
and `debug_camera_load` puts the camera back there. Map scripts can't call
either.

In the menus, the mouse moves a pointer, a blue arrow
(`port/assets/cursor/menu_cursor.png`) in place of the system's, sized to
the window as Halo PC's was (Settings > Mouse > MENU CURSOR:
`display.menu_cursor`, large by default, 32 of the menus' 480 lines tall;
off shows the system's pointer):

- The item below the pointer gets the focus.
- A left click selects the item. On a setting with values, a click on the
  left or right half changes the value. On a button in the key of a screen
  (for example "B = Back"), a click pushes that button.
- On the on-screen keyboard (a profile's name), a left click presses the
  key below the pointer, or pushes the "B =BACK" or "A =ENTER" legend.
- A right click goes back.
- The mouse wheel moves through the items.

The keyboard also operates the menus, with keys of its own: the arrow keys
(and W, A, S, D) move, space or enter selects, escape or backspace goes
back (escape resumes the game from the pause menu), delete deletes. F1 is
the controller's Back and F2 its Start, Tab is Y, C and Q are the black and
white buttons, and X is the right trigger (Online Games' sort). When the game continues, the mouse aims again. A mouse button that you hold from the menu does not fire until
you push it again.

## Menus

The menus are the PC version's (Halo Custom Edition's): its main menu and
every screen it leads to (campaign, profiles, multiplayer with its server
browser, direct IP and server setup, the gametype editor, and the profile's
settings: controls, gamepads, mouse, audio, video, network and colour),
laid out as it has them. Their pictures are the high-res redraws; the few
that are not yet (3D renders, screenshots) are drawn from the Xbox's own
menus where it has the same, else a placeholder, listed in
`port/assets/menus/NON_HANDDRAWN.md`.

The campaign is wired: Campaign, on player 1's profile (the one last used),
continues its saved game, starts a level it has reached at a difficulty (New
Game), or loads or deletes any profile's saved game (Load Game). The
multiplayer screens are wired too: the Server Browser, the map and game type
lists, Server Setup and its START GAME. Direct IP joins a game by its address
(`port/linux/game/direct_join.c`; the Chupathingy menus open it with X on
System Link). A few of the PC version's functions still do nothing here,
such as the Server Browser's filter settings
(`port/assets/menus/UNWIRED.md`). The
screens open, close and move between each other as the PC version's.

`display.menus` chooses one of three views:

- `"chupathingy"` (the default): the Xbox's menus and look with Halo PC's
  screens added where they help, as one set: PROFILES, SETTINGS (Controls,
  Gamepads, Mouse, Audio, Video, Network Setup and Privacy) and QUIT on the main
  menu, the settings pages laid out as the Xbox's screens with its B/A/Y
  prompts, SETTINGS and the host's END GAME in the pause menu, Online Games
  in MULTIPLAYER, and the Xbox's question box for the clipboard invite
  (`port/assets/menus/chupathingy`).
- `"xbox"`: the Xbox's menus, as close to the console as can be, with only
  what this port needs added (Online Games, joining, the host's END GAME,
  the essential prompts).

The Gearbox menus (Halo PC's, `"gearbox"` or the older `"pc"`) were a third
set until 0.9.1. They were retired as a menu set: a file that names them gets
the Xbox menus (in this fork's browser build, whose default they were, the
Chupathingy menus), the game says so once ("Gearbox menus were retired. You're on
the Xbox menus now. MENU STYLE is in the Guide.") and writes `"xbox"` in its
place. A build without the Guide writes it at the first start and says so in
the log. The Delta Guide's SETTINGS has MENU STYLE, and the Xbox menus' EDIT
PROFILE SETTINGS has MORE SETTINGS, which opens it there.
Their screens stay in `port/assets/menus/ce`: the Chupathingy menus are built
from many of them, and the rest are kept for extra screens.

The map lists (New Game's and Create Game's Map screen) choose, in their
first row, SINGLEPLAYER (the campaign's levels), MULTIPLAYER (the Xbox's
maps), CUSTOM SINGLEPLAYER or CUSTOM MULTIPLAYER, as OpenCE has them. CUSTOM
MULTIPLAYER lists the Halo PC maps (`assets_halo/ce`, `assets_halo/md`, `assets_halo/pc`: those
the Xbox's menus list after the Xbox maps, marked [CE], [MD] or [PC]); CUSTOM
SINGLEPLAYER lists their campaign maps (a map whose scenario is a solo one,
which the multiplayer lists leave out). A campaign map is played as a level
is, at the difficulty chosen next, or from the Map screen hosted as network
co-op (Server Setup, then the lobby; split screen hosts only multiplayer
maps). A `<name>.bmp` beside a map is its picture in the lists and the lobby
(the middle of it, in the lists' picture shape; uncompressed 24-bit or 32-bit
colour, up to 8192 pixels a side), and `<name>.txt` its description, line by
line (`game/ui_map_list.c`, `game/bmp_files.c`); the browser build's page
shows the site's pictures itself.

The menus' text is in the language of the Custom Edition whose `loc.map` is
in `custom_maps` (French, German, Italian, Spanish and so on), as that
edition shows it: each of the PC version's texts is that `loc.map`'s
(`display.menu_language`). Without one, and for the lines the port adds,
it is English. The pictures with words in them (the screens' titles, the
main menu's items) are drawn in English.

To host the campaign online instead: Multiplayer > CREATE GAME > INTERNET,
switch the chooser in the map list's top row to SINGLEPLAYER, pick a level
and a difficulty, then Server Setup.

Multiplayer > CO-OP CAMPAIGN is the Xbox's cooperative play, which the PC
version does not have: two players on this computer play the campaign in
split screen. Player 1 is the player who chose it, on the current profile.
Player 2 then chooses a profile with their own controller (a gamepad), and
New Game's levels are those either profile has reached. Either player's
controller chooses the level and the difficulty. A co-op game does
not continue a saved game of one player.

Network games have split screen too: up to 4 players on each computer. The
game lobby's ADD PLAYER button, or another controller's START, opens the
Xbox's SELECT PROFILE screen (its own widgets): a quarter for each
controller. Each controller not yet playing presses A to join, chooses a
profile with left and right (it starts on one no other player has, and one
another player has cannot be selected), and presses A to select it; its B
goes back a step. A when all players have selected their profiles (Enter on
the keyboard) brings them into the lobby; player 1's B (Escape) goes back
without them. The keyboard and the first gamepad share controller 1 until
SPACE is pressed on that screen: the keyboard is then player 1 alone, and
that gamepad joins in a quarter of its own (with four gamepads, every
controller is taken, and the keyboard stays with the first). The screen's
bottom left lists the keyboard's keys. Two players on one profile get
different names from the host. A
player's B in the lobby leaves the game alone, and the last player of the
computer leaves it for all of them. When all the players are on the host's
computer, START NOW starts the game without another computer, and a team
game does not need a player on each team. The host's START NOW starts the
game at once; another computer's starts the countdown or takes five
seconds off it. In the game, each player's pause menu
opens on their part of the screen, and its LEAVE GAME is theirs: their part
of the screen stays until the game ends. A game under way shows its own
screen before JOIN GAME, with ADD PLAYERS (or another controller's START):
whoever led the way there, on a gamepad or the keyboard and mouse, is
player 1 and already in the top-left quarter. Each other player presses A
in their quarter and picks a profile; B in a filled quarter takes that
player out. A on a picked quarter goes back, and JOIN GAME brings them all
into the game.

With the Chupathingy menus, Multiplayer > SPLIT SCREEN ends in the same
game lobby as a hosted game, marked LOCAL GAME, in place of the Xbox's
Enlisted Players screen: each player's row says which player they are, a
gamepad with no player joins with A or START (on a saved profile no other
player here has, else player 1's), a guest's B takes them out, and X (or
CHANGE TEAM) changes the team of the player who pressed it. START GAME
starts the countdown, CHANGE MAP opens the map list and GAME SETUP the
gametypes. Player 1's B leaves for the Multiplayer menu, which ends the
game. After a game everyone is back in the lobby. The Xbox's menus keep
the Xbox's screen.

With the PC menus, the pause menu (escape) has SETTINGS after RESUME GAME,
which opens the profile's settings: in the campaign the game stays paused,
in a multiplayer game it goes on. A multiplayer game's host also gets END
GAME, which ends the game as its time limit does: the players stay, and
after the carnage report the host picks the next map and gametype (PICK
GAME). LEAVE GAME of the host still ends the game for everyone. The buttons
go into the map's own pause menu, so the buttons of a custom map stay. The
Xbox's pause box is drawn as it is, its middle longer to hold them; a custom
map's box keeps its size, and what is below its list moves down. The few
pictures of the settings that come from the main menu's map are not drawn
there.

In a single-player campaign, the pause menu has SETTINGS too, before REVERT
TO SAVED, in the same box: a list with room for it centres its rows, and
one without keeps its size, its rows closer. It opens the same settings,
while the game stays paused. In co-op, ONLINE opens its in-game lists, as
in a multiplayer game.

In an online co-op game, the pause menu also has FRIENDLY FIRE ON or
FRIENDLY FIRE OFF, after SETTINGS, in a box drawn taller for it: whether this
computer's players hurt, and are hurt by, the other players
(`network.coop_own_friendly_fire`). A or enter changes it, from that moment.

With the Xbox's menus, the host of a multiplayer game (one hosted from this
computer, not a dedicated server) gets END GAME in the pause menu too, after
RESUME GAME: RESUME GAME, END GAME, LEAVE GAME. It ends the game as with the
PC menus, and the Xbox's postgame screens then pick the next game. Other
players' pause menus are as the Xbox's.

The menus are XML files in `port/assets/menus` (`tools/ce_menus.py` writes
them from the PC version's tags), which the game contains. To change them,
put files in a `menus` folder next to `config.toml`: a file with the same
path replaces one of the game's, and another `.xml` file is added.
`port/assets/menus/README.md` describes the files. If a file has a problem,
the game uses the Xbox's menus and the log names the file, the line and the
problem.

## Bots

Computer players (bots) can play a local multiplayer game with you:
`bots.count` (1 to 15) of them join the lobby of a Slayer game played on
this computer, which is Multiplayer > Split Screen in the Xbox's menus
(`display.menus = "xbox"`; the PC version's menus have no game of this
computer alone). They are players as you are: in the scores, the respawns
and the game's rules, on the teams that `bots.teams` asks for, and they
follow the teams' changes in the lobby. They look for enemies, aim, fire,
throw grenades and pick up better weapons, as well as `bots.skill` lets
them, and walk the paths that the campaign's AI finds on the maps' walkable
surfaces (`game/bots.c`). They are never in system link or internet games,
nor in other gametypes (but SWAT, Infection and Gun Game, which are
Slayer's: below), and nothing that the machines send each other changes.

`bots.skill` sets six levels, from `"recruit"` (for new players: it reacts
late, aims loosely and never throws) to `"legendary"`. Each level fights as
a player of that level does (`game/bots_combat.c`): its reaction is never
the same twice; the lower levels' aim trails a target that turns back, and
every level but `"legendary"` keeps an aim error at long range; from
`"normal"` up a bot aims at the head once the shields are down, paces the
pistol at range and zooms the sniper rifle (again, a moment after a hit
knocks the zoom out); its blows and grenades follow its level (how near,
how soon, how often; from `"heroic"` a throw leads the target's path, from
`"veteran"` one goes to where a target was last seen); it strafes in the
level's rhythm, from long sidesteps to short jiggles at the top, halts,
crouches and jumps; it steps in for a blow when near; from `"normal"` it
backs off along a path when it is losing, and from `"veteran"` as soon as
its shields pop; from `"heroic"` it runs in to finish a won fight; it does
not see a player far above or below where it looks (unless near, or shot by
them); and from `"veteran"` it prefers high ground as it roams. halo.log's
bots line each minute is followed by the fight's counts.

## OpenCE gametypes

Create Game's Select Gametype screen has a bank between STANDARD and
CUSTOM: OPENCE, the port's own gametypes (their list `game/game_modes.c`, their
rules ChupathingyCE's game modes, `source/game/game_modes.c`).

| Gametype | Rules |
| --- | --- |
| SWAT | Team Slayer with no shields, in which a shot to the head of any weapon kills (a bullet's, a plasma bolt's, a needle's or a shotgun pellet's, not a melee's or an explosion's). Everyone starts with a pistol and an assault rifle; no weapons are on the map, no one has grenades, and there is no motion sensor. |
| Infection | Team Slayer. Humans are red; zombies are blue, carry the Oddball skull and nothing else, move faster, hit harder with the skull (a human riding a vehicle too), and take no weapons, grenades, powerups or seats. Once two players are alive the round counts down, then the host chooses the first zombies (a human is always left). A human killed by a zombie, by themselves or by the map becomes a zombie, one killed by a teammate does not. The zombies win when no human is left, the humans when the round's time runs out or no zombie is left. Each player scores a kill of the other side. The rules are ChupathingyCE's ([docs/modes.md](../../docs/modes.md), `source/game/game_modes.c`). |
| Gun Game | Free for all Slayer. Everyone starts with the first weapon of a list (the rocket launcher, the shotgun, the sniper rifle, the plasma rifle, the assault rifle, the needler, the plasma pistol, the pistol, of those the map has); each kill gives the killer the next, and a kill with the last wins. No one picks up a weapon, a weapon emptied is replaced with a full one, and a melee kill takes the victim back a weapon ([docs/modes.md](../../docs/modes.md)). |
| Headhunter, Team Headhunter | King of the Hill, free for all or on teams (ChupathingyCE's), with a hill that moves each minute (an OpenCE host's two hills at once show and count too), showing its nav point while in view, with no arrow at the screen's edge to those out of it (a build without Headhunter shows none). A player killed by an enemy drops a skull and every skull they carried (one skull object per skull, up to 10, the rest shared among them), and one who kills themselves, falls, is killed by the map or by a teammate only the skulls they carried; one killed on a hill drops none (any they carried are delivered); walking over one picks it up, carried without being held. Stepping into a hill delivers every skull carried, a point each; the first to 25 (teams: 50) wins, in 10 minutes, respawning after 5 seconds with an assault rifle and a pistol. Ten delivered at once earn a Skullamanjaro. A skull no one picks up goes after 30 seconds. The chat tells each player their own skulls carried ("You have 3 skulls", to them alone), and everyone each delivery with the score, each Skullamanjaro and "Destination moved!" when the hill moves. The announcer says nothing of a hill controlled or contested (a build without Headhunter still does). The names over players' heads show the skulls they carry, "Guven (4)" (`display.player_names`: allies always, enemies in sight). The skulls are the map's Oddball skull, which no one picks up as a weapon (`game/headhunter.c`). |
| Hardcore Slayer, Hardcore CTF, Hardcore Oddball, Hardcore King | The team gametypes with Hardcore's rules: no motion sensor (the flag, the ball and the hill keep their nav points), no aim assist (no autoaim nor magnetism, for controllers and the mouse alike), friendly fire on, and a kill restores the killer's health, and their shields unless an overshield has them past full. |

Edit Gametypes edits them as any gametype, and its OPENCE OPTIONS screen
(after TEAMPLAY OPTIONS) gives any gametype these rules: its MODE (NONE,
SWAT, INFECTION or GUN GAME: Slayer only; Infection is played on teams and
Gun Game free for all, which the screen's OK sets; HEADHUNTER: King of the
Hill only, whose score to win is in skulls), HARDCORE (any game
type), and the mode's own options: Infection's first zombies, zombie speed,
skull damage, zombie respawn time, countdown and zombie shields, and Gun
Game's weapon order (strongest first, weakest first, or random, drawn by
the host for each game) and whether a melee kill demotes. A saved gametype
keeps them with its PC options (`saved games/playlist_profile.c`, version 2
of their block; a gametype saved before them has none), and the network
game carries them to every machine (network version 35, `NETCODE.md`).
Only the host decides each mode's events (Infection's zombies, Gun Game's
weapons, Headhunter's skulls, Hardcore's restores); the clients take them
from it as they take the rest of the game. A Headhunter host sends nothing
of its own (the skulls each player carries go in King's state, in the bytes
of who is on the hill, which no client reads): a build without Headhunter plays the game as King of the Hill,
its scoreboard showing each skull as a second of time on the hill (0:07 for
7 skulls), and the chat's lines the same. The lobby and Server Setup name
the gametype's mode. `debug.network_test` hosts them by name: `swat`,
`infection`, `gun_game`, `hardcore`, `hardcore_ctf`, `hardcore_oddball`,
`hardcore_king`, `headhunter` and `team_headhunter`
(`host:bloodgulch:infection`).

## Settings

The settings are in `config.toml` next to the executable
(`build/linux/config.toml`). At the first start, the game writes the file
with a comment for each setting and its default value, commented out:

```toml
[display]
# ...
# Which menus to use: "chupathingy" or "xbox".
# Put your own menus in a menus folder next to config.toml.
# Restart Chupathingy after a change.
# menus = "chupathingy"
```

A setting that is commented out follows the default of the version that
runs, so a new version with a different default changes it. To choose a
value, remove the `# ` at the start of the line and change the value. Only
the settings that you (or the Settings menu) change are lines without `#`;
those stay as they are, also if a later version changes the default. To get
the default values again, delete the file.

The game reads the file once, when it starts: restart the game after you
edit it. The volumes (`audio.volume`, `audio.music_volume`,
`audio.effects_volume`) are the exception: a change to them saved while the
game runs applies within a second. If a key is not correct, or a value has the wrong type, the game
writes the line to the log and uses the default value. If a line has a
mistake that TOML cannot read, such as a word without quotes (`menus = pc`
for `menus = "pc"`) or `True` for `true`, the game skips that line, reads
all of the others, and the log names the line and the likely fix. If you
change the value of a line but do not remove its `# `, the line does
nothing, and the log names it. Words such as `"borderless"` can be in any
case; a word that a setting does not know is in the log, with what the game
uses in its place. The Settings menu (Controls, Display, Audio and Online)
changes the useful settings, writes them into the file (only their lines
change: the line of a setting at its default loses its `#`) and applies
them at once, but `audio.enabled`, and `display.menus` from the next main
menu. A new version adds its new settings to the file, commented out.

Earlier versions wrote every setting as a value. The first start of this
version updates such a file once (`config_version = 2` at the top
marks it): a setting that holds the default of this version is commented
out, so that it follows the default. A setting with another value stays,
also the default of an earlier version (`display.menus = "pc"`, the default
before 0.5.2b, or `"xbox"`, the default before 0.8.0), which you may have
chosen; the log names it. The log has one
line that tells how many lines changed.

A version from before `config_version`, run on a file of this layout, adds
each commented-out setting again as a value at its own default, so that the
file holds the setting twice: `# key = default` and `key = value`. Such a
value is taken out (with the comment the older version wrote above it) only
when the player answers "Use the new settings" to the question below; "Keep
mine" leaves it, and a value that is no default stays in either case.

When a version changes the default of settings that a `config.toml` has
untouched (commented out, or not there), the game asks once, before the
window opens, in a message box on the desktop and on Android: "Use the new
settings" or "Keep mine" (Return and Escape). It lists the changes in words
(smoother edges, sharper shadows, the Chupathingy menus, on Android a
larger audio buffer, since 0.8.1b a fixed port for hosting, UDP 2302, a
hosted game starting alone and Headphone 3D). Until it is answered, the settings keep their old values and
the file is left as it is. "Keep mine" writes the old values into
`config.toml`; "Use the new settings" lets them follow the new defaults. The
answer is `game.defaults_answered` (the number of the last set of changes
asked about); the question does not come again for those, and a later
version asks only about its own changes. A new
`config.toml` has the new defaults and is not asked. A run without anyone to
answer (a hidden window, a test) logs the question and keeps the old values.
The dedicated server never asks and keeps its own defaults.

Each setting has an environment variable. The environment variable changes
the setting for one start of the game. It has priority over the file.

| Setting | Default | Environment variable | Function |
| --- | --- | --- | --- |
| `display.mode` | `""` | `HALO_DISPLAY_MODE` | `"fullscreen"`: the display, taken at the mode of `display.resolution` (the nearest the display has), or at its desktop mode. `"borderless"`: a window over the whole desktop, whose mode does not change. `"windowed"`: a window of `display.window_size`. Empty: borderless (macOS: a window), or what an older file's `display.fullscreen` gives (`true`: borderless). When it is set, `display.fullscreen` is ignored, and the log says so if both are set. F11 changes between the window and the fullscreen mode. Video Setup sets it. |
| `display.fullscreen` | `true` (macOS: `false`) | `HALO_FULLSCREEN` | `true`: borderless, as `display.mode = "borderless"`. `false`: a window, as `display.mode = "windowed"`. Used only when `display.mode` is empty. Not in new files since v0.9.3: an older file's line and the variable are still read. |
| `display.resolution` | `"native"` | `HALO_RESOLUTION` | What fullscreen and borderless draw at: `"native"`, the display's own resolution, or `"<width>x<height>"`, such as `"1920x1080"`, 640x480 or more. Fullscreen sets the display to it. Borderless draws at it and scales the picture to the display, where the display has room for it. The picture has 480 lines of the game and the width of the resolution's shape. A window draws at its own size instead. Video Setup's Resolution sets it, from the display's modes; it shows with Fullscreen and Borderless. |
| `display.resolution_scaling` | `"native"` (Android: `"original"`) | `HALO_RESOLUTION_SCALING` | `"native"`: the game draws at the resolution of the window, or of the display (or `display.resolution`) fullscreen. `"75%"`, `"50%"` or `"25%"`: the game draws at that part of it each way (`"50%"` of 1920x1080 is 960x540) and scales the picture up, for a GPU that cannot keep up with the full resolution. `"original"`: the game draws the 640x480 picture of the Xbox (on Android, 480 lines at the display's shape) and scales it up to the window or the display, whatever `display.mode` is. Video Setup sets it. |
| `display.refresh_rate` | `0.0` | `HALO_REFRESH_RATE` | Fullscreen's refresh rate in Hz: the display's mode nearest it, at `display.resolution` (or the display's own size). `0`: the display's own rate. Only Windows and X11 can change it. Wayland, XWayland, gamescope, macOS and Android keep their own rate. Borderless and windowed keep the desktop's. The log names the mode taken. config.toml only. |
| `display.window_size` | `""` | `HALO_WINDOW_SIZE` | The size of the window, as `"<width>x<height>"`, such as `"1920x1080"`, 640x480 or more. You can change the size of the window; the game's picture takes its shape. Empty: 1280x960, or 640x480 times an older file's `display.window_scale`. Video Setup's Window Size sets it, from sizes of each shape (4:3, 16:10, 16:9 and 21:9) that fit the desktop; it shows with Windowed. |
| `display.window_scale` | `2` | `HALO_WINDOW_SCALE` | Used when `display.window_size` is empty: the size of the window, as a multiple of 640x480. Not in new files since v0.9.3: an older file's line and the variable are still read. |
| `display.vsync` | `true` | `HALO_NO_VSYNC=1` sets `false` | `true`: each frame waits for the display. V-SYNC in Video Setup and the setup screen: Off, On, and Adaptive (`tuning.present_mode = "adaptive"`) where the build has `tuning.present_mode` (`config_vsync_shown`, `config_vsync_choose`). |
| `display.skip_intro` | `false` | `HALO_SKIP_INTRO` | `true`: skip the intro movie on startup and load straight into the main menu. In SPV3 mode it skips SPV3's own startup movie (`attract.bik`). |
| `display.vrr` | `"off"` | `HALO_VRR` | For a variable refresh display: `"on"` shows the frames with vsync and holds them 3 a second under the refresh rate (`display.max_fps` where lower), `"auto"` only where gamescope or a Linux display's DRM output says VRR is active (`port/linux/src/vrr.c`), `"off"` as before. The choice and its reason are logged as they change. |
| `display.max_fps` | `0` | `HALO_MAX_FPS` | The most frames each second. `30` draws the game's own frames, one a tick, as on the Xbox; any other draws the frames between the ticks too (smooth motion: refer to "Frame rate"). FRAME RATE in Video Setup: 30 (Xbox), 60, 120, 144, Display (`0`), Unlimited (`-1`). With vsync on, a limit under the display's refresh rate holds too: OpenGL gives the window a swap interval of 2 to 4 where the limit divides the refresh rate (60 at 120 Hz; not with SDL's Wayland driver or `present_mode = "adaptive"`), and the clock keeps it elsewhere and with bgfx; a limit at or over the refresh rate is the display's rate. `0`: twice the display's refresh rate (on Android, 120). `-1`: no limit, which can hang some Intel graphics (Raptor Lake), resetting the desktop's graphics too, and heats a phone. Under gamescope (the Steam Deck's Game Mode) with OpenGL, a limit at the display's refresh rate is given to the window as vsync, so the frames stay in step with the display and don't judder. A whole fraction of it (30 at 60 Hz) works the same way with SDL's x11 driver. With the Wayland driver the clock keeps the limit, because SDL takes any interval above 1 as 1 there. The log says when this applies. Everywhere else, and with bgfx, the clock keeps the limit as before. |
| `display.frames_in_flight` | `3` | `HALO_FRAMES_IN_FLIGHT` | Windows and Linux: the most frames the GPU has queued, 1 to 8. Each frame waits until the GPU has finished the frame this many before it, so that the frames come evenly when the GPU is slower than the game. `0`: the driver decides, which on a slow GPU can give a long frame every few frames. Refer to "Frame rate". |
| `display.anti_aliasing` | `"msaa2x"` on 64-bit computers, `"off"` on 32-bit ones, Android and the server | `HALO_ANTI_ALIASING` | The smoothing of jagged edges, which the Xbox did not have. `"off"`: none, as on the Xbox. `"fxaa"` or `"smaa"`: a pass over the 3D view after the game draws it. The HUD and the menus stay sharp. SMAA is the sharper and costs more. `"ssaa2x"`: the game draws at two times the resolution in each direction (at most the GPU's largest texture), and the picture is scaled down. The GPU does four times the work. Not with `display.resolution_scaling = "original"`. `"msaa2x"`, `"msaa4x"` or `"msaa8x"`: each pixel of the 3D view has that many samples (at most the GPU's). On Android, `"smaa"` gives FXAA and `"ssaa2x"` none. A change applies from the next frame. Refer to "Anti-aliasing" in "What operates". |
| `display.renderer` | `"d3d12"` (64-bit Windows), `"bgfx"` (other 64-bit), `"gl"` (32-bit) | `HALO_RENDERER` | What draws the game. bgfx is the default on the 64-bit builds since 0.9.3, under the same D3D8 interface: `"d3d12"`, Direct3D 12, on Windows; `"bgfx"`, Metal on macOS and Vulkan on Linux, FreeBSD and Android (and Vulkan when chosen on Windows). `"gl"`: OpenGL, the fallback and the default before 0.9.3; a player updating who never chose a renderer is asked once whether to keep it, and a file that names a renderer keeps it. Chosen on the RENDERER row of the display settings (OPENGL (FALLBACK), D3D12 (DEFAULT) and VULKAN and D3D11 on Windows, VULKAN (DEFAULT), METAL (DEFAULT), OPENGL (BGFX, TESTING)) and after a restart. On Windows, `"d3d11"` draws with Direct3D 11 (the same shaders as Direct3D 12's; it draws the world black on some GPUs, game issue #2205). On Windows and Linux, `"bgfx-gl"` draws with bgfx's own OpenGL backend (OpenGL 4.3 or newer), for testing; it falls back to OpenGL too. On Windows a backend that does not start (or a Vulkan that `display.vulkan_blocklist` skips, or one whose last start closed early) is replaced for that start by the next of Direct3D 12, Vulkan and Direct3D 11, starting from the one chosen, then bgfx's OpenGL, then OpenGL (`port/linux/src/bgfx_backend_order.h`); on Linux such a Vulkan goes to bgfx's OpenGL, then OpenGL, and elsewhere (FreeBSD, Android) to OpenGL. It is in every 64-bit desktop build (macOS, Windows x64, Linux x64, FreeBSD) and the Android build; not the 32-bit builds or consoles. If bgfx can't start (no working Vulkan driver, say), the game says so in the log and draws with OpenGL instead. The log names the backend and the GPU. Known differences: `display.crt_filter` is bgfx only, and with Vulkan, Direct3D 11 or Direct3D 12 and MSAA on, OpenSauce post-processing effects that need depth don't draw. Read at start-up. |
| `display.metal_asked` | `false` | `HALO_METAL_ASKED` | macOS only, before 0.9.3. Set by the game after it asked once, at start-up, whether a player on Metal (`display.renderer = "bgfx"`, which 0.9.1's setup screen offered with no testing mark) wanted to switch back to OpenGL. Since 0.9.3 made Metal the default, nobody is asked and the line is ignored. |
| `debug.gpu_flush_draws` | `-1` | `HALO_GPU_FLUSH_DRAWS` | Flush the GPU's pipeline every this many draws. `-1`: every 3 on Intel graphics with Mesa's driver from Gen12 (Tiger Lake, Alder Lake, Raptor Lake, Arc) on, and on Intel graphics the game doesn't know, which can otherwise hang in the game's long runs of small draws and reset the desktop's graphics too; older Intel graphics (up to Ice Lake) aren't flushed. `0`: never. |
| `debug.gpu_visibility_readback` | `"auto"` | `HALO_GPU_VISIBILITY_READBACK` | How the lens flare and light glow tests get their results. `auto` (this fork: OpenCE's choice): read on the CPU on AMD's own driver, which loses results copied into a mapped buffer (no sun flares or light glows), and copied into the buffer on every other driver. `cpu` or `buffer` forces one. |
| `debug.door_portals_log` | `false` | `HALO_DOOR_PORTALS_LOG` | Logs the level portals each door covers when it is paired with them (`source/objects/door_portals.c`). |
| `debug.time_code` | `false` | `HALO_TIME_CODE` | Draws the time code the cutscene scripts turn on (`time_code_show`): the ticks since it started, in the top-left corner, as Bungie's tools showed it. The Xbox's game never drew it. |
| `display.interpolation` | `true` | `HALO_INTERPOLATION` | Retired (until v0.9.3): smooth motion follows `display.max_fps`. Read only while `display.max_fps` isn't set: an older file's `false` keeps 30 frames each second, as on the Xbox. `HALO_INTERPOLATION` still decides over both. A file with both a frame rate other than 30 and `false` keeps 30 frames until it's asked, once, with the new defaults (generation 13, `config_frame_rate_pending`): Keep mine writes `display.max_fps = 30`. Not in new files, never added to older ones (`config_interpolation`). The dedicated server reads it as before (`server_platform.c`). Refer to "Frame rate". |
| `display.menu_cursor` | `"large"` | `HALO_MENU_CURSOR` | Windows, Linux and the web: the menus' pointer for the mouse, the game's blue arrow, sized to the window as Halo PC's was: `"small"`, `"medium"`, `"large"` or `"extra_large"` (18, 24, 32 or 40 of the menus' 480 lines tall; on Windows at most 64 pixels, the largest standard cursor size, which older graphics drivers need to show it in fullscreen), or `"off"` for the system's pointer. MENU CURSOR in Settings > Mouse writes its choice here. |
| `display.show_fps` | `false` | `HALO_SHOW_FPS=1` sets `true` | `true`: the frame rate at the bottom right of a game, counted over half a second and green from 30 frames each second, red below. The game's own counter, which the Xbox version's `display_framerate` console variable showed. Refer to "Frame rate". |
| `display.direct_camera` | `true` | `HALO_DIRECT_CAMERA` | `true`: in first person, on foot, the view points where the player aims in each frame, not where the last tick left it. Refer to "Frame rate". Not in Video Setup: config.toml only. |
| `display.field_of_view` | `70.0` | `HALO_FIELD_OF_VIEW` | How wide the first-person view is, in degrees across a 4:3 picture: `70`, as on the Xbox, from `50` to `120`. On a wider screen the view shows more at the sides, as before. Zoomed in, the view is the Xbox's own (a 2x scope shows what it shows at `70`), so the scope's reticle and marks line up with the world as on the Xbox. Only the first-person view changes: cutscenes, the third-person views and the game itself (aim, auto-aim, what each machine sends) do not. Video Setup's Field of View sets it in the menus. |
| `display.viewmodel_field_of_view` | `0.0` | `HALO_VIEWMODEL_FIELD_OF_VIEW` | How wide the first-person weapon and arms are drawn, in degrees as `display.field_of_view`: `0` (the default) follows `display.field_of_view`, as before; `50` to `120` draws them at that width whatever the view's, so a wide view does not stretch them. `70`: the weapon as on the Xbox. Drawing only. |
| `display.vehicle_field_of_view` | `0.0` | `HALO_VEHICLE_FIELD_OF_VIEW` | The view's width in a vehicle's seat (driver, gunner or passenger, first or third person), in degrees as `display.field_of_view`: `0` (the default) keeps it as before: a first-person seat follows `display.field_of_view` and a third-person one keeps the game's own; `50` to `120` sets its own for both. Getting in or out eases the view between the two over half a second. Death, cutscenes and scripted cameras keep the game's own. Drawing only. Video Setup's View has Vehicle FOV. |
| `display.crosshair_position` | `"retail"` | `HALO_CROSSHAIR_POSITION` | Where a player's aim point and crosshair are drawn. `"retail"`: the middle of the title-safe frame, as on the Xbox (in split screen, the middle of the view with `display.hud_safe_zone` other than `"xbox"`). `"lowered"`: a tenth of the view's height below its middle. The view's frustum moves with it (off-center, as a tiled screenshot's), so what is aimed at stays under the crosshair; nothing about the game or the shots changes. In first person and vehicles. While zoomed the view snaps back to centered (by design, as Halo 3 does), so the scope is drawn in the middle; nor in a cutscene. Not on the original Xbox. The Guide and the setup screen: Crosshair. |
| `display.hud_safe_zone` | `"auto"` (consoles: `"xbox"`) | `HALO_HUD_SAFE_ZONE` | How far the HUD sits from the screen's edges. `"xbox"`: the title-safe frame, 48 columns and 36 lines in from a 640x480 screen's edges (a wider screen's columns as much wider), as on the Xbox; in split screen each view's HUD is laid out in its share of that frame with 4 pixels next to the lines between views, so it sits far from the screen's edges and close to the middle (the retail Xbox's compute_window_bounds does the same). `"pc"`: 8 in, as Halo PC. `"auto"` (the default on the desktop and Android): the Xbox's in a game alone, Halo PC's in split screen. Two numbers, `"24 18"`: the columns and lines, 8 to 48 and 8 to 36. In split screen, other than `"xbox"`, each view's window (its size kept) is put in the middle of its view (compute_window_bounds) and its HUD sits the same distance in from each of the view's edges, so its crosshair, aim, first-person weapon and timer are in the view's middle and every view looks the same; `"xbox"` keeps the Xbox's lopsided views. Drawing only: the game and what is sent are the same. `display.crosshair_position = "centered"`, which did this for the crosshair alone, is retired: a file with it gets `"retail"`, and `"xbox"` here becomes `"auto"`, said in the log. Local only. The range and the two-number form follow Chimera's `chimera_safe_zones` (SnowyMouse). The consoles (the original Xbox, the Xbox 360, the Wii U, the Switch) default to `"xbox"`: TVs overscan, and tighter margins can push the HUD off the picture. Also on the original Xbox, in config.toml. |
| `display.mcc_hud_safe_zone` | `false` | `HALO_MCC_HUD_SAFE_ZONE` | `true`: an MCC map's corner and edge-center HUD elements sit in `display.hud_safe_zone`'s frame, as a stock map's corners do. `false`: MCC's own frame, nearer the screen's edges. Interface: MCC Safe Zones. Desktop and Android (no MCC maps on the consoles). |
| `display.first_person_weapon` | `true` | `HALO_FIRST_PERSON_WEAPON` | `false` hides your weapon and arms in first person. Drawing only: they still animate, light and fire as before. Video Setup's View: Weapon Model; the Guide and the setup screen have it too. |
| `display.first_person_legs` | `false` | `HALO_FIRST_PERSON_LEGS` | `true`: in first person, your own body below the view, the legs and lower torso of your unit's own model drawn as everyone else sees it (its change colors, lighting, camouflage and the pose its animations give it between the last two ticks: idle, walk and run, strafe, crouch, airborne, melee), without what it holds (the first-person weapon shows that) or its widgets. The upper body's nodes (above the first spine node) are folded into one point with no size, so their triangles draw nothing; a bone that ends too near the eye (crouched and looking down, the raised knee) is folded from its start too, and the body is moved back a little from the eye, more as the view looks down (`game/first_person_body_rules.c`). Not drawn in a vehicle's seat, zoomed, during a cinematic, dead, as Forge's monitor, out of first person (third person, a following or scripted camera, the debug camera), or for a model without leg nodes. Each split screen view draws only its own player's body. Its shadow is cast whole, as everyone else's; with `display.ray_tracing`'s traced shadows the projected ones give way as for every object. Off by itself on maps that draw their own first-person legs: in SPV3 mode, and on a map whose Lua scripts pose an object (`lua_scripting_map_poses_objects`, how SPV3 poses its own), the log says so once. Known gaps: the Lua check only kicks in after a script's first pose (until then the body is drawn as on any other map), and a map that builds legs into its first-person model without Lua isn't detected (both are drawn; the setting off is the way out). Drawing only: nothing in the game's state changes, so `tools/test_determinism.py --first-person-legs` replays a game recorded with it off tick for tick with it on. Settings: Video Setup's View: First-Person Legs, and the Guide. Not on the original Xbox: its build has no `game/first_person_body.c` (`first_person_body.h` stubs the hooks there) nor the setting, and draws first person as the retail game did. `game/first_person_body.c`. |
| `display.reticle_scales_with_fov` | `true` | `HALO_RETICLE_SCALES_WITH_FOV` | `true`: the weapon's reticle is drawn smaller in a wider `display.field_of_view` and larger in a narrower one, as the world is, so it still covers the weapon's spread. At `70`, the Xbox's, it is the Xbox's size. Only in first person; while zoomed, the scope's picture (its mask, ticks, brackets and zoom label) keeps the Xbox's size, so its parts stay together. `false`: the reticle keeps the Xbox's size at any field of view. Video Setup's Reticle Follows FOV sets it. |
| `display.viewmodel_visible` | `true` | `HALO_VIEWMODEL_VISIBLE` | `true`: the first-person weapon, hands and what is attached to them are drawn. `false`: they are not; firing, animation, sound and lights go on, and other players' models are drawn. |
| `display.passenger_third_person` | `false` | `HALO_PASSENGER_THIRD_PERSON` | Third-person view for the Warthog's passenger and the Scorpion's four passengers. Uses the gunner's camera on the Warthog and the driver's on the Scorpion, within the passenger's firing arc. Smooth entry and exit; weapon zoom is disabled while riding. The reticle follows the shot's centre ray. Local view only. In the campaign and co-op only: not in multiplayer, where seeing around the vehicle would be an advantage. |
| `display.viewmodel_shield` | `false` | `HALO_VIEWMODEL_SHIELD` | `true`: the energy shield's flare (its hits, its charging, its fall) is drawn on the first-person arms too, as on the body, with the unit's own shield shader, with its final displacement limited by the arms' distance and the viewmodel field of view. The stock game draws it on the body only. |
| `display.shield_look` | `classic` | `HALO_SHIELD_LOOK` | `classic`: the map's own shields. `enhanced` (`classic_with_sprinkles` in older settings files): the shield is drawn closer to the body, the animated overshield too, arcs run over it while it is down, and it flares as it recharges; with `display.viewmodel_shield`, on the first-person arms as well. Only recognized stock shields change: a map's or a mod's own keep their look. Video Setup's View Models: Shield Look sets it. In multiplayer the host must allow it (`network.allow_shield_look`); co-op always uses each player's own choice. It replaces `display.shield_color`, which OpenCE removed. |
| `display.reticle_scale` | `1.0` | `HALO_RETICLE_SCALE` | The reticle's size, `0.5` to `2.0`: `1.0` is the Xbox's.. Video Setup's Interface: Reticle Size; the Guide and the setup screen have it too. |
| `display.first_person_weapon` | `true` | `HALO_FIRST_PERSON_WEAPON` | `false` hides your weapon and arms in first person. Drawing only: they still animate, light and fire as before. Video Setup's View: Weapon Model; the Guide and the setup screen have it too. |
| `display.far_clip_distance` | `1024.0` | `HALO_FAR_CLIP_DISTANCE` | How far the world is drawn, in world units: `1024`, as on the Xbox, up to `10000`. Raise it on large maps that cut off in the distance (Extinction, Hugeass). It is a floor under the map's own far clip, so it holds across map loads and joins, in single player and multiplayer; scripts and `init.txt` can raise the clip further but not below it. Only the picture changes: the game itself, what each machine sends and the near clip do not. Fog can still end the view sooner. Depth precision at a distance gets coarser as the value grows (about 9 units at 3000, 95 at 10000), so distant overlapping surfaces may flicker at the largest values. |
| `display.custom_edition_far_clip` | `true` | `HALO_CUSTOM_EDITION_FAR_CLIP` | `true` (the default) draws Custom Edition and HaloMD maps (OpenSauce ones too) to 2250 world units, as Chimera draws every map; `false` keeps 1024, as Halo PC did. It is a floor like `display.far_clip_distance`, and the larger of the two wins. The Xbox's own maps are never changed. Only the picture changes. |
| `display.match_timer` | `"off"` | `HALO_MATCH_TIMER` | A multiplayer game's clock on screen. `"remaining"`: the time left, or the time played when the game has no time limit, so it shows on every server. `"elapsed"`: the time played. `"off"`: the time left shows only on the scoreboard (hold BACK, or tab), as on the Xbox. An older `true` reads as `"remaining"` and `false` as `"off"`. |
| `display.match_timer_position` | `"top"` | `HALO_MATCH_TIMER_POSITION` | Where the match timer goes: `"top"` (centered at the top of the view) or `"bottom_right"` (the view's bottom right corner, like later Halo games). Each split-screen player gets their own. |
| `display.high_res_hud` | `true` | `HALO_HIGH_RES_HUD` | `true`: the HUD (meters, counters, panels and their outlines, the motion sensor, reticles, waypoints, scopes) is drawn from the high-res assets in `port/assets/hud`, 8x the size of the maps' bitmaps. The bitmaps with English text keep the maps' own. `false`: the maps' own bitmaps. |
| `input.controller_p1` | `""` | `HALO_CONTROLLER_P1` | P1 custom controller layout, including D-pad, communication, debug camera and unbound actions; empty uses the profile preset. Debug includes Cycle Camera (hold RB/Black for one second by default) to enter and leave flying view. Edit in Gamepad Setup > Button Remapping. See [format and behavior](../../docs/reading/controller_remapping.md). |
| `input.controller_p2` | `""` | `HALO_CONTROLLER_P2` | P2 custom controller layout; empty uses the profile preset. Edit in Gamepad Setup > Button Remapping. See [format and behavior](../../docs/reading/controller_remapping.md). |
| `input.controller_p3` | `""` | `HALO_CONTROLLER_P3` | P3 custom controller layout; empty uses the profile preset. Edit in Gamepad Setup > Button Remapping. See [format and behavior](../../docs/reading/controller_remapping.md). |
| `input.controller_p4` | `""` | `HALO_CONTROLLER_P4` | P4 custom controller layout; empty uses the profile preset. Edit in Gamepad Setup > Button Remapping. See [format and behavior](../../docs/reading/controller_remapping.md). |
| `display.title_font` | `"classic"` | `HALO_TITLE_FONT` | The font of the menus' titles, with `display.high_res_text` on. `"classic"`: Chupathingy Titles (Halo Classic Title by Aaron Summers, a recreation of Halo's title lettering), so the titles look like Halo's own. `"cyborg"`: Cyborg Interface Gothic, the menu text's font. It covers the Xbox menus' title pictures, the titles our menus add (`port/assets/menus/ce/port`, or `ce/port_cyborg`) and the overlay screens' titles (Online Games, the Delta Profile, the setup screen). A change shows at once. On Text in Video Settings, and in the setup screen. The consoles have `"classic"` only (`HALO_CONSOLE_NO_TITLE_CHOICE`). `"halo"`: the screens' titles in Halo's own lettering, made on your machine from your own `ui.map` by the title tool (`src/title_tool.c`) and kept in memory, nothing saved or shared; it covers Halo's own screens only: the main menu's items, the carnage report, our own titles (SETTINGS and the others in `ce/port`) and the overlay screens' titles (DELTA PROFILE, ONLINE GAMES) stay classic, as does any title your `ui.map` doesn't have as the English maps do. |
| `display.high_res_text` | `true` | `HALO_HIGH_RES_TEXT` | `true`: the menus' and HUD's text is drawn with the fonts in `port/assets/fonts` (Cyborg Interface Gothic, in place of the maps' Interstate) at the resolution the game draws at, laid out as before, and the menus' titles are drawn from the high-res pictures in `port/assets/titles` (or `port/assets/titles_cyborg`: `display.title_font`). `false`: the maps' bitmap fonts and titles. It covers the game's own text only: the Server Browser and the moderation overlays use the system's fonts in any case. The console (the `~` key) is drawn in Hack Bold (`port/assets/fonts`), a little smaller, with it on. For the blocky look of the Xbox, also set `display.resolution_scaling = "original"`. |
| `display.high_res_text_fields` | `true` | `HALO_HIGH_RES_TEXT_FIELDS` | With `display.high_res_text`: `true` draws each letter from a multi-channel signed distance field (`port/third_party/msdfgen`), made once at 48 texels to the em (a font's ASCII and Latin-1 letters ahead, on a worker thread, as the font loads; any other letter as it is first drawn, within a slice of the frame's time or else by the worker, the letter drawn rasterized meanwhile) and decoded by the pixel shader, so the text is sharp at any size and any resolution and nothing is made again when the window's size changes; the menus, the HUD, the console and the chat alike, and a player's own font too. `false`: the letters rasterized for the window's size, as before. The original Xbox draws the maps' own fonts, and a console's own renderer keeps the rasterized letters. Based on work by goatbutt and the OpenH1 team. |
| `display.console_style` | `"dropdown"` | `HALO_CONSOLE_STYLE` | The console (the `~` key). `"dropdown"`: a deep navy panel that slides down from the top of the screen, `display.console_height` of it, and works like a shell. Its prompt is `name@chupathingy:map $` (your profile's name, the map or `menu`; the host part is left out below 1000 pixels wide). You type commands as words: `game_speed 2`, `sv_say hello there` (a command whose last value is text takes the rest of the line), quotes for text, and a call inside parentheses as a value; `(game_speed 2)` still works (`port/linux/game/console_shell.c`). `clear` or Ctrl+L clears it, `help` lists the commands, `help <command>` shows one, `setting <key> [<value>]` shows or sets a setting of config.toml (docs/settings.md), `!!` runs the last command again, Ctrl+R searches the history, Ctrl+A, Ctrl+E, Ctrl+U and Ctrl+W edit as in bash, and Tab completes as zsh does (what the candidates share, then a list in columns, then each in turn). It keeps every line since the game started (PgUp, PgDn and the mouse wheel scroll it), wraps long lines, echoes each command after its prompt, and words the script compiler's errors as a shell does (`game_speed: needs 1 value (usage: game_speed <number>)`, `chupathingy: command not found: sv_ (did you mean sv_say?)`), in red, with warnings in amber. `"classic"`: the Xbox's console, its prompt, lines and words as retail, with Home, End, Ctrl+Left, Ctrl+Right and the clipboard. With `display.high_res_text` on, its text is Hack Bold, a little smaller. Either style keeps its commands across restarts (the save root's `private/console_history.txt`) and a controller's B or Back closes it. The game keeps running underneath. Video Setup's Interface has Console. The original Xbox keeps its own console. |
| `display.console_height` | `0.45` | `HALO_CONSOLE_HEIGHT` | How much of the screen's height the drop-down console covers, `0.2` to `0.9`. |
| `display.high_res_font` | `""` | `HALO_HIGH_RES_FONT` | The player's own font file (`.ttf` or `.otf`) for the high-res text and the menu text of Online Games, in place of the built-in fonts (`port/assets/fonts/fonts.json`). A relative path is in `data/fonts/` in the data root (a path that leaves that folder is refused); an absolute path is used as it is. A file that is missing or is not a font is logged, and the built-in font is drawn. A change applies while the game runs. |
| `display.high_res_font_large` | `""` | `HALO_HIGH_RES_FONT_LARGE` | As `display.high_res_font`, for the large text only (the font tags with the role `large` in `fonts.json`: `ui\large_ui`, `ui\interstate`; Online Games' large menu text). Empty: `display.high_res_font`. |
| `display.widescreen_loading` | `true` | `HALO_WIDESCREEN_LOADING` | Widen the original loading screen, keeping its stock mask, sweep, blur and glow trails. Off keeps the central 4:3 framing. PC Settings > Video > Graphics, including from the PC-style pause menu. See [loading presentation](../../docs/loading_presentation.md). |
| `display.hdr` | `false` | `HALO_HDR` | `true`: the back buffer that the 3D view is drawn into holds half floats (`GL_RGBA16F`) in place of 8 bits a channel, so that the light the game adds up (blended lights, glows, fog, particles) is kept past white in place of being clipped, and the glows the game draws in [0, 1] though they stand for light (teleporters, light fixtures, energy shields, plasma bolts, the weapon's displays, a flashing meter, the motion tracker's blips) go past white. Before the HUD and the menus, a tone mapping pass brings it back into the display's range (`display.hdr_tone_mapping`). The HUD and the menus do not change, and with it off nothing does. A change applies from the next frame. HDR in the display settings; HDR SETUP has the rest. Desktop only. Refer to "HDR" in "What operates". |
| `display.ray_tracing` | `"off"` | `HALO_RAY_TRACING` | Opt-in: a Vulkan side path beside OpenGL on the same GPU (`VK_KHR_ray_query`, shared images through `GL_EXT_memory_object_fd`): `"shadows"` the sun's shadows of the objects (in place of their projected ones), `"ao"` and ray-traced ambient occlusion and reflections (shaded from the screen). Against the level's render geometry and the objects' render models as drawn (skinned on the GPU, refit each frame; alpha-tested surfaces by their texture's alpha); `HALO_RT_GEOMETRY=collision` traces round 1's collision geometry instead. Live; config.toml only while its menu rows are parked until bgfx draws it; `display.ray_tracing_quality` its cost. `src/posix_modern_lighting_rt.c`. Drawing only. |
| `display.glow`, `display.glow_intensity`, `display.glow_threshold` | `"off"`, `0.45`, `0.6` | `HALO_GLOW`, `HALO_GLOW_INTENSITY`, `HALO_GLOW_THRESHOLD` | Opt-in: `"on"` a seven-level bloom from the threshold (linear light; past white with `display.hdr`), so that lights, self-lit surfaces, plasma and muzzle flashes glow; `"shafts"`, retired in v0.9.3, and the sky's light streaked toward the sun (OpenGL only: bgfx draws it as `"on"`; a file that has it is asked once whether to use `"on"` where OpenGL drew the shafts (Windows, Linux and FreeBSD, 32-bit and 64-bit), or written so where it drew as `"on"`). OpenGL (`src/modern_lighting.c`) and bgfx (`src/d3d8_bgfx.inl`'s `bg_glow`). |
| `display.lighting_unit_floor` | `0.8` | `HALO_LIGHTING_UNIT_FLOOR` | The online brightness floor: in a network game the darkest `display.ray_tracing` may make a player's, a vehicle's or a projectile's pixel (0.5 to 1.0). |
| `display.hdr_output` | `false` | `HALO_HDR_OUTPUT` | With `display.hdr`, `true`: HDR goes to a display that has it (the operating system's HDR must be on: on Windows, "Use HDR"). The `bgfx` renderer makes an HDR10 swap chain (RGB10A2, SMPTE ST 2084; Direct3D 11, Vulkan and Metal); OpenGL asks for a floating-point window (scRGB), read at start. The tone mapping then goes up to the display's headroom over paper white, and the light past white is shown brighter than white. Without an HDR display the picture is as with `false`; an OpenGL driver without such a window gets an 8-bit one. With NVIDIA's driver on Windows, OpenGL needs the NVIDIA Control Panel's "Vulkan/OpenGL present method" at "Prefer layered on DXGI Swapchain", or a fullscreen window turns black, then oversaturated: `bgfx` is the better route. The setup screen and the Chupathingy menus show `display.hdr` and `display.hdr_output` as one HDR row: OFF, TONE MAPPED (`hdr` alone), HDR DISPLAY (both). |
| `display.hdr_tone_mapping` | `"neutral"` | `HALO_HDR_TONE_MAPPING` | With `display.hdr`, the curve that brings the light into the display's range. `"neutral"`: the picture is as without HDR up to the knee (80% of white on an SDR display; white itself on an HDR display), and the light past it rolls off to the peak in place of being clipped. `"aces"`: the ACES filmic curve (Narkowicz's fit), with more contrast and darker shadows; on an HDR display the picture up to white is the same as on an SDR display, and only the light past white goes up into the headroom. `"reinhard"`: the extended Reinhard curve on luminance, softer and darker. |
| `display.hdr_exposure` | `1.0` | `HALO_HDR_EXPOSURE` | With `display.hdr`, the light of the 3D view is multiplied by this before the tone mapping, from `0.25` to `4.0`. |
| `display.hdr_paper_white` | `0` | `HALO_HDR_PAPER_WHITE` | With `display.hdr_output`: how bright the game's white (surfaces, the HUD, the menus) is on the HDR display, in nits, `80` to `500`. `0` is the display's own SDR white as the system reports it (Windows' SDR content brightness; 203 nits where it says nothing). HDR BRIGHTNESS in HDR SETUP. |
| `display.hdr_peak` | `0` | `HALO_HDR_PEAK` | With `display.hdr_output`: the brightest highlight, in nits, `400` to `10000`. `0` asks the display (its headroom over its SDR white). HDR PEAK in HDR SETUP. |
| `display.hdr_ui_nits` | `0` | `HALO_HDR_UI_NITS` | With `display.hdr_output`: the white of what is drawn over the tone mapped view (the HUD, the menus, the screen flashes), in nits, `80` to `500`, never brighter than the peak. `0` is the paper white's: the picture as before. HUD BRIGHTNESS in HDR SETUP. |
| `display.preset` | `"chupathingy"` (the original Xbox, the Xbox 360 and the Wii U: `"xbox"`; the Steam Link: `"performance"`) | `HALO_PRESET` (when it is not set, `HALO_LOOK` and `HALO_TUNING_PRESET` `"potato"`, read as an older file's two: `config_old_preset_environment`) | How the game looks and what it costs to draw, at once. `"xbox"`: the original game's look, which gives the settings it names the Xbox's values where config.toml and the environment don't set them: `display.shadow_resolution` 128, `display.lighting` `"xbox"`, `display.scoreboard_background` false, `display.high_res_hud` false, `display.high_res_text` false and `display.hud_safe_zone` `"xbox"` (each where the build has it; on the Steam Link also `display.performance_mode` false). `"chupathingy"`: every setting at its own default, the best this port draws. `"performance"`: the build's own look with the `[tuning]` knobs turned down (the limits 8, 2 and 1024, `display.particle_ticks` true, `display.shadow_resolution` 128, `display.anisotropic_filtering` 0, `display.anti_aliasing` `"off"`, `display.per_pixel_lighting` false, `display.light_effects` `"off"`, `display.resolution_scaling` `"original"`; the original Xbox's own column, `xbox_performance` in `config_tuning_knobs`: the light limits 2 and 1, `display.particle_limit` 512, `tuning.particle_thinning` 2, `tuning.effects` `"minimal"`, `tuning.shadow_pixels` 120, `tuning.object_cull_pixels` 8, `tuning.present_mode` `"adaptive"`). A value set by hand wins, and the menus' PRESET row then shows CUSTOM (`config_preset_shown`); choosing a preset there sets its settings again (`config_preset_choose`). Drawing only. Replaces `display.look` and `tuning.preset` (until v0.9.3): an older file's are read into it once (`config_retire_tuning_preset`, `config_renamed`): `"potato"` is `"performance"`, `"lan-party"` and `"retail"` leave the look's, and a setting the new preset would change from what the two gave (the Xbox look's with `"potato"`, the Chupathingy look's with `"potato"` where the build's own look is the Xbox's, the Steam Link's `display.performance_mode` under the Xbox look) is written as set by hand (`config_old_look_by_hand`). Video Setup's, the setup screen's and the Guide's PRESET. Refer to "Preset" in docs/settings.md (`config_presets_apply` in `port/linux/src/port_config.c`). |
| `display.lighting` | `"enhanced"` | `HALO_LIGHTING` | How the game is lit, in one setting. `"xbox"`: `display.light_effects` `"off"` and `display.doors_block_light` false. `"enhanced"`: every one at its default (today's). `"max"`: `display.per_pixel_lighting` true and, with modern lighting (64-bit Windows and Linux), `display.glow` `"on"`. Each fills in only what config.toml and the environment leave unset; the menus' LIGHTING row shows CUSTOM once one differs (`config_lighting_shown`), and choosing a level sets them again (`config_lighting_choose`). `display.preset`'s Xbox look gives `"xbox"`; Performance's own light values come first unless the level was chosen. A level only the preset gave shows as the one the settings have (an older file with per-pixel lighting set by hand shows MAX); nothing is written for it. Drawing only. Video Setup's, the setup screen's and the Guide's LIGHTING (`config_lighting_apply` in `port/linux/src/port_config.c`). |
| `display.shadow_resolution` | `256` (the server: `128`) | `HALO_SHADOW_RESOLUTION` | The size of the maps that the shadows of the objects are drawn in, in pixels each way: `128`, `256`, `512` or `1024` (other values go down to one of these). The game draws the shadow of each object into a map of 128x128 pixels, blurs it and projects it onto the ground. On a large screen, the edges of these shadows show steps that move when the object moves. A larger map makes the edges smooth; the blur is made wider to match, so the shadows are as soft as on the Xbox. Each doubling adds two passes of the blur. `128`: as on the Xbox. |
| `display.shadow_filtering` | `true` | `HALO_SHADOW_FILTERING` | `true`: the objects' shadows are blurred, as on the Xbox. `false`: they are drawn sharp, which can look good with a larger `display.shadow_resolution`. The console global `rasterizer_shadows_convolution` changes it until the setting changes again. Video Setup's Advanced has Soft Shadows. |
| `display.full_model_detail` | `true` (the 32-bit builds, Android and the consoles: `false`) | `HALO_FULL_MODEL_DETAIL` | `true`: every model (characters, vehicles, weapons, scenery) is drawn with its most detailed geometry at any distance, instead of the simpler versions the game uses for models far away. Drawing only: the game itself is unchanged. `false`: as on the Xbox. |
| `display.menus` | `"chupathingy"` | `HALO_MENUS` | `"chupathingy"` (the default): the Xbox's menus with Halo PC's PROFILES, SETTINGS and QUIT, the settings pages, and Online Games, in the Xbox's look. `"xbox"`: the Xbox's menus, as close to the console as can be, with Online Games. `"gearbox"` (or the older `"pc"`), the retired Gearbox menus: the Xbox menus (in this fork's browser build, whose default they were, the Chupathingy menus), said once, then written as `"xbox"` (`"chupathingy"` in the browser). The Halo PC screens are built from the files in `port/assets/menus` and a `menus` folder next to `config.toml`. A file that sets `"xbox"` (the default before 0.8.0) keeps it. Refer to "Menus". |
| `display.version_watermark` | `false` | `HALO_VERSION_WATERMARK` | `true`: the build's version ("0.7.5a (5c1a363)"), which the main menu shows small and faint in the bottom right corner, is shown there while playing too: handy for screenshots and bug reports. |
| `display.menu_language` | `"maps"` | `HALO_MENU_LANGUAGE` | The PC menus' language. `"maps"`: the language of the Custom Edition whose `loc.map` is in `custom_maps` (English without one). `"english"`: English. The port's own lines are English. |
| `display.player_names` | `"none"` | `HALO_PLAYER_NAMES` | In multiplayer, whose names are drawn above their heads: `"all"`, `"allies"`, `"enemies"` or `"none"`. Only where the game's host allows it (its `network.allow_player_names`, a dedicated server's `allow_player_names`); a host that says nothing (OpenCE's, an older build) allows none, and a name shows only on the player aimed at, as on the Xbox. An ally's name is drawn above the triangle the game shows over teammates. An enemy's name shows only within the motion sensor's reach, while the enemy is in sight and not camouflaged, so it never shows where an enemy hides. The gametype's motion tracker setting also applies: no names if it shows no players, only allies' if it shows only friends. |
| `display.player_name_scale` | `1.0` | `HALO_PLAYER_NAME_SCALE` | How large the players' names are drawn: `1.0` is three quarters of the size of the HUD's text, from `0.25` to `4`. With high-res text, larger names are rasterized at their size, so they stay sharp. |
| `display.follow_camera` | `"off"` | `HALO_FOLLOW_CAMERA` | In multiplayer, when a dead player's camera follows a living player from behind once the original death camera is done (3 seconds): a teammate in a team game, the killer (or the leader) in a game without teams. LB and RB (Q and E, or the mouse wheel, on the keyboard) switch who, and a "FOLLOWING" line near the bottom says who; it returns to the player's own view on respawn. `"long_waits"`: only when the wait to respawn is long (`display.follow_camera_after`), the player is out of lives or odd man out, or the game type holds spawns until its next round; a short respawn keeps the original death camera. `"always"`: after every death. `"off"`: the original death camera only, as on the Xbox. Only where the game's host allows it (its `network.allow_follow_camera`, a dedicated server's `allow_follow_camera`); a host that says nothing (OpenCE's, an older build) allows none. Split screen: each player's own. |
| `display.follow_camera_after` | `5.0` | `HALO_FOLLOW_CAMERA_AFTER` | For `display.follow_camera`'s `"long_waits"`: how many seconds of the wait to respawn must be left once the death camera is done for the camera to follow someone. |
| `display.death_camera` | `"xbox"` | `HALO_DEATH_CAMERA` | After a death in multiplayer: `"xbox"` moves the death camera on to other players after 15 seconds, as the original game does; `"body"` keeps it on the player's body until the respawn. Only this machine's view. |
| `display.auto_scoreboard` | `"off"` | `HALO_AUTO_SCOREBOARD` | In multiplayer, the scoreboard shown without its button held: `"dead"` while the player waits to respawn (no unit, after a death), `"always"` all game long. `"off"`: only while the button is held, as on the Xbox. Only this machine's drawing. |
| `display.lod_by_distance` | `true` | `HALO_LOD_BY_DISTANCE` | A model's level of detail (and whether a small object is drawn, or casts a shadow) from its straight-line distance to the camera, not from its depth in the view, which is less towards the edges of the screen: detail no longer changes as the camera turns in place. Visibility still culls with the view. `false`: the Xbox's, by the depth. The modes that keep the Xbox's look (`game.pack_menus` `"cex"`, Halo CE+ Xbox, and Stubbs) always use the Xbox's. Only this machine's drawing. Based on Halo 1 Unlimited by Llama Juice (AnthonyChester3D), CC0, commit f7050227. |
| `display.kill_feed` | `true` | `HALO_KILL_FEED` | In multiplayer, every player's death in the HUD's messages of the players who took no part in it, as Halo PC does (`game_engine_kill_feed_show`), the map's own lines, and a killer's `You killed %s` before a multi-kill's or a spree's line. A bystander's line takes a free line only (`hud_print_kill_feed_message`). Never on Xbox content (`map_kind_is(MAP_KIND_XBOX)`: the Xbox's maps, a pack's, Stubbs), which tells a death only to the dead player and their killer. In a network game the host's `network.kill_feed` (OpenCE's message 114) can turn it off for everyone. |
| `display.simple_colors` | `false` | `HALO_SIMPLE_COLORS` | In multiplayer games without teams, every player but the viewer is drawn red (the biped's first change color, the player's color). Team games, and the game's own colors, are left alone: only this machine's drawing. |
| `display.powerup_timers` | `false` | `HALO_POWERUP_TIMERS` | `true`: a small line of the HUD's text near the top of the view shows the seconds left on the player's active camouflage, overshield and full spectrum vision while one is on ("CAMO 12   OVERSHIELD 41"). The overshield's time is what is left of it above full: it counts down only in multiplayer, where it drains, so in campaign it shows none. Split screen: each player's own. `false`: none, as the original game. |
| `display.medals` | `false` | `HALO_MEDALS` | `true`: in a multiplayer game, each medal you earn shows as its icon at the end of the kill's line in the HUD's messages ("You killed Sarge" and a Double Kill after it), by the rules of `port/linux/src/medal_rules.h`, with the site's icons (`port/assets/medals`). Medals no kill's line took get a line of their own. A build without the icons (every console build: they need the game list) shows each medal's name as a line instead. Off by default, as Halo shows none; nothing in the game changes. The Delta Guide's SERVICE RECORD has the same switch. Medals are counted for the reports and your service record either way. |
| `display.loading_screen` | `true` | `HALO_LOADING_SCREEN` | Keep the original loading screen (the picture with the glow that crosses it) up for a while when a level loads, as loading from the Xbox's disc did; the port's loads are usually over before it shows. How long is set for each kind of game below; the default is no wait. Press A (Space or Enter on the keyboard) to skip the rest of the wait; a load that is still running finishes first. Also when the level is already loaded (a restart). Never for the main menu or a saved film. `false`: every level loads as fast as it can. |
| `display.loading_screen_campaign_seconds` | `0.0` | `HALO_LOADING_SCREEN_CAMPAIGN_SECONDS` | The least seconds the loading screen stays up when a campaign level loads on this machine alone, split screen co-op too, up to 30. A load that takes longer shows for as long as it takes. `0`: no wait. A value set in 0.8.0's `display.loading_screen_min_seconds` is moved to this setting the first time the game starts. |
| `display.loading_screen_multiplayer_seconds` | `0.0` | `HALO_LOADING_SCREEN_MULTIPLAYER_SECONDS` | The same for every other game: split screen multiplayer, system link, online and network co-op, on a machine that joins and on one that hosts and plays, up to 5: while the loading screen is held, the machine hears nothing from the network, and a host drops a machine it hears nothing from for 15 seconds. Machines already finish loading at their own times. Never on the dedicated server. `0`: no wait. |
| `display.text_chat` | `true` | `HALO_TEXT_CHAT` | Show the text chat of network games (Settings > Online > CHAT > OPENCE CHAT). `false` hides its lines, and its keys and a controller's D-pad Up open nothing. Refer to "Text chat". |
| `display.chat_style` | `"colors"` | `HALO_CHAT_STYLE` | The text chat's colours (Settings > Online > CHAT > OPENCE CHAT COLORS): `"colors"`, the player's name in their team's colour and the text a pale blue; `"white"`, all of it white, as Custom Edition. |
| `display.prepare_shaders` | `true` | `HALO_PREPARE_SHADERS` | Make a map's shaders while its loading screen is up, so the game doesn't stop for a moment to make one the first time something new is drawn: a new area, a weapon, an effect. Each map has a list of what it draws: the stock maps' comes with the game (`port/assets/shaders/stock.keys`), and the game keeps every map's own list in `cache/shader_keys`, so a custom map's shaders are ready from its second load on. The loading screen waits up to 5 seconds for them, its glow showing how far they are. What's left is made in play by bgfx's compile threads, or by an OpenGL driver that compiles in parallel; other drivers make it at its first draw, as before. The OpenGL and bgfx renderers; not the consoles yet. `false`: each shader is made when it is first drawn; the map's list in `cache/shader_keys` is still kept, so its shaders are ready once this is on again (and `tools/shader_keys.py` records with it off). |
| `display.join_screen` | `true` | `HALO_JOIN_SCREEN` | While Online Games joins a game or downloads its map, Halo's loading screen, the GPU's one that map downloads show (`game/download_screen.c`, `interface/progress_bar.c`; its light sweeps across and starts over while connecting, and follows the share of a download), with what is going on, the download's progress and B to cancel, back to the list (`game/browser_screen.c`). `false`: the small panel and the download dialog over the list. |
| `display.xbox_loading_picture` | `true` | `HALO_XBOX_LOADING_PICTURE` | `true`: the loading screen shows the Xbox's own picture, `xbox_loading.tga` in your maps folder (a PAL disc's `loading.tga` works too; NTSC discs have none), and Chupathingy's own when there is none, as after a manual install without the disc's file. `false`: always Chupathingy's. The setup screen's disc import saves a PAL disc's picture as `assets_halo/maps/xbox_loading.tga`. A picture that is not an uncompressed 24-bit TGA of 320 by 240 is skipped. On the Xbox 360 and the Wii U too; not on the original Xbox, which shows the disc's picture. |
| `display.time_remaining` | `true` | `HALO_TIME_REMAINING` | `true`: in a multiplayer game with a time limit on a Custom Edition or Halo PC map (ChupathingyCE's countdown), the HUD's messages (on the left, under the health and shield meters) count down its end as Halo Custom Edition and MCC do: `20:00 Remaining`, `15:00 Remaining`, `10:00 Remaining`, a line each minute from `5:00 Remaining` to `1:00 Remaining`, `:30 Remaining`, then a line a second from `:05 Remaining` to `:01 Remaining`, each fading as the game's messages do. A line whose time has already passed when the game starts or is joined is not shown. Each player's own setting, in a network game too: each machine counts from its own game time, so the host sends nothing for it. The Xbox game had no time limit; the countdown is on by default by the project's choice. TIME REMAINING in Settings > Network Setup > Multiplayer HUD. |
| `display.scoreboard_team_layout` | `"teams"` | `HALO_SCOREBOARD_TEAM_LAYOUT` | How the multiplayer scoreboard (hold BACK, or tab) lists a team game's players. `"teams"`: a column for each team, red on the left and blue on the right. `"score"`: all the players in order of score. With more players than fit, the mouse wheel and Page Up / Page Down scroll the scoreboard. |
| `display.scoreboard_background` | `true` | `HALO_SCOREBOARD_BACKGROUND` | `true`: the multiplayer scoreboard (hold BACK, or tab) has a panel behind its text, for clearer text. |
| `display.coop_scoreboard_stats` | `false` | `HALO_COOP_SCOREBOARD_STATS` | `true`: the network co-op scoreboard has each player's kills and deaths. The host counts each enemy a player kills (`network_coop_record_kill`: a living actor's biped of a hostile team, by the killing blow) and sends it with the players' statistics; a revert keeps the kills and deaths (`network_coop_reverting`). A multiplayer scoreboard has kills, assists and deaths outside Xbox content with no setting (`scoreboard_stats_shown`), as Halo PC's and Custom Edition's has them; Xbox content keeps score and ping. |
| `display.scoreboard_icons` | `true` | `HALO_SCOREBOARD_ICONS` | The scoreboard's icons: platform logos and the Delta mark of verified players (SCOREBOARD ICONS in Settings and the Guide). `false`: just names and scores, whatever `display.scoreboard_platforms` says. |
| `display.scoreboard_platforms` | `"auto"` | `HALO_SCOREBOARD_PLATFORMS` | A small logo of each player's platform (Windows, macOS, Linux, Android, Steam Deck, Xbox and so on) before their name on a network game's scoreboard, for players whose client sends it over Delta Peer; other players (OpenCE, retail) get no logo. `"auto"`: shown with the Chupathingy menus only, since the Xbox menus stay close to the originals. `"on"`: with any menus. `"off"`: never. Only while `display.scoreboard_icons` is on: with it off there are no logos at all. |
| `display.delta_profile` | `true` | `HALO_DELTA_PROFILE` | Delta Profile in the game: the DELTA row of Profiles (the Chupathingy menus) the "Delta:" line on a Halo profile, and Online Games' Start. `false` hides them all, and Start opens the profile's web page as before, or Link Profile while this copy is not linked. Refer to `docs/delta-implementation.md`, Delta Profile in the game. |
| `display.online_games_view` | `"public"` | `HALO_ONLINE_GAMES_VIEW` | The view Online Games opens on in a session (LB and RB switch, and the last one stays): `"all"`, `"public"` (CHUPATHINGY + PUBLIC: every game but OpenCE's dedicated servers), `"chupathingy"` (our servers and Delta hosts) or `"opence"` (OpenCE's dedicated servers). |
| `display.opence_empty_servers` | `"folded"` | `HALO_OPENCE_EMPTY_SERVERS` | The empty OpenCE dedicated servers in Online Games' ALL and OPENCE views: `"folded"` puts them in one EMPTY SERVERS row at the end (A opens and closes it; closed each session), `"shown"` lists each one at the end. |
| `display.profile_names` | `true` | `HALO_PROFILE_NAMES` | On the scoreboard, the postgame report and the lobby, players signed in to Delta show by the profile's name, in games on Delta. `false`: every player by their game name. OpenCE players, and what OpenCE players see, are unchanged. |
| `display.verified_mark` | `true` | `HALO_VERIFIED_MARK` | In games on Delta, the scoreboard shows a small Delta mark (an outline triangle) beside players whose Delta profile is proven, in the platform logos' column, and an @, a Delta or a triangle at the front of anyone else's game name is left out. `false`: no mark. OpenCE players see plain names either way. |
| `display.developer_flames` | `true` | `HALO_DEVELOPER_FLAMES` | In games on Delta, a flame on the helmet of a verified player whose certificate carries an account mark (docs/delta/link.md, "Device identity"): blue for `tester`, red for `developer`, white for `owner` (the highest one shows), drawn at the head marker from a colored copy of the map's own flame sprite, with a light of its color there for the frame (the nearest four flames; never in a tick or a saved game). Drawing only. `false`: none. |
| `display.net_info` | `false` | `HALO_NET_INFO` | In a network game, network info under the ping meter (it shows the meter too): `Loss`, the share of the host's updates that never reached a client, over the last two seconds; `Up` and `Down`, this machine's game traffic in kbit/s; and `NAT`, Open (the router forwards the port), Moderate or Strict, from what internet play learned (`--` with it off, or still looking). Halo 2 had the same facts as debug text tokens it never drew (qprs, qbwd, qbwu, qnat). Measured here; nothing is sent for it. A console build shows the ping and the loss. |
| `display.show_quit_players` | `true` | `HALO_SHOW_QUIT_PLAYERS` | `true`: players who quit stay on the multiplayer scoreboard (hold BACK, or tab) and the score in the corner, as in the original game. `false`: they are left off, and the players still in the game are ranked among themselves, as OpenCE does. Only what this machine draws changes. |
| `display.scoreboard_background_color` | `"16, 16, 16, 150"` | `HALO_SCOREBOARD_BACKGROUND_COLOR` | The colour of the scoreboard's panel: `"red, green, blue, alpha"`, each from `0` to `255`. Alpha `0` is see-through, `255` is solid. |
| `display.pause_change_teams` | `true` | `HALO_PAUSE_CHANGE_TEAMS` | In a team game, the pause menu's CHANGE TEAMS (Halo PC's, in every menu set): it asks the host to put you on the other team, and the chat says what came of it. Needs a Chupathingy host (docs/delta/peer.md, Team changes). `false` hides it. |
| `display.pause_controls` | `true` | `HALO_PAUSE_CONTROLS` | The pause menu's CONTROLS, in every menu set: the controller's buttons and the keyboard's keys (Controls above). `false` hides it. |
| `display.server_messages` | `true` | `HALO_SERVER_MESSAGES` | `true`: a warning or notice from a Delta server is drawn as a banner over the game; `false` hides the banner. The message is written to `debug.txt` either way. Kicks and bans are not affected. |
| `display.server_message_text_color` | `""` | `HALO_SERVER_MESSAGE_TEXT_COLOR` | The banner's text colour, `"#RRGGBB"` or `"#RRGGBBAA"`. Empty, or a value that does not parse (logged once): the default, light for a notice and amber for a warning. Applies to both kinds. |
| `display.server_message_border_color` | `""` | `HALO_SERVER_MESSAGE_BORDER_COLOR` | The banner's outline colour, `"#RRGGBB"` or `"#RRGGBBAA"`. Empty, or a value that does not parse: the default, blue for a notice and amber for a warning. Applies to both kinds. |
| `display.server_message_background_color` | `""` | `HALO_SERVER_MESSAGE_BACKGROUND_COLOR` | The banner's background colour, `"#RRGGBB"` or `"#RRGGBBAA"`. Empty, or a value that does not parse: the default, dark blue. |
| `chat.enabled` | `true` | `HALO_CHAT` | Text chat in network games: with other Chupathingy players over Delta Peer's `chat`, and with OpenCE players over their own chat, which the host bridges (`docs/delta/peer.md`, Chat). T says a line to everyone, Y to your team; Enter sends, Escape cancels, and while you type the keyboard drives nothing else. The lines show at the lower left above the motion sensor, in the HUD's message font and tint (a size smaller, with a heavier shadow), four at a time, and fade after 6 seconds; H shows the last ones and the players, where up and down choose one and M mutes them for you alone. Hosting, `/mute <player> [minutes]` and `/unmute <player>` typed as a line mute a player for everyone (until they leave unless minutes are given); typed in someone else's game they are never sent. `false`: no chat at all, neither said nor shown; the server's own lines still show (as `display.server_messages` says). Nothing of what is said is written down. |
| `chat.show` | `"all"` | `HALO_CHAT_SHOW` | Which players' lines show: `"all"`, `"team"` (your team's alone) or `"off"` (none; you can still talk). |
| `chat.filter` | `"mask"` | `HALO_CHAT_FILTER` | Blocked words in the lines you are shown: `"mask"` stars them out, `"hide"` leaves such a line out, `"show"` shows it as sent. The words are the blocked names list's (`port/linux/host/blocked_names.txt`, built in) and your own (`chat.filter_file`). Nobody is told and nobody is kicked. |
| `chat.filter_file` | `"chat_filter.txt"` | `HALO_CHAT_FILTER_FILE` | Your own blocked words, a file in the save folder: a word a line (blocked anywhere in a word), or `whole <word>` (only as a whole word); `#` starts a comment. |
| `chat.colors` | `true` | `HALO_CHAT_COLORS` | Chimera's color codes in names and chat lines (`^1` red to `^9` grey and its other codes, `^;` back to the line's color, `^^` a `^`), over the HUD and over the lobby, and in the lobby's player list. `false`: in the usual colors. The codes are hidden either way, in the scoreboard, the kill feed and the nameplates too; the line being typed shows them. The codes and colors are Chimera's (GPL-3.0, SnowyMouse and Aerocatia). |
| `chat.streamer_mode` | `false` | `HALO_CHAT_STREAMER_MODE` | `true`: other players' names in chat show as their team (or "Player"), and blocked words are starred out even with `chat.filter = "show"`. |
| `chat.quick_messages` | `"Nice shot\|Need backup\|On my way\|Thanks\|Good game\|Sorry"` | `HALO_CHAT_QUICK_MESSAGES` | A controller's quick lines, separated by `\|`: D-pad up shows the next, D-pad down says it (to your team in a team game). Empty: none. |
| `display.anisotropic_filtering` | `16` (the 32-bit builds, Android and the consoles: `0`) | `HALO_ANISOTROPIC_FILTERING` | Textures seen at a grazing angle (floors, walls, terrain) are sampled along the angle from finer mip levels, so they stay sharp; the Xbox game asks for none. `0` or `1`: as on the Xbox. `2`, `4`, `8` or `16`: at most that many samples (at most the GPU's); `4` keeps most of `16`'s sharpness at less cost on slower GPUs. TEXTURE FILTERING in Video Setup > Graphics. It applies to the textures of the map that have mip levels and are filtered linearly (base, detail and environment maps; lightmaps have no mip levels), not to the Xbox maps' bump maps (their palettized P8 textures), whose sharpened normals speckle the Covenant and Forerunner floors with bright pixels that anti-aliasing cannot smooth, nor to what the game renders, such as the water's ripples. On Android and the web, only where the GPU has `GL_EXT_texture_filter_anisotropic`. |
| `display.latency_meter` | `false` | `HALO_LATENCY_METER` | `true`: in a network game, your round trip to the host in milliseconds at the top right of the screen, "Ping 45 ms" with four bars: green below 80 ms, yellow below 150, red from 150. The host shows "Max ping", its slowest player's. A player's machine that has heard nothing from the host for two seconds shows "Connection problem". The round trip includes each machine's wait for its next tick, so a LAN reads 15 to 35 ms. Not shown in the menus, after the game, in a co-op cutscene or when the host plays alone. The scoreboard's pings take the same colours, and show the round trips this machine times itself (the host: each player's; a player: their own), so they agree with the meter. Nothing more is sent. Only in config.toml, not in the menus. |
| `display.shader_cache` | `true` | `HALO_SHADER_CACHE` | Windows and Linux: keep the GPU programs that the game links in `shader_cache/` in the save root, and load each from there the next time instead of linking it again, which stops the game for a frame on some drivers. `false`: link each program every time. Refer to "Files and folders". |
| `display.mcc_texture_prepare_mb` | `0` | `HALO_MCC_TEXTURE_PREPARE_MB` | Windows and Linux, MCC only: prepare large non-paletted textures during loading within this estimated GPU-storage budget in MiB, capped at 512. Zero disables it. Quality, palette behavior, and Xbox/CE texture caches are unchanged. Prepared textures remain owned by the MCC texture bridge until map unload. |
| `display.stats_log` | `false` | `HALO_STATS_LOG` | `true`: a line a second in the log with the frame rate (`fps=` the frames drawn, `shown=` the ones that went to the window), the mode, the map, the renderer and the size of the 3D view (`STATS fps=120.2 shown=120.2 mode=Slayer map=bloodgulch gpu="Adreno (TM) 735" res=1068x480`), for a bug report or to compare two builds. Nothing is drawn and nothing is sent. |
| `chat.quick_all_button` | `"off"` | `HALO_CHAT_QUICK_ALL_BUTTON` | `"back"`, `"white"` or `"black"`: held as D-pad down says a quick line, it goes to everyone in a team game. `"off"`: to your team. |
| `display.per_pixel_lighting` | `false` | `HALO_PER_PIXEL_LIGHTING` | `false`: the models (characters, weapons, vehicles, scenery) are lit at each vertex and the light is blended between them, as on the Xbox. The light across a curved surface then shows facets, and a point light that passes close lights only the vertices it reaches. `true`: the models are lit at each pixel by the same lights (the ambient light, two distant lights and two point lights), which changes their look. |
| `display.structure_culling` | `31` | `HALO_STRUCTURE_CULLING` | Which tests skip the triangles of the level (its walls, floors and terrain) that the camera cannot see before they are drawn, as bits added together: `1`, triangles outside the view; `2`, groups of triangles that all face away from the camera; `4`, single triangles that face away; `8`, smaller groups, so that more of them are skipped whole; `16`, the rooms nearest the camera first. Each test is conservative: the picture is the same, with fewer triangles drawn. `0`: the original walk, which draws every triangle of each visible room. The console's `structure_culling <bits>` changes it until the game quits, and `debug_structure_culling true` shows what was skipped (red: outside the view, blue: facing away). |
| `display.shield_glow` | `false` | `HALO_SHIELD_GLOW` | `true`: as a unit's energy shield flares (hit, charging, falling), it lights what is around it and itself, as a plasma bolt does, in the shield shader's own color (a Spartan's gold, an Elite's blue), rising and falling with the flare seen on the body. An ordinary dynamic light of the game's, drawn with a light definition the map has (`shield_glow.c`). Up to 8 units near the camera. Video Setup's Extra Effects screen sets it. In a network game, the host's `network.shield_effects` decides, unless it is `players` (each player's own) or the game is co-op (always each player's own). |
| `display.shield_glow_intensity` | `default` | `HALO_SHIELD_GLOW_INTENSITY` | The shield glow's reach and brightness: `default`, or `light_show` (three times as far, and at full strength from a third of the flare: a light is no brighter than full). The units glowing are those near any local player's camera, so each of a split screen's views has the same. Video Setup's Extra Effects screen sets it. In a network game, the host's `network.shield_effects` decides, unless it is `players` (each player's own) or the game is co-op (always each player's own). |
| `display.overshield_effect` | `false` | `HALO_OVERSHIELD_EFFECT` | `true`: the overshield's flare rises up the body from the feet as it charges, with a soft edge (2 seconds, the charge's time from a full shield; 3 from a shield that was down; 2 from any other), then stays lit, whole, for as long as the overshield lasts, its energy moving at 30% of its speed, green above 200% shield and reddish-pink through 200%, at the shader's authored brightness, whatever shield color its player chose; the shield's own flares are not drawn over it, and its glow (`display.shield_glow`) rises and stays with it. With `display.viewmodel_shield` it comes up on the first-person arms as the rise reaches them. On a cloaked player it is as faint as the active camouflage is strong, as its glow is: lit whole, it showed a cloaked player's sniper rifle or rocket launcher where the weapon reached past the body. A hit on it plays what the projectile plays on an Elite's shield (its sound, sparks and light), when the map has that effect and it only shows and sounds. `false`: the overshield as the stock game draws it. Only this machine's drawing and sounds change (`overshield_effect.c`; the rise is a fade in the vertex shader, `d3d8_gl_set_height_fade`). Video Setup's Extra Effects screen sets it. In a network game, the host's `network.shield_effects` decides, unless it is `players` (each player's own) or the game is co-op (always each player's own). |
| `display.model_detail` | `"stock"` | `HALO_MODEL_DETAIL` | Which level of detail (of up to five) each model is drawn at. The game measures a model by its size in the lines of its 480-line screen, at any resolution, so at 1440 lines a model three times larger than the levels were made for is drawn as the Xbox drew it. `"stock"`: as on the Xbox. `"native"`: measured in the lines of the display (not supersampling's), so more detail is kept at a distance at high resolutions, and small far models that the Xbox left out are drawn. `"highest"`: measured as `"native"` for which models are drawn, and those drawn at their most detailed level. With either, a part that has no geometry at the level chosen draws its most detailed level below that has some, and a level made for a model's inside (one for a size over 1000 pixels, as the top level of a10's cryotubes) is drawn only while the camera is inside the model. Models whose map gives one level (the trees and rocks of b30) do not change. On Android, which draws 480 lines, `"native"` is `"stock"`. |
| `display.reversed_depth` | `true` | `HALO_REVERSED_DEPTH` | The 32-bit desktop builds alone (the 64-bit builds' Halo 2 and Halo 3 modes read the depth buffer the other way round). `true`: the depth buffers hold 32-bit floats, reversed (1 at the near plane, 0 at the far), so that depth is about as precise far away as near. With the Xbox's 24 bits and its near plane of 0.0625 world units, surfaces a few millimetres apart (the light strips on Blood Gulch's base, 0.0016 to 0.013 world units in front of their walls, with no depth bias) are run together past some tens of world units and flicker through each other, which the Xbox's 480 lines hid. The renderer turns the game's depth around (its tests, clears, depth range and polygon offsets), and the vertex programs take the reversed depth from their projection's rows (w's row less z's), not from w - z, which would lose the precision at a distance. A z bias (decals, and lights drawn on a model, such as the Pelican's) keeps the Xbox's 24-bit depth units, added by the vertex programs: a floating-point buffer's polygon offset measures its units by the depth itself, a hundredth of the Xbox's at ten world units, and those lights sank into the hull. With either setting, a z bias's slope term is taken across the game's 480-line pixels, as on the Xbox, not across the display's smaller ones. `false`: 24 bits, as the Xbox's. Read at start. |
| `display.camo_weapon_fix` | `false` | `HALO_CAMO_WEAPON_FIX` | `true`: your camouflaged first-person weapon is drawn in the front of the depth range, so a wall close by never cuts it away. `false`: as on the Xbox, where it is drawn after the world and walls cut it. Drawing only. |
| `display.plasma_sparks` | `false` | `HALO_PLASMA_SPARKS` | `true`: the blue sparks off a live plasma grenade are drawn, at any frame rate. On the Xbox they never showed: a particle that plays one short sequence ran its frame out in its first update, a whole tick, before it was drawn, so the native builds showed them only above 30 frames a second. `false`: as on the Xbox, at any frame rate (`source/effects/particles.c`). Settings: Video Setup, Advanced, and the Guide. |
| `display.ragdolls` | `false` | `HALO_RAGDOLLS` | `true`: a character killed plays its death animation and falls limp partway through it, as in Halo 2 and Halo 3 (the ragdoll starts from the animated pose and motion as the body falls or meets the level, and is pulled toward the animation for a quarter second; a body an explosion, a melee blow or a vehicle's hit throws into the air plays its airborne death animation as it flies and goes limp as it meets the ground or a wall; one left on its feet goes limp at once), and comes to rest where it lands, instead of its death animation's last pose. Each body is a rigid body ragdoll on Rukus, Chupathingy's physics module (Jolt Physics with a C interface, `port/third_party/rukus`), made from the dying character's own model, collision model and animation graph (`game/ragdolls.c`, `game/physics_jolt.cpp`). Only the picture: the body's place, hit boxes, saved games and the network are as before, and each machine simulates its own. Four fall at once at most, twelve are kept. If the physics runs out of memory, the bodies are laid down as on the Xbox and ragdolls stay off until the setting is turned off and on again; the game goes on. `false`: as on the Xbox. `debug.ragdolls` (`HALO_RAGDOLLS_DEBUG`) logs them and lets the console's `ragdolls` tests run. Builds with Jolt only (`HALO_PORT_RAGDOLLS`). Settings: Video Setup, Advanced, and the Guide. The idea is from jojoxdk's Halo 1 MCC Box3D Physics Mod. |
| `display.doors_block_light` | `true` | `HALO_DOORS_BLOCK_LIGHT` | `true`: a closed door stops a dynamic light behind it (a plasma bolt, an explosion, a flashlight in the next room) from lighting the walls and objects on your side. Each door is matched with the level portals it covers once it has rested at each end of its travel; a moving door lets light through. Drawing only: the AI's sense of light and the network are unchanged (`source/objects/door_portals.c`). `false`: the light comes through the door, as on the Xbox. This replaces the old `debug.doors_pass_light` key, which is gone. |
| `display.light_effects` | `"auto"` | `HALO_LIGHT_EFFECTS` | Light from projectiles, muzzle flashes, glowing emitters and held weapons, with soft falloff, blocked by walls. `"high"`: all of it. `"low"`: only the shots and muzzle flashes. `"off"`: the game's own lighting, as on the Xbox. `"auto"`: `"high"`, or `"off"` on a software renderer. Drawing only. Set by `display.lighting`. Based on chestahh's dynamic lighting in GulchCE (`port/linux/game/lighting_config.c`). Desktop only. |
| `display.theme` | `"blue"` | `HALO_THEME` | The colors of the Delta Guide and the setup screen: `"blue"` (HALO BLUE), `"green"` (DASHBOARD GREEN), `"orange"` (VISOR ORANGE), `"live"` (LIVE ORANGE) or `"red"` (CHUPATHINGY RED). A change shows at once. |
| `display.particle_limit` | `4096` (the Switch: `2048`, the Xbox 360 and the original Xbox: `1024`) | `HALO_PARTICLE_LIMIT` | The most particles alive at once (sparks, smoke, casings, debris). When it is full, the oldest makes room for a new one. The Xbox had 1024. `0`: the port's own 8192. On the original Xbox 1024 is its pool's, so at it a full pool makes no new particle, as retail (`particles.c`). Changes at once. |
| `display.particle_ticks` | `false` (consoles: `true`) | `HALO_PARTICLE_TICKS` | `true`: particles not attached to an object move once a 30 Hz tick, as on the Xbox, and are drawn smoothly between ticks. That saves collision tests. `false`: they move every frame, which is smoother at high refresh rates. Takes effect at the next map. |
| `display.dynamic_light_limit` | `0` (consoles: `8`; the original Xbox: `0`) | `HALO_DYNAMIC_LIGHT_LIMIT` | The most dynamic lights (muzzle flashes, plasma, explosions) that light the level at once. The biggest on screen light the walls and floor; the rest light only the objects near them. `0`: no limit, as on the Xbox. Changes at once. |
| `display.specular_light_limit` | `0` (consoles: `2`; the original Xbox: `0`) | `HALO_SPECULAR_LIGHT_LIMIT` | Of those lights, the most that also add their shine to metal and wet floors. The first-person weapon's go first. `0`: no limit, as on the Xbox. Changes at once. |
| `tuning.present_mode` | `"vblank"` | `HALO_PRESENT_MODE` | With V-Sync: `"vblank"` waits for the display. `"adaptive"` shows a late frame at once (a swap interval of -1, or the original Xbox's `*_OR_IMMEDIATE` intervals); a driver that refuses it waits, and the log says so. OpenGL and Vulkan (FIFO_RELAXED: bgfx's and the Android Vulkan renderer's) on Windows, Linux and Android, and the original Xbox; Direct3D 11 waits, as the log says; not with VRR. Not in the Mac's config.toml, where neither OpenGL nor Metal can. Read at start. V-SYNC's ADAPTIVE in the menus. |
| `tuning.menu_fps` | `30` | `HALO_MENU_FPS` | The Steam Deck build only (docs/steamdeck.md): the frame rate of the menus, the pause menu and the Guide, to save the battery. `0` draws them at `display.max_fps`. The loading screen isn't capped. The STEAM DECK page's MENU FRAME RATE (`menus_frame_interval_ns` in `port/linux/src/sdl_platform.c`). |
| `tuning.frame_wait` | `"sleep"` | `HALO_FRAME_WAIT` | The Steam Deck build only: how a frame waits for its turn under `display.max_fps`. `"sleep"` sleeps the whole wait at once, so the processor rests, and a frame may start up to a millisecond late. `"precise"` sleeps in 1 ms steps and spins at the end, as the other builds do. The STEAM DECK page's FRAME WAIT (`frame_wait_ns`). |
| `tuning.particle_thinning` | `1` | `HALO_PARTICLE_THINNING` | Draws one in this many (1 to 4) of the loose particles in view: on no object, nor the first-person weapon (`render_particles.c`), and the particles of particle systems on no object (`particle_systems.c`). Chosen by the particle's slot, so each is drawn or not for its whole life. A thinned particle still counts as drawn (the game deletes one not drawn for a while) and takes its first sprite's local random number as before: only its sprite is not built. In a network game it thins only past 1024 loose particles in view, and never a particle system's. Changes at once. |
| `tuning.effects` | `"full"` | `HALO_TUNING_EFFECTS` | `"reduced"` leaves out `lights_render_specular`, the specular lightmaps, the reflection masks, mirrors (and the mirror's own view) and reflections, and the detail objects. `"minimal"` also leaves out the decals (all five layers), the weather's sprites (after its update), the contrails and the lens flares with their occlusion tests. In a network game the detail objects, weather, contrails and lens flares are drawn. Changes at once. |
| `tuning.shadow_pixels` | `30` | `HALO_SHADOW_PIXELS` | The size (30 to 400) an object must look on screen, in pixels across, to cast a shadow: the Xbox's `OBJECT_SHADOW_MINIMUM_PIXELS` by default. Above 30 an object too small for one is passed over before its lighting is prepared, and a shadow fades in over 15 pixels from the new size. Changes at once. |
| `tuning.object_cull_pixels` | `0` | `HALO_OBJECT_CULL_PIXELS` | Objects that look smaller than this (0 to 16 pixels across) are left out of the rendered list (`find_rendered_objects`), before they are lit or cast a shadow. Never one with a child or a widget, nor the camera's own. In a network game only items (weapons, equipment, garbage). `0` keeps every one. Changes at once. |
| `tuning.texture_cache` | `"auto"` | none | The original Xbox only: the texture cache in MB, held between 19 MB and what the memory class allows (a 128 or 256 MB console's own size; on a 64 MB console what is free with the main loop's reserve still left). `"auto"`: the console's own. Read at start. |
| `display.crt_filter` | `false` | `HALO_CRT_FILTER=1` sets `true` | `true`: a CRT look over the picture (scanlines, curvature, a phosphor mask). Only the `bgfx` renderer has it for now. |
| `display.dithering` | `false` | `HALO_DITHERING` | `true`: hides the steps in skies, fog and glows in a fine, still grain. The picture is drawn in 16 bits a channel (twice the back buffer's memory), then each pixel goes to the window's shade below or above it, so an area's color is the finer one. The HUD, text, black and white stay exactly as they are. Screenshots are taken before it. Only the `bgfx` renderer has it for now. Based on Guven's dithering in OpenCE. |
| `display.vulkan_blocklist` | `true` | `HALO_VULKAN_BLOCKLIST` | Windows and Linux, with the `bgfx` renderer: skip Vulkan drivers known to be broken or slow on older computers (nouveau's Vulkan before Turing, NVIDIA older than 470, Mesa's Vulkan for Ivy Bridge, Haswell and Bay Trail, software Vulkan) and draw with OpenGL (on Windows, Direct3D 11 first). On Windows it also starts NVIDIA cards on Direct3D 11 while `display.renderer` follows the default (Direct3D 12 flashed frames white there in 0.9.3a, #4712); `renderer = "d3d12"` in the file keeps Direct3D 12. `false` tries both anyway. |
| `display.gl_buffer_ring` | `true` | `HALO_GL_BUFFER_RING` | Desktop builds, OpenGL: `true` (the default since 0.9.3c) streams each frame's vertices and indices through a ring of three buffers made once, each reused when a fence says the GPU is done with it, instead of orphaning the 32 MB stream buffer and 8 MB index buffer every frame (new storage from the driver each time). Drivers without fences keep orphaning. `false` gives the old way back. The log says `renderer: stream buffers in a ring of 3` when it is on. Read at start-up. |
| `audio.enabled` | `true` | `HALO_NO_AUDIO=1` sets `false` | `false`: no audio device. The sound continues without output. |
| `audio.volume` | `1.0` | `HALO_VOLUME` | The master volume. |
| `audio.music_volume` | `1.0` | `HALO_MUSIC_VOLUME` | The music's volume, of the master volume. |
| `audio.effects_volume` | `1.0` | `HALO_EFFECTS_VOLUME` | The volume of the other sounds (effects and speech), of the master volume. |
| `audio.buffer_frames` | `2048` on macOS, `1024` on Android, `512` elsewhere | `HALO_AUDIO_BUFFER_FRAMES` | The audio device's buffer, in sample frames at 48 kHz, from `64` to `8192`. Larger rides out stalls that would cut the sound out; smaller has less delay (512 is 11 ms, 1024 is 21 ms, 2048 is 43 ms). |
| `audio.channels` | `"auto"` | `HALO_AUDIO_CHANNELS` | `"stereo"`, `"5.1"` or `"7.1"`: surround sound as with Dolby Digital on the Xbox. The game sends its 2D sounds to the center and back speakers as the Xbox did, 3D sounds are panned around the front and back speakers (and the sides on 7.1), and the reverberation plays from all of them. `"auto"`: 5.1 on a device of 6 channels, 7.1 on one of 8, else stereo (a device of some other count is more likely an audio interface's outputs than speakers). The LFE channel is left to the receiver's bass management, as on the Xbox. Read when the game starts. Desktop only. Audio Setup: Speakers. |
| `audio.spatial` | `"headphones"` (consoles: `"reverb"`) | `HALO_AUDIO_SPATIAL` | `"headphones"`: 3D sounds are rendered for headphones (binaural, with head-related transfer functions): each is filtered as the head and ears would hear it from its direction, the far ear a little later, so it sounds in front, behind, to the side, above or below you instead of between your ears, and the world reverberates as the place the player is in does (the maps' sound environments, as the I3DL2 reverb of the Xbox did). This matches the Xbox, which filtered every 3D sound for direction, on TV stereo too, so it is the default; it is the Xbox's own HRTF, nine bands and a delay per ear fitted to recordings of an Xbox (`src/dsound_xbox_hrtf.inl`). Close sounds (your own footsteps and weapons) stay centered as with the stereo pan. `"reverb"`: the reverb with the stereo pan, for speakers. `"auto"`: headphones when the output's name says it is headphones (a headset, AirPods, "Headphones"), checked again when the output changes, else reverb. `"off"`: neither (sounds behind a wall are still muffled). `"hrtf"`: the HRTF without the reverb. The HRTF is for stereo output only; changes take effect at once. While it isn't set, an older file's `audio.hrtf` (`HALO_AUDIO_HRTF`) and `audio.reverb` (`HALO_REVERB`) decide, as before; picking 3D AUDIO comments them out. Audio Setup: 3D AUDIO. |
| `audio.hit_sounds` | `false` | `HALO_HIT_SOUNDS` | `true`: a short tone (the map's own "ting") when your shot or blow hits another player in a multiplayer game, as Halo PC's HUD played, on the host and as a client. `false`, the default, is the Xbox's: none. Audio Setup: Hit Sounds; the Guide and the setup screen have it too. On a map without a ting (the Xbox's), the ting comes from the player's own Custom Edition `sounds.map` in `assets_halo/ce`, else Halo PC's own `sounds.map` in `assets_halo/pc`, else `audio.hit_sound_file`, else none (port/linux/game/hit_sound.c). |
| `audio.hit_sound_file` | `""` | `HALO_HIT_SOUND_FILE` | A sound file (WAV 16-bit PCM, or Ogg Vorbis, any length; its first 2 seconds play) for hit sounds on maps without a ting, when neither Custom Edition's `sounds.map` (in `assets_halo/ce`) nor Halo PC's (in `assets_halo/pc`) is there. A name alone means a file in `data/sounds` next to the maps folder. Empty, the default: none. |
| `audio.doppler` | `true` | `HALO_AUDIO_DOPPLER` | `true`: moving sounds are Doppler shifted, higher coming at you and lower going away (a Warthog, a Banshee, a projectile going past), from the velocities the game gives each sound, as the Xbox's DirectSound shifted them. `false`: every sound plays at its own pitch. Audio Setup: Doppler. |
| `audio.reverb` | `true` (the Steam Link: `false`) | `HALO_REVERB` | `true`: the sounds of the world reverberate as the place the player is in does: the sound environments of the maps (a corridor, a cave, a large hall, outdoors) set the reverberation, as the I3DL2 reverb of the Xbox did. A sound behind a wall or a door is muffled in it too. `false`: no reverberation (sounds behind a wall are still muffled). |
| `audio.talking_timer` | `false` | `HALO_TALKING_TIMER` | Video Setup > INTERFACE, and MULTIPLAYER HUD in a game's Network Setup. Call the game clock aloud in multiplayer: the seconds left in each minute, a countdown from 10, and each minute as it turns, up to 30 minutes. |
| `audio.timer_volume` | `0.8` | `HALO_TIMER_VOLUME` | The volume of the talking timer's voice, of the master volume. `0.8` plays its clips at their recorded level; `1.0` is 25% louder. |
| `audio.stereo_doppler` | `false` | `HALO_STEREO_DOPPLER` | `true`: a stereo sound placed in the world (an engine, a rocket in flight) rises in pitch as it comes towards the player and falls as it goes away, as the 3D sounds do. `false`: stereo sounds play at their own pitch, as the Xbox played them. Audio Setup's SOUND PROCESSING screen sets it. |
| `audio.resampler` | `"xbox"` | `HALO_AUDIO_RESAMPLER` | Convert sounds to 48 kHz with the measured Xbox direct-path kernel (`"xbox"`, default), a band-limited low pass (`"sinc"`), or interpolation between neighbouring samples (`"linear"`). The room send has its own Xbox kernel. Audio Setup's SOUND PROCESSING screen also sets HRTF and reverb. |
| `audio.voice_chat` | `"push_to_talk"` | `HALO_VOICE_CHAT` | **Browser build only** (and the Android app's 32-bit build: OpenCE's voice chat, `network_voice.c`; the desktop and the other Android builds have ChupathingyCE's, rows below). How you talk in voice chat: `"push_to_talk"` (while `controls.push_to_talk` is held; the microphone opens when you first press it), `"open_mic"` (when the microphone hears speech), or `"off"`. You hear the other players in every case. Refer to "Voice chat". |
| `audio.voice_volume` | `1.0` | `HALO_VOICE_VOLUME` | **Browser build only** (and the Android app's 32-bit build: OpenCE's voice chat, `network_voice.c`; the desktop and the other Android builds have ChupathingyCE's, rows below). The volume of the voices of the other players, `0` to `2`. |
| `audio.voice_chat` (desktop, Android) | `"push_to_talk"` (the consoles: `"off"`) | `HALO_VOICE_CHAT` | ChupathingyCE's voice chat (`voice_game.c`, over Delta Peer): `"push_to_talk"` (hold `controls.push_to_talk`, V, or the D-pad right), `"open_mic"` (talks while you speak) or `"off"`, which also hears nobody. The microphone opens only when you first talk; voice goes through the game's host and is never recorded. Settings > Audio > VOICE CHAT sets it. |
| `audio.voice_channel` | `"team"` | `HALO_VOICE_CHANNEL` | The channel you talk on: `"party"`, `"team"`, `"proximity"` (players near you, heard from where you are) or `"everyone"` (if the host allows it). `controls.voice_channel` (B), or the D-pad left, switches it. |
| `audio.voice_volume` (desktop, Android) | `1.0` | `HALO_VOICE_VOLUME` | The volume of other players' voices, `0.0` to `2.0`. |
| `audio.voice_volume_party`, `audio.voice_volume_team`, `audio.voice_volume_proximity`, `audio.voice_volume_everyone` | `1.0` | `HALO_VOICE_VOLUME_PARTY` and so on | Each channel's volume, `0.0` to `2.0`; `0` turns it off, and the host then sends none of it. |
| `audio.voice_input_device` | `""` | `HALO_VOICE_INPUT_DEVICE` | The microphone, by its system name. Empty: `audio.input_device` (Settings > Audio > INPUT DEVICE), or the system's. |
| `audio.voice_open_mic_level` | `0.01` | `HALO_VOICE_OPEN_MIC_LEVEL` | How loud you must be for open mic to send, `0.001` to `1.0`. |
| `audio.voice_positional` | `true` | `HALO_VOICE_POSITIONAL` | `true`: proximity voices come from where the players are, with the game's 3D sound (and Headphone 3D). `false`: they are panned and faded only. |
| `display.voice_speakers` | `true` | `HALO_VOICE_SPEAKERS` | Who is talking in voice chat, small, at the top right. |
| `audio.output_device`, `audio.input_device` | `"default"` | `HALO_AUDIO_OUTPUT_DEVICE`, `HALO_AUDIO_INPUT_DEVICE` | The speakers and the microphone, by the name that Settings > Audio shows, or `"default"` for the device of the system. If the device is not found, the game uses the device of the system. Not on Android. |
| `audio.resampling` | `"sinc"` (the Steam Link: `"linear"`) | `HALO_AUDIO_RESAMPLING` | How the sounds, most of them recorded at 22 kHz, are brought to the output's 48 kHz. `"sinc"`: a windowed sinc low pass keeps each sound's band (flat to about 9 kHz for a 22 kHz sound) and nothing above it. `"linear"`: linear interpolation, as before OpenCE's build 130: the top of each sound's band is duller (-4 dB at 8 kHz) and images of the band reach up to 22 kHz, a brighter, grainier sound. ChupathingyCE's name for the choice `audio.resampler` makes (Audio Setup's Sound Processing screen sets that one): either set to `"linear"` resamples linearly. |
| `input.mouse_sensitivity` | `1.0` | `HALO_MOUSE_SENSITIVITY` | The multiplier for the mouse aim. |
| `input.mouse_vertical_sensitivity` | `0.0` | `HALO_MOUSE_VERTICAL_SENSITIVITY` | The multiplier for the vertical mouse aim. `0`: the same as `input.mouse_sensitivity`. |
| `input.controller_vibration` | `true` | `HALO_CONTROLLER_VIBRATION` | `true`: the game may shake the controller (weapons, explosions, hits, vehicles, the Delta Guide's buzz; the phone too with the touch controls). `false`: no rumble reaches the hardware. Applied where the SDL rumble call is made (`src/xinput_sdl.c`). `HALO_RUMBLE_LOG=1` logs the calls it drops. |
| `input.playstation_kernel_driver` | `false` | `HALO_PLAYSTATION_KERNEL_DRIVER` | Linux: `true` drives a PlayStation controller (DualSense, DualShock 4) through the kernel's driver of it (`hid-playstation` since Linux 5.12, `hid-sony`): its buttons, sticks, triggers and rumble, with no setup, but not its lightbar. `false`: SDL's own driver, which needs access to the controller's `/dev/hidraw` device, as Steam's udev rules give it (`steam-devices`, or Steam installed). Read at start-up. |
| `input.left_stick_dead_zone` | `-1` | `HALO_LEFT_STICK_DEAD_ZONE` | How far the controller's left stick moves before it moves the player, in percent of its travel (`0` to `50`). Lower for finer control, higher for a worn stick that drifts. `-1`: the game's own (9000 of 32767, about 27%). On Android, the touch controls' stick too. Controls Setup > Gamepad > Settings > Stick Dead Zones sets it. |
| `input.right_stick_dead_zone` | `-1` | `HALO_RIGHT_STICK_DEAD_ZONE` | The same for the right stick, which turns the view. |
| `input.invert_mouse` | `false` | `HALO_MOUSE_INVERT=1` sets `true` | `true`: the vertical mouse aim is inverted. The Pillar of Autumn's look test sets it too when you answer it with the keyboard and mouse. |
| `input.keyboard_prompts` | `true` | `HALO_KEYBOARD_PROMPTS` | Not in the menus: every button prompt follows the device used last. While the keyboard or mouse was used last (or, on the desktop, no controller is connected), the prompts show keys, as Halo PC's did: the HUD's messages name the bound key in brackets ("Hold [E] to pick up"), "Hold BACK for score" names the scoreboard key, and the menus' button pictures ("A = SELECT") become key caps of the keys that press them (Enter, Backspace, Tab, E). With the Chupathingy menus the keys are named in capitals, as the Xbox names BACK ("Hold [SPACE] to jump", "Hold TAB for score"); the Xbox's menus keep Halo PC's wording ("[Space]", 'Hold "Tab" for score'). A controller's button press switches them back. `false` keeps the controller's buttons everywhere, whatever was used last. |
| `input.button_style` | `"auto"` | `HALO_BUTTON_STYLE` | The buttons the prompts show (`src/ui_overlay.c`): `"auto"`, the device used last; else one style for every pad: `"duke"`, `"xbox"`, `"xbox_360"`, `"xbox_slim"`, `"playstation"` or `"switch"` (the keyboard keeps its key caps). The Xbox 360's and the Xbox Slim's are chester's redraws (`port/assets/buttons_360`). The Duke's, and the PlayStation's and Switch's face buttons, are DKrumpp's HD buttons (`port/assets/buttons_hd`, in the builds with `HALO_HD_BUTTONS`); an Xbox pad's are snapchipper's. The high-res HUD's button art (`src/controller_buttons.c`, OpenCE's) follows it too: AUTO the controller in use, else the family chosen, in its classic art. |
| `input.button_look` | `"gem"` | `HALO_BUTTON_LOOK` | DKrumpp's buttons in the menus and the Delta Guide: `"gem"` or `"flat"`; `"dark_gems"` draws the Duke's A, B, X and Y as the menus' own (`port/assets/buttons_dark`). |
| `input.hud_buttons` | `"classic"` | `HALO_HUD_BUTTONS` | A game's prompts' buttons (`game/hud_buttons.c`): `"classic"`, the map's own pictures; `"hd"`, `input.button_style`'s in the flat look, where the map's picture goes. |
| `input.adaptive_triggers` | `false` | `HALO_ADAPTIVE_TRIGGERS` | Video Setup > INTERFACE (desktop builds). `true`: a PS5 DualSense's (or DualSense Edge's) triggers feel like the weapon: the physical trigger mapped to fire (R2 by default) has a hold and a click for each kind of weapon (the pistol, the shotgun, the assault rifle, the sniper rifle, the plasma weapons), a kick at each shot, and is free while you reload or switch; it clicks dry when the weapon is empty and locks while a plasma weapon is overheated. The grenade trigger (L2 by default) is light while you zoom and a hair trigger while you have grenades. A trigger mapped to zoom has resistance while zoomed. Only L2/R2 have actuators; other actions leave them free, and firing on another button produces no trigger kick. Pause, menus, death and map/checkpoint changes clear feedback history. Other controllers are never touched. SDL's own driver sends the effects; with `input.playstation_kernel_driver` on Linux they are written to the controller's `/dev/hidraw` device, which needs the same access as SDL's driver (Steam's udev rules), and `debug.txt` says if it is not there. The triggers are let go at exit and when the setting is turned off; after a crash they stay set until the controller reconnects. |
| `input.trigger_strength` | `"normal"` | `HALO_TRIGGER_STRENGTH` | Video Setup > INTERFACE (desktop builds). When Adaptive Triggers is on, `"light"` gives both triggers a hair trigger with a small tick early in the pull. `"normal"` uses the standard effects. `"strong"` makes holds, clicks, kicks and buzzes firmer. |
| `input.lightbar` | `"off"` | `HALO_LIGHTBAR` | Video Setup > INTERFACE (desktop builds). `"player_color"`: a DualSense's lightbar is your color (your team's in a team game, your armor's otherwise) and its player lights show your split-screen player number. `"off"`: they are left alone; turned off or leaving a player context, the hidraw backend restores blue and clears player lights; SDL restores the original player index and its default lightbar color. SDL cannot recover another application's custom color. |
| `input.mouse_aim_assist` | `false` | `HALO_MOUSE_AIM_ASSIST` | `true`: the magnetism of the controller also operates for the mouse. `false`: when the mouse moved after the right stick, the view is not slowed or dragged by a target. The autoaim of the bullets operates in both cases. |
| `controls.<action>` | (the table in "Controls") | `HALO_KEY_<ACTION>` | The keys and mouse buttons of an action, up to two, separated by a comma: `move_forward`, `move_backward`, `strafe_left`, `strafe_right`, `jump`, `crouch`, `fire`, `throw_grenade`, `melee`, `reload`, `zoom`, `switch_weapon`, `switch_grenade`, `action`, `flashlight`, `scoreboard`, `pause`, `screenshot` (F10; not on Android or in the browser), `push_to_talk`. Keys by their names (`"W"`, `"Space"`, `"Left Ctrl"`, `"F1"`), and `"Mouse Left"`, `"Mouse Right"`, `"Mouse Middle"`, `"Mouse 4"`, `"Mouse 5"`, `"Wheel"` (either way), `"Wheel Up"`, `"Wheel Down"`. In the browser build, `crouch` is `"C"` alone. |
| `input.mouse_zoom_sensitivity` | `1.0` | `HALO_MOUSE_ZOOM_SENSITIVITY` | How fast the mouse turns while zoomed in, on top of the zoom's own slowing (the turn divided by the magnification, as before): `1` (100%) as before, `0.5` half as fast, `0.1` to `4`. Controls Setup's mouse settings have Zoom Sensitivity. |
| `input.stick_zoom_sensitivity` | `1.0` | `HALO_STICK_ZOOM_SENSITIVITY` | The same for the controller's right stick. Controls Setup's controller settings have Zoom Sensitivity. |
| `input.gyro_aim` | `"false"` | `HALO_GYRO_AIM` | Aim with the controller's gyroscope, read through SDL's sensors: a DualSense, DualShock 4, Switch Pro Controller or Joy-Con, the Steam Deck's own controls (with Steam Input off for the game). `"true"`: always; `"zoom"`: only while zoomed in; `"false"`: never. Each local player uses their own controller. The turn is added to the view as the mouse's is (`src/gyro_aim.c`: the bias learnt while the controller lies still, small motion smoothed and a deadzone, from Lord BirchWood's Vita port). Controls Setup's controller has a GYRO page. |
| `input.gyro_sensitivity_horizontal`, `input.gyro_sensitivity_vertical` | `1.0`, `1.0` | `HALO_GYRO_SENSITIVITY_HORIZONTAL`, `HALO_GYRO_SENSITIVITY_VERTICAL` | How far the view turns for the controller's turn, from 0.25 to 10. On the desktop and Android `1` is the same angle as the controller turned; each platform keeps its own scale, and the Switch's `1` turns 1.5 times as far (its host scales the sensor). |
| `input.gyro_invert_horizontal`, `input.gyro_invert_vertical` | `false`, `false` | `HALO_GYRO_INVERT_HORIZONTAL`, `HALO_GYRO_INVERT_VERTICAL` | Invert the gyroscope's left and right, or its up and down. The stick's invert is separate. |
| `input.gyro_horizontal_axis` | `"yaw"` | `HALO_GYRO_HORIZONTAL_AXIS` | What turns the view left and right: `"yaw"`, turning the controller, or `"roll"`, tilting it like a steering wheel. |
| `input.gyro_deadzone` | `0.75` | `HALO_GYRO_DEADZONE` | Motion slower than this, in degrees a second, does not turn the view. From 0 to 10. |
| `controls.controller_layout` | `""` | `HALO_CONTROLLER_LAYOUT` | The controller's Custom button layout, which Controller Buttons writes: `"action=button"` for each action, separated by commas (`jump`, `switch_grenade`, `action`, `switch_weapon`, `melee`, `flashlight`, `throw_grenade`, `fire`, `crouch`, `zoom`; `A`, `B`, `X`, `Y`, `LB`, `RB`, `LT`, `RT`, `LS`, `RS`, LB and RB being the Duke's White and Black). An action left out keeps its default button; no button is ever on two actions. Used by profiles whose button layout is Custom. Empty: the default layout. |
| `game.downloaded_maps` | `""` | `HALO_DOWNLOADED_MAPS` | Maps also played as downloaded maps (a map the game downloads is marked so by itself): their names as the game names them (`bloodgulch`, `hugeass@ce`), separated by commas, or `"*"` for all the maps. The scripts of a downloaded map cannot change the settings of the player or the games of other players. `debug.txt` names what the game refused. |
| `game.pack_menus` | `""` | `HALO_PACK_MENUS` | On the builds with the setup screen, the game sets it for each run from `launcher.mode`, and a new file leaves it out; a file that has it and `HALO_PACK_MENUS` still work. Play with an Xbox map pack's own menus, by the pack's folder name: `"cex"` loads `assets_halo/cex/ui.map` (Halo CE+ Xbox's) in place of the game's `ui.map`, its multiplayer maps being the pack's (`<file>@cex`) and its scripts allowed to start the pack's own levels when the library knows the pack, and its movies played from `assets_halo/cex/bink/` when it has them. Empty: the game's menus. Takes effect after a restart. Refer to "Xbox map packs" in [docs/maps.md](../../docs/maps.md#xbox-map-packs). |
| `game.mods` | `true` | `HALO_MODS` | Play the mods in the `mods` folder beside `assets_halo`: Halo Editing Kit tag files (sounds for now) over a map's own, as a resource pack, in a load order `mods/load_order.toml` keeps. Nothing happens while the folder is empty, and the log says so. Local games only: a network game plays the map's own tags until the host's content can be checked. `mods_list`, `mods_reload` and `mods_enable` at the console. See [docs/mods.md](../../docs/mods.md). |
| `game.bomb_spawns` | `""` | `HALO_BOMB_SPAWNS` | Where a Bomb or Grifball game you host puts the bomb on a map: `"<map> <x> <y> [<z>]"` (the map as a playlist names it: `bloodgulch`, `timberland@ce`), entries separated by commas. The bomb rests on the first ground under the point (from a little over its height, when given). A map not named has the game's own spot: Blood Gulch's halfway between its teleporters' exits, any other map's halfway between the goals. Only the host's setting counts. |
| `game.bomb_arm_time` | `1.0` | `HALO_BOMB_ARM_TIME` | In a Bomb or Grifball game you host, the seconds the bomb takes to arm once it is planted in the enemy goal, up to 10. A defender who reaches it in time saves it, and it resets with no score. `0`: it scores the moment it is planted. |
| `game.bomb_open_pitch_speed` | `0` | `HALO_BOMB_OPEN_PITCH_SPEED` | Everyone's speed in a Grifball: Open Pitch game you host, in percent (50 to 200; the carrier's 115% on top stops at 200). `0`: the game type's own, 175. |
| `game.bomb_open_pitch_carrier_health`, `game.bomb_open_pitch_carrier_resistance` | `0`, `0` | `HALO_BOMB_OPEN_PITCH_CARRIER_HEALTH`, `HALO_BOMB_OPEN_PITCH_CARRIER_RESISTANCE` | The bomb carrier in a Grifball: Open Pitch game you host: health in percent of everyone's, damage resistance in percent. `0`: the game type's own, 400 each (the carrier lives through one melee blow, not two). |
| `game.bomb_open_pitch_carrier_shields` | `"none"` | `HALO_BOMB_OPEN_PITCH_CARRIER_SHIELDS` | The bomb carrier's shields in a Grifball: Open Pitch game you host: `"none"`, `"normal"` or `"overshield"`. |
| `game.bomb_open_pitch_fumble` | `true` | `HALO_BOMB_OPEN_PITCH_FUMBLE` | `true`: in a Grifball: Open Pitch game you host, a melee blow that doesn't kill the bomb carrier knocks the bomb out of their hands. |
| `game.console_log` | `"none"` | `HALO_CONSOLE_LOG` | What the console shows on the screen. `"none"`: only the asserts that stop the game. `"important"`: bans, players that the host drops for cheating, the reasons that the game refuses a command, and the asserts that stop the game. `"all"`: all the lines. The output of a command always shows. `debug.txt` gets all the lines. The developer console's own output is drawn only while the console is open (`terminal_render 2`, the default); `terminal_render 1` draws it all the time and `0` never. |
| `launcher.show_at_start` | `"when_needed"` | `HALO_LAUNCHER_SHOW` | When the setup screen opens before the game: `"when_needed"` (the first start, missing maps, `--setup`, or Shift or a controller's Back held at start) or `"always"`. Refer to "Start the game". |
| `launcher.hold_to_open` | `true` | `HALO_LAUNCHER_HOLD` | `true`: Shift or a controller's Back held at start opens the setup screen. |
| `launcher.game_list` | `"list"` | `HALO_LAUNCHER_GAME_LIST` | How the setup screen's Play shows the ways to play: `"list"` (rows) or `"shelf"` (banners, with pictures of your own from `banners/<id>.png` and `banners/<id>_hero.png` in the game data folder). GAME LIST in the setup screen's SETTINGS. Refer to "Start the game". |
| `launcher.menu_entry` | `true` | `HALO_LAUNCHER_MENU_ENTRY` | `true`: ADVANCED SETUP in the menus' settings starts the game again on the setup screen. `false`: it is left out. |
| `launcher.mode` | `"ask"` | `HALO_LAUNCHER_MODE` | With more than one way to play (a pack with its own menus): `"ask"` picks on the setup screen at each start, or the way to start in: `"vanilla"`, or a pack's id such as `"cex"`. Until v0.9.3 this was two settings, `launcher.mode_choice` (`"ask"` or `"default"`) and `launcher.default_mode`: a file that has them and not `launcher.mode` starts as they say. Their variables still work: while `HALO_LAUNCHER_MODE` isn't set, `HALO_LAUNCHER_MODE_CHOICE` decides whether it asks and `HALO_LAUNCHER_DEFAULT_MODE` the mode it names, over the file's `launcher.mode`. A pick on the setup screen writes `launcher.mode` and comments the older lines out (a mode, both; ALWAYS ASK, `mode_choice` only). With `"ask"`, Play shows an older file's `default_mode` first, and Steam Deck Game Mode plays it; once a mode has been picked and then ALWAYS ASK, that older line is gone, so Play shows Vanilla first and Game Mode plays it (or the pack `game.pack_menus` names). Refer to "Start the game". |
| `game.language` | `""` | `HALO_LANGUAGE` | The language of the menus: `ja`, `de`, `fr`, `es` or `it`. Empty: English. |
| `game.enhanced_animations` | `true` | `HALO_ENHANCED_ANIMATIONS` | `true`: the player bipeds' grenade throws keep their legs moving, blended by speed and direction (crouched throws stay crouched, throws in the air use the jump's legs), Warthog and Scorpion riders stay seated to throw and let go of the grips to throw and reload, and a player turns with the aim while throwing, as while meleeing, and in the air, as while running (the original froze the body in a jump and kept the aim within its aiming screen about it, so a shot after turning in the air went between the jump's facing and the crosshair). `false`: the original animations, which freeze the legs during a throw and stand a rider up and the body in the air. The turning with the aim (throwing, in the air) moves where shots go, so in a network game every player turns so whatever this says; `false` turns it off only in a game of one machine. Only in config.toml, not in the menus. |
| `game.unlock_all_levels` | `false` | `HALO_UNLOCK_ALL_LEVELS` | `true`: a profile created afterward starts with all the campaign levels finished on all the difficulties. `false`: a new profile starts at The Pillar of Autumn, and each level opens when you finish the level before it, as on the Xbox. Existing profiles keep their progress. To start a profile over, type `profile_reset_campaign` in the console. |
| `bots.count` | `0` | `HALO_BOTS` | Computer players (bots) in a local (split screen) Slayer game: `0` to `15` join its lobby with the players, as far as the game has room. Not in system link or internet games. `0`: none, as in the stock game. Refer to "Bots". |
| `bots.skill` | `"normal"` | `HALO_BOT_SKILL` | How well the bots play: `"recruit"`, `"easy"`, `"normal"`, `"heroic"`, `"veteran"` or `"legendary"`: how soon they react, how far and how wide they see, how large their aim error is and how fast it settles, how fast they turn, and how they fight. `"easy"`, `"normal"`, `"heroic"` and `"legendary"` keep their numbers; `"recruit"` is below `"easy"`, and `"veteran"` halfway from `"heroic"` to `"legendary"`. Refer to "Bots". |
| `bots.teams` | `"even"` | `HALO_BOT_TEAMS` | In a team game: `"even"` puts the bots on both teams, evening them with the players; `"against"` puts them all on the team the players are not on. |
| `game.start_with_one_player` | `true` (`false` on the dedicated server) | `HALO_START_WITH_ONE_PLAYER` | A system link, internet or split screen game you host can start with you alone: press START GAME in the lobby. Others can join it in progress. `false` waits for a second machine (split screen: a second player), as on the Xbox. Network Setup's Start With One Player sets it. Players who had it off are asked once, after an update, whether to use the new default. First written by Mootjuh as `debug.solo_game`. |
| `game.weapon_tracking_fix` | `true` | `HALO_WEAPON_TRACKING_FIX` | `true`: a new weapon starts with no tracked object. `false`: it starts tied to whatever object is in the first object slot until a tracking trigger finishes, as on the Xbox. No stock weapon has a tracking trigger. (This fork: on by default, as OpenCE's games are.) |
| `lua.scripts` | `false` | `HALO_LUA_SCRIPTS` | Run mods' Lua scripts made for Chimera's Lua API, from the `lua` folder beside `assets_halo` in Chimera's layout (`lua/scripts/global`, `lua/scripts/map/<map>.lua`, `lua/modules`, `lua/data`), and a map pack's own from `lua/<pack>` while its menus are in use (`game.pack_menus`). A script reads and writes files in its own `data` folder only, and loads modules from its own `modules` folder only. What a script asks for that the game does not do yet is written to `debug.txt` once, as `lua: ...`. A pack mode chosen at the setup screen runs its own `lua/<pack>` scripts even with this off; your global and map scripts still need it. The desktop builds and the 64-bit Android build. |
| `lua.twiddlings` | `true` | `HALO_LUA_TWIDDLINGS` | With `lua.scripts`: let the scripts read and change the game's memory through Twiddlings, which turns the Halo PC addresses they use into this game's: a map's tags, and the Halo PC globals the game knows. Any other address reads 0 and a write to it is refused, each written to `debug.txt` once. `false`: every read is 0 and every write is refused. |
| `paths.data` | `""` | `HALO_DATA_ROOT` | The data root. Refer to "Start the game". |
| `paths.saves` | `""` | `HALO_SAVE_ROOT` | The save root. Refer to "Files and folders". |
| `paths.custom_edition` | `""` | `HALO_CUSTOM_EDITION_ROOT` | Desktop builds. A folder of Custom Edition maps, or a Halo Custom Edition install (then its `maps` folder), looked in last for Custom Edition maps and their `bitmaps.map`, `sounds.map` and `loc.map`: after `maps_ce`, `maps/ce` and `custom_maps`. The game names it the Xbox drive `h:\`. Empty: none. OpenCE's setting. |
| `game.custom_edition` | `true` | `HALO_CUSTOM_EDITION` | `true`: Halo PC maps are played (Custom Edition's, HaloMD's and Halo PC retail's). `false`: none of them is listed, played or downloaded, and a game on one says that they are turned off. OpenCE's setting. |
| `game.move_old_map_folders` | `"ask"` | `HALO_MOVE_OLD_MAP_FOLDERS` | The older folders of Halo PC maps (`maps/ce`, `md_maps`), which are still played from. `"ask"`: the game offers once to move them into `assets_halo/ce` and `assets_halo/md` (each folder moved whole, never copied; one that cannot be moved stays where it is). `"yes"`: moved without asking. `"no"`: left where they are. Android moves them unless this is `"no"`. |
| `data.download_url` | `"https://halo.fractumseraph.net/assets/maps/"` | `HALO_DATA_DOWNLOAD_URL` | Desktop builds. Where the first start offers to download the `maps` folder from, when there is none: an `https://` folder holding its files and `maps.txt` (the files' names and sizes, a line each; the `assets/maps/` of `services/selfhost`). Empty: the game offers only an Xbox disc image. The same list's `mcc_shared/<set>/<name>` lines (with each file's SHA-256) are Halo MCC's shared files, which the game offers to download into `maps_mcc/_shared` when an MCC map needs them. |
| `data.shared_files` | `true` | `HALO_DATA_SHARED_FILES` | Desktop builds. At each start, download in the background, without asking, the shared files maps need that aren't here yet, from the `data.download_url` site's list: Custom Edition's `bitmaps.map`, `sounds.map` and `loc.map` (`custom_maps/<name>`, into `maps_ce`), MCC's shared files (`mcc_shared/<set>/<name>`, into `maps_mcc/_shared/<set>`) and Halo PC's own `bitmaps.map` and `sounds.map` (`pc_shared/<name>`, into `maps_pc`, where Halo PC retail maps and HaloMD maps read their stock textures and sounds). Never maps, and never a file you have (another language's, say). The log says what came. `false`: these come only with the first start's download or when a map asks. |
| `paths.logs` | `""` | `HALO_LOG_ROOT` | The logs folder (`debug.txt`, `halo.log`, `crashes/`, and `bans.txt`, `cheaters.txt` and `ops.txt` beside them). Empty: `logs/` in the save root when `paths.saves` is set (not on Android, the browser or the dedicated server), else in the data root. With it, the data root can be read-only (a dedicated server's maps mounted so). Refer to "Files and folders". |
| `paths.custom_maps` | `""` | `HALO_CUSTOM_MAPS_ROOT` | The `custom_maps` folder (Custom Edition maps, with their `bitmaps.map`, `sounds.map` and `loc.map`). Empty: the one in the data root. OpenCE's setting. |
| `paths.cache` | `""` | `HALO_CACHE_ROOT` | The cache folder. Empty: `cache/` in the save root. |
| `game.mcc_campaigns` | `true` | `HALO_MCC_CAMPAIGNS` | Use explicit MCC campaign metadata for discovery, mission titles, authored ordering and progression. In co-op only the host chooses the next mission. Reopen the map list after changing this. |
| `game.mcc_collections` | `true` | `HALO_MCC_COLLECTIONS` | Group MCC packages by the bundled Workshop collection list, including imported packages identified by a sidecar. Reopen the map list after changing this. |
| `game.workshop_maps` | `true` | `HALO_WORKSHOP_MAPS` | Discover installed Halo CE Steam Workshop maps on desktop. Local MCC packages take precedence. Android and web use local packages. |
| `game.mcc_skulls` | `""` | `HALO_MCC_SKULLS` | The MCC skulls on when an MCC map starts, as MCC's skull menu would turn them on: their names split by commas (fog, black_eye, mythic, iron, famine, catch, anger, thunderstorm, thats_just_wrong, assassins, bandanna, boom, eye_patch, recession, blind, ghost, sputnik). A map's own scripts may turn skulls on and off after that. Xbox and Custom Edition maps are never affected (ChupathingyCE's; desktop). |
| `paths.steam` | `""` | `HALO_STEAM_ROOT` | A Steam folder or library to check first for subscribed Halo CE Workshop items. Automatic discovery also checks Windows registry installations; Linux's `STEAM_COMPAT_CLIENT_INSTALL_PATH`, `$XDG_DATA_HOME/Steam` and home-folder locations; and their library lists. Empty: automatic discovery only. |
| `network.address` | `""` | `HALO_NET_ADDRESS` | The IPv4 address of this machine for system link. Refer to "Play on one computer". |
| `network.broadcast` | `""` | `HALO_NET_BROADCAST` | IPv4 addresses, with commas between them, that get the broadcasts of the game. Empty: 255.255.255.255. |
| `network.online` | `true` | `HALO_NET_ONLINE` | `true`: internet play. `false`: system link on the local network only. The browser build plays online through its page (WebRTC and the native gateway) either way; internet play's own machinery (its UDP tunnel, the brokers, the pings) never runs there (`p2p_native_online`, `port/linux/src/p2p.c`). |
| `network.ipv6` | `true` | `HALO_NET_IPV6` | `true`: internet play also connects over IPv6 when the computer has a global IPv6 address. `false`: IPv4 only. Refer to "Internet play", "Connection". |
| `network.join_from_clipboard` | `"never"` | `HALO_NET_JOIN_FROM_CLIPBOARD` | An invite link on the clipboard when the game comes to the front: `"ask"` asks over the menus whether to join its game (with its name and map when the game list knows them; No is kept for that invite), `"always"` joins it, `"never"` leaves it. `true` and `false`, from older versions, mean `"always"` and `"never"`. Network Settings in the Chupathingy menus. |
| `network.copy_to_clipboard` | `false` | `HALO_NET_COPY_TO_CLIPBOARD` | `true`: when this copy starts to host a game, its invite link goes on the clipboard. `false`: the game leaves the clipboard alone; the link is in the log. Network Settings in the Chupathingy menus. |
| `network.map_downloads` | `"ask"` | `HALO_NET_MAP_DOWNLOADS` | A Custom Edition map a game you join needs and you don't have, from the community map repositories (maps.halonet.net and its mirrors, as Chimera downloads from them). `"ask"`: the Online Games screen offers to download it (Yes, No, Don't ask again, which writes `"always"` or `"never"` here). `"always"`: downloaded without asking. `"never"`: the game only says which map is missing. A playlist's missing maps follow it too (refer to [docs/playlist-maps.md](../../docs/playlist-maps.md)), and that offer's Don't ask again writes it here. MAP DOWNLOADS in Network Settings. The map is checked before it goes in `assets_halo/ce`: refer to "Halo PC maps" in [docs/maps.md](../../docs/maps.md#halo-pc-maps). Not on the dedicated server. |
| `network.maps_url` | `"https://maps.chupathingy.org"` | `HALO_NET_MAPS_URL` | Chupathingy maps, asked for a missing Custom Edition map when the community map repositories don't have it, and whose blacklist every map is held to. Its lists are signed, so a copy of them elsewhere works too. Empty: none. Refer to "Chupathingy maps" in [docs/maps.md](../../docs/maps.md#halo-pc-maps). Desktop and Android. |
| `network.spv3_news_url` | `"https://raw.githubusercontent.com/Masterz1337/SPV3.4/main/news.json"` | `HALO_NET_SPV3_NEWS_URL` | SPV3's news and file list (news.json from the SPV3 team's SPV3.4 repository). The setup screen shows the news and how many of your SPV3 files have updates, and opens SPV3's page to get them; nothing else is downloaded. Empty: none. Desktop. |
| `network.map_downloads_from_host` | `"ask"` | `HALO_NET_MAP_DOWNLOADS_FROM_HOST` | A missing Custom Edition map from the game's host, peer to peer, when neither the community repositories nor Chupathingy maps give it: `"off"`, `"ask"` or `"always"`. Left at the default, the first map from a host asks once (Allow or Don't allow, with a warning that maps come from other players and we don't check them) and writes `"always"` or `"off"`. `"ask"` written in the file asks each time, with the disclaimer (Don't ask again writes `"always"` or `"off"`). A file that names `"off"` keeps it. The file goes into `assets_halo/quarantine`, and into `assets_halo/ce` only after quick checks and the blacklist. MAPS FROM HOSTS in Network Settings and the setup screen. Refer to "From the host" in [docs/maps.md](../../docs/maps.md#halo-pc-maps). Desktop and Android. |
| `network.map_downloads_from_host_limit` | `512` | `HALO_NET_MAP_DOWNLOADS_FROM_HOST_LIMIT` | The largest map taken from a host, in MB (16 to 768). |
| `network.ce_servers` | `false` | `HALO_NET_CE_SERVERS` | Experimental: the console's `ce_connect <address>[:port]` joins a Halo Custom Edition 1.0.10 server and `ce_disconnect` leaves (port/linux/game/ce_session.c). Not finished: no menu, and only the map, chat and the message of the day so far. Off by default. |
| `network.map_share_upload` | `1024` | `HALO_NET_MAP_SHARE_UPLOAD` | The most map sharing sends, in KB a second, shared by everyone downloading at once (16 to 20480). A game you host from the menus sends 256 unless you set it. |
| `network.playlist_downloads` | `"ask"` | `HALO_NET_PLAYLIST_DOWNLOADS` | Retired (until v0.9.3): a playlist's missing maps follow `network.map_downloads` (MAP DOWNLOADS). Read for older files: alone while `network.map_downloads` isn't set, and with both set the stricter of the two (`"never"`, `"ask"`, `"always"`); MAP DOWNLOADS chosen anywhere (its rows, the setup screen's, either offer's Don't ask again) or reset comments its line out where it is (`config_map_downloads_choose`), so the choice decides for playlists from then on (refer to [docs/playlist-maps.md](../../docs/playlist-maps.md)). `HALO_NET_PLAYLIST_DOWNLOADS` still decides over both. Not in new files, never added to older ones (`config_playlist_downloads`). Desktop and Android. |
| `network.tunnel_port` | `2302` on the desktop and Android, `0` on the consoles and the server | `HALO_NET_TUNNEL_PORT` | The UDP port for internet play. At its default, every copy of the game starts on a port it selects, and moves to 2302 when it hosts an internet game (Server Setup, or the game's start); if another program has 2302, the next free port up to 2306; if all are taken, the selected port stays. The log names the port. A port that you set (in the file, Server Setup's PORT, or the environment variable) is used from the start, to join as well as to host, and no other is tried; one the system won't give (in use, or under 1024 on Linux, which keeps those for administrators) is named in the log with the reason, and the game selects a port for that run. Server Setup's PORT offers 0 or 1024 and up, and reads a port under 1024 as 0. `0`: the game selects a port each run, also to host. Refer to "Internet play". |
| `network.allow_upnp` | `true` | `HALO_NET_ALLOW_UPNP` | `true`: internet play can ask the router to forward its port (UPnP). `false`: the game does not ask. Refer to "Internet play". |
| `network.service` | `"delta"` | `HALO_NET_SERVICE` | Where the online services (sign-in, friends, the game list, matchmaking, stats, game files) come from. `"delta"`: ours. `"ogh_live"`: OGH.Live, for the games it covers (Halo 2 and later); not available yet. Halo always uses Delta (`docs/delta/services.md`). |
| `network.protocol` | `"auto"` | `HALO_NET_PROTOCOL` | Delta Peer, the messages between Chupathingy machines beside OpenCE's protocol (UDP port 5160; `docs/delta/peer.md`). `"auto"`: Delta with the machines that speak it, plain OpenCE with the others. `"opence"`: Delta off. `"delta"`: as `"auto"` for now. |
| `network.chat` | `"on"` | `HALO_NET_CHAT` | Text chat in the games this copy hosts: `"on"`, `"team"` (team lines alone) or `"off"`. |
| `network.team_change` | `"off"` | `HALO_NET_TEAM_CHANGE` | In the team games this copy hosts, whether players may change teams during the game: `"off"` (players keep their team, as on the Xbox), `"balanced"` (only while neither team ends up more than `network.team_change_margin` players bigger) or `"allow"`. Chupathingy players see CHANGE TEAMS in the pause menu only when it is on. A player changes at most every 10 seconds and never leaves a team empty; they respawn on the new team with no death or penalty counted. |
| `network.team_change_margin` | `1` | `HALO_NET_TEAM_CHANGE_MARGIN` | With `"balanced"`, the most players one team may have over the other after a change (0 to 16). |
| `network.keep_parties_together` | `true` | `HALO_NET_KEEP_PARTIES_TOGETHER` | In team games this copy hosts, a party's players go to one team where the teams stay within one player of each other (Delta Peer's party teams; docs/delta/peer.md). Late joiners move only before they spawn. |
| `network.allow_follow_camera` | `false` | `HALO_NET_ALLOW_FOLLOW_CAMERA` | In the games this copy hosts, whether players may watch a living player's view while they wait to respawn (`display.follow_camera`). `false` plays as the Xbox did: the death camera alone. Chupathingy clients are told over Delta Peer (the host's rules). |
| `network.item_respawn` | `0` | `HALO_NET_ITEM_RESPAWN` | In the games this copy places the items of (games it hosts, games played alone), the seconds between respawns of every weapon and powerup spawn of the map, 1 to 600, in place of each spawn's own time. `0`: the map's own times. The host's alone: nothing is sent, and every client, an OpenCE player's too, gets the host's items as it always does. |
| `network.host_spectates` | `false` | `HALO_NET_HOST_SPECTATES` | In a network game this copy hosts (not split screen), its own players never spawn and watch a living player through the follow camera (any team's), with a SPECTATING line: a neutral host on a LAN without a dedicated server. The host's alone: nothing is sent. |
| `network.allow_player_names` | `false` | `HALO_NET_ALLOW_PLAYER_NAMES` | In the games this copy hosts, whether players may show names above heads (`display.player_names`). `false` plays as the Xbox did: a name shows only on the player aimed at. Chupathingy clients are told over Delta Peer (the host's rules). |
| `network.late_join_hold` | `false` | `HALO_NET_LATE_JOIN_HOLD` | In the games this copy hosts, whether a player who joins a game in progress waits for the next game, watching through the follow camera (at most 5 minutes). `false` spawns them at once, as Halo does. Not the split-screen wait (`network.late_join_wait`). Chupathingy clients are told over Delta Peer (the host's rules). |
| `network.host_migration` | `true` | `HALO_NET_HOST_MIGRATION` | Halo 3 mode: in a game a player hosts, whether another machine takes the game over when the host leaves or is lost (`port/linux/game/halo3/h3_host_migration.c`). A host with it on sends its clients a roster (each machine's index, address and place in the takeover order); a client with it on offers itself for that order. The first machine in the order becomes the host in place and the others move their connections to it; the new host then sends each of them the whole game again, as a machine joining in progress gets it. The old host's bots are run on by the new host (the roster names their machines), and a lobby or a scores screen is taken over the same way (the roster rides the connection streams in the lobby). LAN and loopback addresses only; not a dedicated server's game; not while a level loads. `HALO_H3_HOST_MIGRATION_LOG=1` logs every roster. |
| `network.air_turn_aim` | `false` | `HALO_NET_AIR_TURN_AIM` | In the games this copy hosts or plays alone, whether a shot fired while turned around in mid-air goes where the player aims (the "180 glitch" fixed). A player's aim is held within its body's aiming bounds, and a body turned away in mid-air doesn't turn back until it lands, so the shot leaves at that bound's angle. `true` shoots along the view's aim, from no further back than the eye. `false` plays as the Xbox did. Chupathingy clients are told over Delta Peer (the host's rules) and fire their own shots by it; a host that says nothing gets the Xbox's shot. It lifts aim holding wherever it happens, on the ground too (during some animations), not only in mid-air. In a mixed game only players on a build that knows the rule (HOST_RULES 0x10) get the fix: OpenCE, Custom Edition, console and older Chupathingy players fire as on the Xbox, but a machine with the rule on draws every player's shots by it, so their turned shots are drawn going where they look. That's only what is drawn; hits follow each shooter's own machine. |
| `mpbots.count` | `0` | `HALO_MPBOTS_COUNT` | The multiplayer bots (`../common/modes/mpbots/game/mpbots.c`, `mpbots_lobby.c`) in a split screen game, or a game this copy hosts for others (system link; never a dedicated server's, nor a game it joined): 0 to 15 join its lobby, as far as the game has room. In a hosted game the bots fill the slots that are left, inside its player limit (the game's, and the most its machines take, an Xbox's 16), so 15 fills a 16 player game and a full game takes no one else; as people leave, bots come back (in a game under way, one at a time, 3 seconds apart). Each bot is the one player of a virtual machine of the game's server, with no connection; its controls come from `mpbots_update_actions` each tick, and in a hosted game that action goes into the tick's update in place of its queue's idle one (`update_server_set_ticked_action`), so clients drive their copy of the bot by the host's relayed input, as they drive any player's. Older builds, OpenCE and consoles see each bot as an ordinary machine with one player (nothing new on the wire); a Delta client that agreed to `platform` is told which machines are bots in the roster (flag 0x08, sent only under `platform`; no capability of its own) and marks them BOT. The bots go for the game's objectives (the flag, the hill, the ball, the race's next point) and roam the map in Slayer, on the paths the campaign's AI finds over the map's navigation (`game/ai_nav.c`), with their path searches on a helper thread; they see, aim, fire, throw grenades and strike as the skill says (`mpbots.skill`); they go for weapons, powerups and health packs, timed to the map's item spawns; they drive and ride the map's vehicles and man its turrets (`mpbots.vehicles`); each team's bots take roles (attackers, defenders, snipers), hold vantage points and go in squads of two. Bots are never players of the statistics: a game with bots in it (or one they were in since its map loaded) isn't recorded for Delta Stats nor reported to the game list. Desktop builds and Android (`HALO_MPBOTS`, `include/halo_port_features.h`), and the original Xbox in a build with them (Warthog's `--xbox-bots`, off by default): a host's bots only, on a console of 128 MB or more (a 64 MB console's lobby says "Bots need a 128 MB console" and the game goes on without them), their searches in the tick (no helper thread), their code and tables in XBE sections the console loads while it hosts a game with them and lets go when it ends. |
| `mpbots.public` | `false` | `HALO_MPBOTS_PUBLIC` | Bots in a public internet game this copy hosts too (public, without a password: one the game list may list, `p2p_hosting_public_game`). `false` keeps them out of those. |
| `mpbots.dedicated` | `false` | `HALO_MPBOTS_DEDICATED` | Bots on a dedicated server (the server program, or `HALO_DEDICATED`'s director) too, `mpbots.count` of them, in its lobby before anyone is in, with a slot kept free for the next person. People alone count on the game list (`players`, the bots as `bots`), in `sv_status`, and for the director's countdown and empty game. `false` keeps them off every dedicated server, as before; a matchmaking server never takes them. |
| `mpbots.skill` | `"normal"` | `HALO_MPBOTS_SKILL` | `"easy"`, `"normal"`, `"heroic"`, `"legendary"` or `"mixed"` (each bot its own of the four, drawn afresh for each game, and logged): the bots' reaction time, aim, fire, grenades and blows, their damage to players and how much players' damage hurts them, Normal's numbers scaled by the level's difficulty table as Halo CE scales its AI. On a Halo 2 level reaction, aim and how long a target stays in mind are that mode's own (`game/halo2/h2_bots.c`), and no skill deals more than the game's damage or takes less. |
| `mpbots.teams` | `"even"` | `HALO_MPBOTS_TEAMS` | In a split screen team game: `"even"` evens the teams with the players, `"against"` puts every bot on the team the players are not on. The players may change teams in the lobby, and the bots follow. |
| `mpbots.vehicles` | `true` | `HALO_MPBOTS_VEHICLES` | The bots drive and ride the map's vehicles (Warthogs, Ghosts and Scorpions) to goals a long way off, and man its turrets; `false` keeps them on foot. |
| `mpbots.routes` | `"direct"` | `HALO_MPBOTS_ROUTES` | `"direct"` (the shortest way), `"lanes"` (each team's attackers spread over the map's side lanes) or `"mixed"` (every third attacker on a side lane). |
| `network.hit_line_of_sight_halo2` | `true` | `HALO_NET_HIT_LINE_OF_SIGHT_HALO2` | Builds with Halo 2 mode. `true` (the default): in a Halo 2 game this machine hosts, a client's hit with no line of sight is refused, as `network.hit_line_of_sight` refuses it, whatever that one says. `false`: Halo 2 games follow `network.hit_line_of_sight`. Halo 1 and Halo 3 games never read it, so Halo 1 and Legacy hosts are unchanged. Halo 2 on the Xbox had no such check because its clients reported no hits: the host played every shot itself. Only the host checks; nothing changes for the players who join. |
| `network.max_machines_per_address` | `0` | `HALO_NET_MAX_MACHINES_PER_ADDRESS` | In the games this copy hosts, the most machines that may join from one internet address (1 to 16); a machine past it is refused with OpenCE's "too many players from your address" code (13). `0`: no limit. Local network addresses (10/8, 172.16/12, 192.168/16, 127/8, 169.254/16) are never limited; carrier-grade NAT (100.64/10) is counted. Internet play's peers are counted by the address their tunnel comes from, not their stand-in address. A dedicated server uses its own `max_machines_per_address` (8 by default). |
| `network.chat_legacy` | `true` | `HALO_NET_CHAT_LEGACY` | In the games this copy hosts, OpenCE players chat too, over their own text chat, which the host bridges to Delta chat (`docs/delta/peer.md`, Chat): they see every line and theirs reach everyone, under the same rules. Follows `network.chat` (off there is off for them too). `false`: OpenCE players get no chat here. |
| `network.chat_announcer` | `true` | `HALO_NET_CHAT_ANNOUNCER` | In the games this copy hosts, the chat repeats what the announcer calls: "Player1 got a Double Kill!", "a Triple Kill!", "a Killtacular!", "Player1 is on a Killing Spree!" at five kills in a row and "Player1 is Running Riot!" at each five more. Every player sees them, OpenCE players as the host's notice. On by default in this fork, as OpenCE's hosts have it (ChupathingyCE: off). A dedicated server's is `chat_announcer`. Based on work by Guven (OpenCE). |
| `network.opence_welcome` | `false` | `HALO_NET_OPENCE_WELCOME` | In the games this copy hosts, each OpenCE player gets one line in their chat a few seconds after they first spawn, once each time they join: that this is a Chupathingy game ("A Chupathingy server. It plays better on Delta: chupathingy.org"). Chupathingy players never see it. GAME SETUP's HOST RULES has it as LEGACY WELCOME. |
| `network.opensauce_coop` | `false` | `HALO_NET_OPENSAUCE_COOP` | `true`: an OpenSauce campaign map (one with OpenSauce's header and a campaign scenario, such as an SPV3 mission) may be hosted for co-op, as the campaign's own levels are. `false`: co-op takes the campaign's own levels only, as before. Not everything such a map needs is kept in step between the players yet (its scripts' own state, actor transforms, the third and fourth grenade counts), so it is off and not in the menus. Online, OpenSauce's rules still keep campaigns to offline play and system link. |
| `network.chat_filter` | `true` | `HALO_NET_CHAT_FILTER` | In the games this copy hosts, a line with a blocked word (the blocked names list's) is not passed on, and its sender is told. Nobody is kicked. |
| `network.share_presence` | `true` | `HALO_NET_SHARE_PRESENCE` | While you play a Delta game that has an invite, tell the game list which game about once a minute (`POST /v1/presence` with this copy's player key and the game's invite), so your Delta profile shows it. The site shows the game only to people the player allows and the invite only to those allowed to join. Nothing from the menus, never another player's key, never for a game whose host doesn't speak Delta. The profile's "Show when I'm playing" hides it too. Not on the consoles yet. |
| `network.platform_limits` | `"on"` | `HALO_NET_PLATFORM_LIMITS` | `"on"`: Delta hosts keep a game to the players this platform takes (an original Xbox joins up to 32). `"off"`: this machine joins games of any size. |
| `network.host_platform_limits` | `true` | `HALO_NET_HOST_PLATFORM_LIMITS` | `true`: a game this machine hosts keeps to the players its Delta machines' platforms take. `false`: their limits are ignored, for testing. |
| `network.advertise_version` | `0` | `HALO_NET_ADVERTISE_VERSION` | When you host: the network version your game says it is of. `0`: the one this build announces (Delta's, 45, OpenCE 1.0.9's). Builds from before OpenCE's version range join only a host of their own version: `43` lets OpenCE's Build 344 players join and turns away those of 44's builds from before the range; `44` lets 44's builds join; this build and later ones join either. An MCC map's game says 44 at least. |
| `network.public_lobby` | `true` | `HALO_NET_PUBLIC_LOBBY` | `true`: the server browser. Public games are listed, and Join Game > Server Browser shows them. `false`: no games are listed or shown. Refer to "Server browser". |
| `network.doorbell` | `true` | `HALO_NET_DOORBELL` | `true`: with this copy linked to Delta, invites, friend requests and friends coming online show up right away. Internet play's connections to our own brokers (mqtt.chupathingy.org, doorbell.chupathingy.org in `brokers.txt`) also listen for a ring from the site; the ring carries nothing personal and only makes the copy ask the site sooner. `false`: friends are checked on the usual schedule only. Refer to docs/delta/link.md, "The doorbell". |
| `network.ping_games` | `true` | `HALO_NET_PING_GAMES` | `true`: Online Games pings the listed games whose hosts answer pings, before joining (the host sees your public address, as when you join). `false`: no pings; only the estimated ones (`~85`). Refer to docs/delta/list.md, "Pings before joining". |
| `network.host_public` | `true` | `HALO_NET_HOST_PUBLIC` | `true`: a new game of Create Game > Internet starts as PUBLIC. `false`: it starts as PRIVATE. LISTING in Server Setup changes it for each game. Refer to "Server browser". |
| `network.coop_friendly_fire` | `"on"` | `HALO_NET_COOP_FRIENDLY_FIRE` | Whether the players of an online co-op game hurt each other: `"off"`, `"on"`, `"shields_only"` or `"explosives_only"`. FRIENDLY FIRE in co-op's Server Setup > Co-op Options writes its choice here. Their AI allies they always can, as in the campaign. |
| `network.coop_ally_friendly_fire` | `true` | `HALO_NET_COOP_ALLY_FRIENDLY_FIRE` | Whether the players of an online co-op game hurt their AI allies (the Marines, Captain Keyes, the Sentinels while they are allies), as in the campaign. `false`: the players' weapons, grenades, melee and vehicles do them no harm, so that no player can kill the allies a level needs. The allies' and enemies' own damage is unchanged. ALLY FRIENDLY FIRE in co-op's Server Setup > Co-op Options writes its choice here; the host sends it with the game's settings. |
| `network.block_mouse_aim_assist` | `false` | `HALO_NET_BLOCK_MOUSE_AIM_ASSIST` | The host's policy on aiming assist for the mouse and keyboard in a game this machine hosts. `false`: each player's own `input.mouse_aim_assist` decides. `true`: the view's magnetism is off for a player aiming with the mouse, whatever their setting, in the game; the players' own settings are never changed. Clients are told when they join and when it changes (network version 32); a client honors the policy of any host that sends one, and, until a host of version 32 or later speaks, treats the mouse's magnetism as blocked. The bullets' autoaim is unaffected. |
| `network.hit_line_of_sight` | `false` | `HALO_NET_HIT_LINE_OF_SIGHT` | Hits through walls are checked and logged; refused only when this is `true`. `true`: in a game this machine hosts, a client's hit on a target with a wall between them is refused, as a hit the shooter could not have made. A shot needs a clear line from where the host had the shooter (their view, their head, or the gun of the vehicle seat they drive or gun) to the target where the shooter saw it, its edges included; an explosion needs one from where it went off, so a grenade thrown around a corner still hits. Glass and what the projectile goes through don't block it, and a projectile that homes in or falls in an arc may go around or over. Melee and vehicle hits are not checked. The host's log counts these refusals with the others. `false` (the default since 0.9.3, while the check is reworked: it refused some clear shots): the host still looks for the line, deals the hit anyway, and logs one line for each hit it would have refused (`damage: no line of sight: shooter <slot> target <slot or -1> shot|explosion <distance> logged`; slots and the distance only), at most 5 such lines each 30 seconds, refused or logged; the 30-second summary counts the logged-only hits and the lines held back. Only the host checks; nothing changes for the players who join. Refer to `NETCODE.md`. |
| `network.late_join_wait` | `5` | `HALO_NET_LATE_JOIN_WAIT` | In the games this copy hosts, how many seconds a machine that joins a game in progress waits after its first player is in, so the players on its other controllers can join too (split screen), 0 to 30. It starts sooner when the machine has four players, or as many as its Delta HELLO says it may play with (one controller: at once), and at once for a machine without Delta (OpenCE's) or a Custom Edition player's; 0 starts it at once. Only the host reads it. |
| `network.lobby_timeout` | `30` | `HALO_NET_LOBBY_TIMEOUT` | In the games this copy hosts, how many seconds a machine in the lobby that has said it has the map may go silent before it is dropped (as a machine that times out is), so a frozen machine, or one whose network went, doesn't hold its slot or a countdown that waits for players. Such a machine sends its precache report every second, as the original game's client does. Not one still getting the map ready (it sends nothing until it has it), nor any once the countdown is over (the level loads then; `network.pregame_load_timeout` holds there), nor the host's own. The log says `client machine <n> timed out: nothing heard for <ms> ms (in the lobby, network.lobby_timeout)`. 0 to 3600; `0` never drops one, as before. Only the host reads it; nothing new is sent. |
| `network.pregame_load_timeout` | `90` | `HALO_NET_PREGAME_LOAD_TIMEOUT` | In the games this copy hosts, how many seconds past the end of the lobby's countdown the game waits for a machine that hasn't said it has the map loaded. Then that machine is dropped (as a machine that times out is) and the game starts without it, so one machine can't hold the lobby. The log names it by its machine number. 0 to 3600; `0` waits for ever, as before. Only the host reads it. |
| `network.host_cheats` | `false` | `HALO_NET_HOST_CHEATS` | `false`: in a public internet game you host, once another machine is in it, your developer console and cheats cannot change the game. `true`: they can, and Online Games shows "Host cheats on" for the game. LAN and private games always allow them. |
| `network.host_console_objects` | `32` | `HALO_NET_HOST_CONSOLE_OBJECTS` | How many objects your console and cheats may make in each network game you host (`cheat_all_vehicles`, `object_create` and the like). Past it they are refused. At most 8 while an original Xbox plays. `0`: no limit. |
| `network.coop_own_friendly_fire` | `true` | `HALO_NET_COOP_OWN_FRIENDLY_FIRE` | Whether this machine's players hurt, and are hurt by, the other players of an online co-op game. Two players hurt each other only if both have it `true`, and then as the host's `network.coop_friendly_fire` says. FRIENDLY FIRE in that game's pause menu writes its choice here. A player away from the controls for over 70 seconds is hurt by every player, whatever either chose. |
| `network.coop_player_collisions` | `true` | `HALO_NET_COOP_PLAYER_COLLISIONS` | Whether the players of an online co-op game bump into each other. `false`: they walk through each other, so that one cannot block a doorway or stand on another; they still bump into the AI's characters. PLAYER COLLISIONS in co-op's Server Setup > Co-op Options writes its choice here. |
| `network.coop_enemies_mode` | `"none"` | `HALO_NET_COOP_ENEMIES_MODE` | Online co-op's extra enemies: `"none"`, as many as alone, as on the Xbox (an older file that followed the earlier default, `"per_player"`, gets it written as a value at its first start); `"per_player"`, each squad of enemies that a level places grows by `network.coop_enemies` for each player past the first; or `"multiplier"`, each squad is `network.coop_enemies_multiplier` times as large, for any number of players. The extra enemies stand around the squad's places, and those that a dropship has no seats for drop out of it after its passengers. EXTRA ENEMIES in co-op's Server Setup > Co-op Options writes its choice here. |
| `network.coop_enemies` | `50` | `HALO_NET_COOP_ENEMIES` | The extra enemies per player, a percentage from `25` to `200`: for each player past the first, each squad of enemies gets this much of itself more (`100`: as many again, so four players meet four times the squad), up to 8 times the squad however many players there are. PER PLAYER in co-op's Server Setup > Co-op Options writes its choice here. |
| `network.coop_pickups` | `"none"` | `HALO_NET_COOP_PICKUPS` | EXTRA PICKUPS in co-op Server Setup > Co-op Options. Modes: `"per_player"`, `"multiplier"`, `"none"`. Static mode uses the shared MULTIPLIER, capped at 8x. In per-player mode, the host scales scenario-placed campaign weapons, grenades, health kits, overshields and active camouflage by the shared PER PLAYER percentage, capped at 8 times their original count. Fractions are distributed over placements of the same item. Copies retain weapon ammunition and use clear nearby floor in the active BSP. No safe space or capacity means no extra pickup. Enemy drops, inventory and vehicles are excluded. Script-created supplies count surviving copies against their placement budget. Checkpoints retain pending counts and copies together, without multiplying again on restore. |
| `network.coop_vehicles` | `"none"` | `HALO_NET_COOP_VEHICLES` | EXTRA VEHICLES after EXTRA PICKUPS in Co-op Options. Modes: `"per_player"`, `"multiplier"`, `"none"`. Each authored driveable vehicle supplies floor((players - 1) * Per Player * 2 / 300) extra copies in per-player mode, or floor((Multiplier - 1) * 2 / 3) extras in static mode, one at a time after a player drives the previous one clear of the home by the sum of both bounding-sphere radii plus 15%. Vehicle growth has an exact 2/3 modifier before rounding down; the default 50% requires four players for the first copy. Pelican cargo uses its unloaded resting position. Only the host spawns; obstructed pads and exhausted object capacity wait. Copies have no script name or AI passengers. In-memory checkpoint reverts restore the home table and budgets together; loading a disk/core checkpoint without that table forgets its old homes. None by default. |
| `network.coop_enemies_multiplier` | `2` | `HALO_NET_COOP_ENEMIES_MULTIPLIER` | The shared static multiplier, `2` to `32`, for options set to STATIC MULTIPLIER. Enemy squads are this many times as large; pickups are capped at 8x; vehicles supply floor((Multiplier - 1) * 2 / 3) extra copies. MULTIPLIER in co-op's Server Setup > Co-op Options writes its choice here. |
| `network.voice_lobby` | `true` | `HALO_NET_VOICE_LOBBY` | When you host: `true`, all players hear all players in the lobby, before and after a game. |
| `network.voice_mode` | `"team_global_enemy_proximity"` | `HALO_NET_VOICE_MODE` | **Browser build only** (and the Android app's 32-bit build: OpenCE's voice chat, `network_voice.c`; the desktop and the other Android builds have ChupathingyCE's, rows below). When you host: who hears whom during a game. `"off"`; `"team_proximity"` (teammates who are near); `"team_enemy_proximity"` (all players who are near); `"team_global"` (all teammates); `"team_global_enemy_proximity"` (all teammates, and enemies who are near). Refer to "Voice chat". |
| `network.voice_kbps` | `24` | `HALO_NET_VOICE_KBPS` | When you host: the voice quality in the lobby and in a game, in kilobits per second, `8` to `64`. |
| `network.voice_proximity` | `15.0` | `HALO_NET_VOICE_PROXIMITY` | **Browser build only** (and the Android app's 32-bit build: OpenCE's voice chat, `network_voice.c`; the desktop and the other Android builds have ChupathingyCE's, rows below). When you host: the distance in world units (1 unit is approximately 3 metres) at which players are near, for voice chat. `5` to `100`. |
| `network.voice` | `true` | `HALO_NET_VOICE` | Desktop and Android, when you host: relay ChupathingyCE's voice chat (only players who turned voice on talk or hear it). Server Setup's VOICE CHAT sets it. |
| `network.voice_team`, `network.voice_proximity` (desktop, Android), `network.voice_everyone`, `network.voice_party` | `true`, `true`, `false`, `true` | `HALO_NET_VOICE_TEAM` and so on | When you host: whether players may talk to their team, to anyone near them, to everyone in the game, or to their party. |
| `network.voice_range` | `15` | `HALO_NET_VOICE_RANGE` | When you host: how near is near for proximity voice, in world units, `5` to `100`. Server Setup's VOICE NEAR DISTANCE sets it. |
| `network.text_chat` | `"on"` | `HALO_NET_TEXT_CHAT` | When you host: the text chat. `"on"`, lines with links refused; `"links"`, links allowed; `"off"`, no chat (in either case). Always off in a game a player hosts that is listed in the server browser; a dedicated server's follows it, listed or not. TEXT CHAT in Server Setup > Teamplay Options (in co-op, Voice and Voting) writes its choice here. Refer to "Text chat". |
| `network.votekick` | `true` | `HALO_NET_VOTEKICK` | When you host: `true`, the players can vote to kick a player. Refer to "Security". `false`: no votes. VOTE KICK in Server Setup > Teamplay Options (in co-op, Voice and Voting) writes its choice here. |
| `network.votekick_threshold` | `"dynamic"` | `HALO_NET_VOTEKICK_THRESHOLD` | When you host: the yes votes that a vote (to kick, to end the game) needs, of the players who can vote. `"dynamic"`: scaled with the players, more than half up to 8 players, 40% (at least 5) up to 32, 30% (at least 13) above. `"static"`: `network.votekick_percent` of them, rounded up. At least 2 in both cases, and more yes than no. Only in config.toml (and a dedicated server's `sv_set`), not in the menus. |
| `network.votekick_percent` | `50` | `HALO_NET_VOTEKICK_PERCENT` | When you host, with `network.votekick_threshold = "static"`: the percentage of the players who can vote that must vote yes (`1` to `100`). For a vote to kick, never more than the players who can vote yes (the player of the vote cannot). |
| `network.vote_end_game` | `true` | `HALO_NET_VOTE_END_GAME` | When you host: `true`, the players can vote to end the game (`!endgame` in the chat; F1 votes yes, F2 no), counted as a vote to kick. The game ends with its scores, as `sv_end_game` ends it. `false`: no such votes. |
| `network.one_team_ends_game` | `true` | `HALO_NET_ONE_TEAM_ENDS_GAME` | When you host: `true`, a team game ends as soon as only one team's players are in it, as the Xbox game's does: a game that starts before the other team's players have loaded (they are downloading the map, say), or that the other team's players leave. `false`: it goes on to its score or time limit. A team whose players are all out of lives still ends it. Only in config.toml, not in the menus. A dedicated server goes by `server.one_team_ends_game` instead. |
| `network.votekick_minutes` | `5` | `HALO_NET_VOTEKICK_MINUTES` | When you host: the minutes that a player must play on the server before the player can start a vote to kick (`0` to `60`). To vote, a player must play for 2 minutes, or for this time if it is less. |
| `network.votekick_ban_minutes` | `30` | `HALO_NET_VOTEKICK_BAN_MINUTES` | When you host: the minutes that a player who is kicked by a vote cannot join again (`1` to `1440`). |
| `network.shield_effects` | `stock` | `HALO_NET_SHIELD_EFFECTS` | Host: the shield effects every player of a network game sees, whatever their own settings, so that none sees what another does not: `stock`, `glow` (`display.shield_glow`), `light_show` (its Light Show intensity), `overshield` (`display.overshield_effect`), `glow_overshield` or `light_show_overshield`. Sent to each client when it is ready and when it changes (`network_shield_effects.c`); a client draws stock until it has it. SHIELD EFFECTS in Server Setup > Player Options writes its choice here. |
| `network.allow_shield_look` | `false` | `HALO_NET_ALLOW_SHIELD_LOOK` | Host: `true` lets each player use their own `display.shield_look`; `false`, everyone sees the classic shields. Host Rules' Shield Look sets it. Apart from `network.shield_effects`. Co-op always allows it. A client draws the classic shields until its host has said it allows more (message 113, OpenCE's and our own clients'). |
| `network.kill_feed` | `true` | `HALO_NET_KILL_FEED` | Host: whether each player may have the kill feed (`display.kill_feed`); `false` turns it off for everyone (ALLOW KILL FEED in Settings; `_distributed_message_kill_feed`, 114). |
| `network.fire_origins` | `true` | `HALO_NET_FIRE_ORIGINS` | Host: whether a client's reported hit that the shooter's camera had no line of sight to may still count from where the client says its player's shots leave, when that is not the camera (distributed message 93: a VR build's weapon hand, which may be past a corner the camera is behind). The hand must be within 0.4 world units of the camera, no more than 0.05 behind the eye along the line to the target, 0.2 to its side and 0.1 above it, with the line from the eye to it clear; the host logs how many hits counted only that way. `false`: from the camera and vehicles' guns only (`network_damage.c`). |
| `network.vehicle_riding` | `false` | `HALO_NET_VEHICLE_RIDING` | Host: with `true`, a player standing on a moving vehicle is carried by it, turns with it, lands back on it after a jump and keeps its motion when stepping or jumping off; the vehicle it stands on does not hurt it. The base setting (co-op's options in Server Setup write it). In multiplayer (online, system link, split screen) the gametype's VEHICLE RIDING rule under Vehicle Options, saved with the gametype, overrides it; a gametype without the rule is off, whatever this setting says (stock gametypes and older saved ones have none). A co-op rotation entry's `riding` rule overrides it for that entry. Changes count from the next map; clients use the host's decision, including when joining mid-map, and its `debug.riding_` values. Film playback and the editor never ride. Saved games of builds before this setting are not offered or loaded. No row in the Settings menu. A map can choose for itself, winning over the base setting, the gametype and the dedicated override until the next map: with `(global boolean vehicle_riding true)` (or `false`; its value at the map's start counts, a later `set` does not), or with `(vehicle_riding true)` or `(vehicle_riding false)` in a startup script, which counts only on the map's first tick and wins over the global. The old `game.vehicle_riding` name is not read. |
| `network.map_share` | `true` | `HALO_NET_MAP_SHARE` | When you host: automatically offer CE maps and MCC packages. MCC base resources stay local to each machine; players consent before an MCC download. SHARE MAPS in Server Setup > Map Sharing writes its choice here. Refer to "Map sharing". |
| `network.map_share_upload` | `1024` | `HALO_NET_MAP_SHARE_UPLOAD` | When you host: the most kilobytes per second that the game sends of maps (`16` to `256000`, 250 MB/s). UPLOAD LIMIT in Server Setup > Map Sharing writes its choice here. |
| `network.map_seed` | `true` | `HALO_NET_MAP_SEED` | When you play in the game of another machine: help send its map to players who join without it. HELP SEND MAPS in Settings > Network Setup > Map Sharing. |
| `network.map_seed_upload` | `256` | `HALO_NET_MAP_SEED_UPLOAD` | When you play in the game of another machine: the most kilobytes per second that the game sends of maps to other players (`16` to `10240`, 10 MB/s). UPLOAD LIMIT in Settings > Network Setup > Map Sharing. |
| `network.map_download` | `true` | `HALO_NET_MAP_DOWNLOAD` | DOWNLOAD MAPS in Settings > Network Setup > Map Sharing. CE downloads from players as before; MCC permits a host offer and asks before transferring files. Off: CE leaves a missing-map game; MCC offers manual/Workshop installation and cancellation. |
| `network.map_share_compress` | `true` | `HALO_NET_MAP_SHARE_COMPRESS` | COMPRESS TRANSFERS in Settings > Network Setup > Map Sharing. Compress shared map transfers with zlib when both peers support it; falls back automatically to uncompressed transfers for older builds or incompressible blocks. Files on disk stay unchanged. Changing this setting takes effect on the next CE connection or MCC package transfer. |
| `network.coop_public` | `false` | `HALO_NET_COOP_PUBLIC` | `true`: an online co-op game (ONLINE CO-OP, or a campaign level picked in Create Game) starts as PUBLIC. `false`: it starts as PRIVATE. PUBLIC in a co-op game's GAME SETUP writes its choice here. Refer to "Server browser". |
| `network.coop_team_wipe` | `"auto"` | `HALO_NET_COOP_TEAM_WIPE` | TEAM WIPE in Server Setup > Co-op Options: `"auto"` reverts the checkpoint in a PRIVATE game and only respawns the team in a PUBLIC game (a dedicated server's: `server.public` with internet play). `"revert"` or `"respawn"` overrides visibility; a password does not make a PUBLIC game private. Changed players/machine assignments fall back to position-only respawn with a host diagnostic. A missing checkpoint also uses position-only respawn. Scripted mission failures keep their existing revert behavior. |
| `network.brokers_file` | `"brokers.txt"` | `HALO_NET_BROKERS_FILE` | The file of the public MQTT brokers that let the machines of an invite find each other, and that carry the listings of the server browser: next to `config.toml`, unless a full path. One `host:port` on each line, up to 5; `#` starts a comment. |
| `network.stun_servers` | Google and Cloudflare | `HALO_NET_STUN` | The public STUN servers (`host:port`, with commas between them) that give the internet address of a machine. |
| `network.public_address` | (empty) | `HALO_NET_PUBLIC_ADDRESS` | A host setting: the address players reach this machine's games at (`host` or `host:port`; the port defaults to `network.tunnel_port`), for a host behind a relay or tunnel. While hosting, it is advertised to the game list, invites and Online Games pings in place of the STUN address, UPnP is not asked, and the host sends nothing to joining players' addresses first: it answers them where they are heard from. Joining someone else's game is unchanged (STUN, UPnP and hole punching as usual). |
| `network.announce` | `"latest"` | `HALO_NET_ANNOUNCE` | The OpenCE network version that the games you host announce. `"latest"` follows the newest one the signed legacy table proves for hosting, between games and with no restart. A number pins it, such as `32`. Refer to `docs/delta.md`, "Auto-announce". |
| `network.legacy_table` | `""` | `HALO_LEGACY_TABLE` | For testing, and for admins: a legacy table file, not signed, next to `config.toml` unless a full path. Its row for the wire of the build sets the OpenCE network versions that the game announces and joins, in place of the signed tables. The log shows a warning at start. Refer to `docs/delta.md`. Empty: none. |
| `network.browser_url` | `"https://stats.chupathingy.org"` | `HALO_NET_BROWSER` | The game list server: hosted games are listed there, System Link shows its games, and the reports below go there. Empty: none. |
| `network.list_hosted_games` | `true` | `HALO_NET_LIST_GAMES` | `true`: the system link games this machine hosts are listed on `network.browser_url` (stats.chupathingy.org), where anyone can find and join them. Only public games without a password are listed. `false`: they are kept to invites and the local network, and no carnage report of them is sent. |
| `network.direct_ip_host` | `false` | `HALO_NET_DIRECT_IP_HOST` | `true`: the games this machine hosts answer a game search from an internet address too (no more than four answers a second), so a player joining by the address (DIRECT IP, `connect`) finds the game at once. `false`: only the local network's and internet play's searches are answered; a Direct IP player still joins, after about 5 seconds. |
| `network.report_hosted_games` | `true` | `HALO_NET_REPORT_HOSTED` | The stats of the games this machine hosts: a listed game's carnage report, its Delta Stats (`network.report_events`) and the host's own players' claims of their lines. `false`: none of them are sent, and the game stays listed (`network.list_hosted_games`). On the PRIVACY page of Network Settings (Chupathingy menus) and the setup screen's Network tab. |
| `network.report_joined_games` | `true` | `HALO_NET_REPORT_GAMES` | When an internet game this machine joined ends, the game sends `network.browser_url` its scores as this machine saw them, with this copy's player ID (a Legacy host's game joined by its address named by a hash of that address, never the address: `docs/delta/stats.md`), and confirms this machine's players' lines in the host's report of the game (`POST /v1/claim`), which puts the game on their profiles. `false`: neither, for games this machine joins. Games it hosts are still reported and confirmed. |
| `network.report_events` | `true` | `HALO_NET_REPORT_EVENTS` | Delta Stats: the games this machine hosts are recorded (kills with weapons and positions, accuracy, medals, objectives, vehicles, pickups) and sent to `network.browser_url` when each ends. Players are their names, never a hardware ID or an address; an OpenCE player is only their name, team and that game's score, place, kills and deaths. `false`: no events are recorded or sent. The carnage report of a hosted game is separate: it is sent while the game is listed (`network.list_hosted_games`). Refer to `docs/delta.md`. |
| `network.events_token` | `""` | `HALO_EVENTS_TOKEN` | Delta Stats: a dedicated server's token, from the game list's operator, so that its games count as a trusted server's. Empty: the game must be listed there, from this machine, for its events to be taken. |
| `network.events_positions` | `2` | `HALO_EVENTS_POSITIONS` | Delta Stats: the seconds between the samples of each player's position, `1` to `60`; `0`: none. |
| `network.events_limit` | `40000` | `HALO_EVENTS_LIMIT` | Delta Stats: the most events a game keeps, `64` to `200000` (about 60 bytes each); past it the position samples thin out first. |
| `network.events_part_minutes` | `30` | `HALO_EVENTS_PART_MINUTES` | Delta Stats: a long game is also sent as it stands every this many minutes (the end replaces it). `0`: only at its end. |
| `network.events_folder` | `""` | `HALO_EVENTS_FOLDER` | Delta Stats: a folder that keeps a copy of each batch sent, a JSON file each (a full path is best). Empty: none. |
| `network.client_timeout_seconds` | `15` | `HALO_NET_CLIENT_TIMEOUT_SECONDS` | Hosting: the seconds the host waits for a machine it hears nothing from before it drops it (5 to 300; the stock game waits 15). The same seconds are how long each machine's reliable stream waits for its peer to read before it gives up, and how long a host in a game waits for its own network to come back (an address renewed, a wifi drop) before it ends the game; each machine reads its own setting. A longer wait keeps players whose connection stalls (a browser tab in the background), but a machine that is really gone leaves its players frozen for longer. |
| `network.public_address` | `""` | `HALO_NET_PUBLIC_ADDRESS` | Hosting: the internet address the joiners reach this machine at, `host[:port]` (the port forwarded to `network.tunnel_port`), for a server behind a NAT with one forwarded port. It is offered first, and its name is looked up again every 5 minutes. Empty: what STUN and UPnP find. |
| `network.listings` | `"both"` | `HALO_NET_LISTINGS` | What the server browser lists. `"both"`: the dedicated servers of the master servers first, then the games players host (from the brokers). `"masters"`: the master servers' only. `"brokers"`: the brokers' only. Refer to "Server browser". |
| `network.link_share` | `"when_needed"` | `HALO_NET_LINK_SHARE` | When the game shows a server the Discord account linked to it (Settings > Network Setup > Discord Account): `"when_needed"` (a server that asks, to let you in from a VPN), `"always"` or `"never"`. Refer to "Discord account". |
| `network.masters_file` | `"masters.txt"` | `HALO_NET_MASTERS_FILE` | The file of the master servers the server browser asks for dedicated servers, next to `config.toml` unless a full path: on each line an `https://` URL and the master's key (`ed25519:<hex>`), 4 at most. A file that names none (missing, or comments alone, as the release's) leaves the official masters, built in (`https://master.opencommunityedition.com`, `https://ocemaster.halobase.net` and `https://masterce.unicade.io`). Refer to "Dedicated server". |
| `network.browser_source` | `"all"` | `HALO_NET_BROWSER_SOURCE` | The server browser's games. `"all"` (ALL GAMES): the dedicated servers first, then the games players host; `"dedicated"`: the dedicated servers of the master servers; `"players"` (P2P GAMES): the games players host. The tab at the top left of the server browser changes it. |
| `network.browser_show_empty`, `network.browser_show_full` | `true` | `HALO_NET_BROWSER_SHOW_EMPTY`, `HALO_NET_BROWSER_SHOW_FULL` | `false`: the server browser does not list the games with no player, the full games. The server browser's Filters screen sets them. |
| `network.browser_maps` | `"yes"` | `HALO_NET_BROWSER_MAPS` | `"yes"`: the server browser lists the games on maps this computer does not have. `"no"`: it does not. `"downloadable"`: only those of a Custom Edition map that the host shares. |
| `network.browser_gametype` | `"any"` | `HALO_NET_BROWSER_GAMETYPE` | The server browser lists the games of one kind only: `"any"`, `"ctf"`, `"slayer"`, `"oddball"`, `"king"` or `"race"` (the Filters screen). |
| `network.browser_sort` | `"players"` | `HALO_NET_BROWSER_SORT` | The server browser's order. `"players"`: the games with the most players first. `"dedicated"`: dedicated servers first, then by players. `"name"`, `"map"`, `"type"` or `"locked"` (games with a password first). `"servers"`, the name `"dedicated"` had while it was the default, reads as `"players"`. A `-` before one reverses it (`"-players"`). A column's title sorts by it, and again the other way. |
| `server.enabled` | `false` | `HALO_SERVER` | `true`: run as a dedicated server, as `halo --server` does. Refer to "Dedicated server". The `server.*` settings are written to `config.toml` only by a dedicated server. |
| `server.name` | `"OpenCE Server"` | `HALO_SERVER_NAME` | The game's name in the lobby and the server browser: 15 characters of printable ASCII. |
| `server.max_players` | `16` | `HALO_SERVER_MAX_PLAYERS` | The most players (2 to 127). |
| `server.min_players` | `1` | `HALO_SERVER_MIN_PLAYERS` | The players in the lobby before it counts down to a game (1 to 16). |
| `server.password` | `""` | `HALO_SERVER_PASSWORD` | The password the server browser asks for (an invite link joins without it). Empty: none. It is never logged. `HALO_SERVER_PASSWORD_FILE` names a file whose first line is it instead (a container's secret; pinned, as the variable would be). |
| `server.public` | `true` | `HALO_SERVER_PUBLIC` | `true`: the server is in everyone's server browser (on the master servers, with `network.online`). `false`: players join with its invite link, or on the LAN. |
| `server.rotation` | `"bloodgulch:ctf, sidewinder:team_slayer, prisoner:slayer"` | `HALO_SERVER_ROTATION` | The games, played one after another: `map[:gametype[+rule=value...]]`, separated by commas, semicolons or new lines, 64 at most (an entry 255 characters, the whole 4096); a line that begins with `#` is a comment. A map is a multiplayer map's name (`bloodgulch`), `custom_maps\<name>` or a level's path; a gametype is a built-in gametype's name (`slayer`, `team_slayer`, `ctf`...), an OpenCE gametype's (`swat`...), a gametype file's (`gametypes/<name>.toml`) or `file=<saved gametype>`. An entry that cannot be played is left out with a warning. A change of the rotation (a command, the web page, `sv_reload`) keeps its place: the next game is the entry after the one played last. Refer to `docs/dedicated_server.md`, "The rotation". |
| `server.rotation_fallback` | `false` | `HALO_SERVER_ROTATION_FALLBACK` | `true`: with no entry of `server.rotation` that can be played, play `bloodgulch:slayer`. `false`: stop (exit code 3). |
| `server.lobby_seconds` | `15` | `HALO_SERVER_LOBBY_SECONDS` | The seconds the lobby counts down once `server.min_players` are in (0 to 300; `0`: the game starts at once). A player's START NOW takes five seconds off it. |
| `server.postgame_seconds` | `12` | `HALO_SERVER_POSTGAME_SECONDS` | The seconds the scores show after a game (0 to 300). |
| `server.empty_seconds` | `30` | `HALO_SERVER_EMPTY_SECONDS` | The seconds a game with nobody in it goes on before it ends. `0`: it does not end. A game whose last player leaves ends at once, as the game ends it. |
| `server.idle_minutes` | `0` | `HALO_SERVER_IDLE_MINUTES` | The minutes a game goes on with no score before it ends. `0`: it does not end. |
| `server.team_start` | `"one"` | `HALO_SERVER_TEAM_START` | A team game. `"one"`: it starts with the players of one team (the next players to join balance the teams). `"both"`: it waits, saying nothing, for a player on each team. `"skip"`: while one player waits, a team game (not one `sv_map` asked for) gives way to the rotation's next entry without teams, if it has one; checked when the lobby opens and again when its countdown would begin. |
| `server.one_team_ends_game` | `false` | `HALO_SERVER_ONE_TEAM_ENDS_GAME` | A team game. `false`: it goes on while only one team's players are in it, as when it starts before the other team's players have loaded the map or they leave, to its score or time limit; a team whose players are all out of lives still ends it. `true`: it ends as soon as only one team's players are in it, as the Xbox game's does. A game a player hosts goes by `network.one_team_ends_game`. |
| `server.team_switch` | `true` | `HALO_SERVER_TEAM_SWITCH` | `true`: a player in a team game changes teams by saying `!switch` (or `!team`) in the chat; the line goes to no one, and everyone is told of the switch. Not in the postgame, co-op or Infection, and with the gametype's auto team balance only to a team with fewer players than theirs (one player bigger than the old at most after). A living player dies as they switch, no one's kill and no suicide scored. Refer to `docs/dedicated_server.md`, "Changing teams". |
| `server.team_switch_cooldown_seconds` | `30` | `HALO_SERVER_TEAM_SWITCH_COOLDOWN_SECONDS` | The seconds a player waits after a `!switch` before another (`0` to `3600`; `0`: no wait). |
| `server.motd` | `""` | `HALO_SERVER_MOTD` | A notice each machine sees when it joins (127 characters). Empty: none. |
| `server.frame_rate` | `60` | `HALO_SERVER_FRAME_RATE` | The frames a second (30 to 120); the game's ticks stay at 30 a second. A server with no other machine runs 10 frames a second. |
| `server.console`, `server.console_exit_on_eof` | `true`, `false` | `HALO_SERVER_CONSOLE`, `HALO_SERVER_CONSOLE_EXIT_ON_EOF` | `true`: the server takes commands from the standard input; it stops when the standard input ends if `server.console_exit_on_eof` is `true` (a panel can close it), after running the last line, whether or not a line's end ended it. |
| `server.init_file` | `"init.txt"` | `HALO_SERVER_INIT_FILE` | The commands run once at the start, one on each line: in the data root unless a full path. Empty: none. |
| `server.web_port`, `server.web_bind` | `8080`, `"127.0.0.1"` | `HALO_SERVER_WEB_PORT`, `HALO_SERVER_WEB_BIND` | The TCP port and IPv4 address of the web page, its API and the remote console (RCON). `0`: none. With an address beyond loopback, each web password that is set must have 8 characters or more, else the server stops (exit code 3, as for a port it may not bind or an address the machine does not have; a port in use: exit code 4); put a reverse proxy with TLS in front of it. Each server on a machine needs its own port. Read at the start only. |
| `server.web_password` | `""` | `HALO_SERVER_WEB_PASSWORD` | The admin password of the web page (8 characters or more). Empty: the server makes one at the first start, shows it once and writes it here. |
| `server.web_owner_password` | `""` | `HALO_SERVER_WEB_OWNER_PASSWORD` | A password with the owner role, for a supervisor on the server's own machine (a fleet's agent, a panel): over the API and the RCON it does what the standard input does (`quit`, `sv_stop`, `sv_restart`, the owner's settings, the game's console commands, the players' addresses). It signs in from `127.0.0.0/8` alone, never through `server.web_trusted_proxy`; from another address it is refused (`403 forbidden`) and counted as a wrong password. 8 characters or more (else the server exits with code 3). Empty: none. `sv_set` does not change it (`config.toml` and `sv_reload`). |
| `server.web_moderator_password`, `server.web_viewer_password` | `""` | `HALO_SERVER_WEB_MODERATOR_PASSWORD`, `HALO_SERVER_WEB_VIEWER_PASSWORD` | Other passwords: the moderator role (kick, mute, say, the next map, bans of one day at most) and the viewer role (the status, the players and the log; no changes). 8 characters or more when the web port is bound beyond loopback (else the server exits with code 3; on loopback, a warning). Empty: none. `sv_set` changes the moderator password, not the viewer password (`config.toml` and `sv_reload`). Each web password's variable has a `_FILE` form (`HALO_SERVER_WEB_PASSWORD_FILE`, `HALO_SERVER_WEB_OWNER_PASSWORD_FILE`...): when the variable is not set, the file's first line is the password, pinned as the variable would be; read at the start. |
| `server.web_ui` | `true` | `HALO_SERVER_WEB_UI` | `false`: the web port serves the API and RCON, but not the admin page. |
| `server.web_trusted_proxy` | `""` | `HALO_SERVER_WEB_TRUSTED_PROXY` | The address of a reverse proxy in front of the web port: its `X-Forwarded-For` (the last entry, the one the proxy added, an IPv4 or IPv6 address with or without a port), `-Host` and `-Proto` headers are believed, and a sign-in through it with `X-Forwarded-Proto: https` gets a `Secure` cookie. Empty: none. |
| `server.metrics` | `true` | `HALO_SERVER_METRICS` | `true`: the web port serves `/metrics` (Prometheus) without a password. |
| `server.log_format` | `"text"` | `HALO_SERVER_LOG_FORMAT` | The standard output's lines: `"text"` or `"json"`. |
| `server.log_addresses` | `false` | `HALO_SERVER_LOG_ADDRESSES` | `true`: the players' internet addresses and hardware IDs are in the log, the events and the API for every role (the owner's console always has them). |
| `server.log_debug_echo` | `false` | `HALO_SERVER_LOG_DEBUG_ECHO` | `true`: the lines of `debug.txt` are also written to the standard error. |
| `server.status_file` | `""` | `HALO_SERVER_STATUS_FILE` | A file the status (as `/api/status` gives it) is written to every 2 seconds, for a panel without HTTP. Empty: none. |
| `server.auto_update` | `"install"` | `HALO_SERVER_AUTO_UPDATE` | `"check"`: every `server.update_check_minutes`, the server looks for a newer release and logs it (the Docker image's default: its image is updated instead). `"install"`: it also installs it at once (on a thread of its own, the server playing on meanwhile) and stops with exit code 5, to be started again: a release of the same network version once the server has been empty for 10 minutes; one of a new network version when the game ends (players are told "This server updates after this game"; in the lobby, after 30 seconds' notice), a game going on past `server.update_game_minutes` being ended with its scores. An install that fails is tried again at the next check. `"off"`: neither. Refer to `docs/dedicated_server.md`, "Updates". |
| `server.update_check_minutes` | `30` | `HALO_SERVER_UPDATE_CHECK_MINUTES` | The minutes between checks for a newer release (`5` to `1440`; the first two minutes after the start). |
| `server.update_game_minutes` | `30` | `HALO_SERVER_UPDATE_GAME_MINUTES` | After a new network version's install, the minutes a game may go on before it is ended for the update (`0`: until it ends; up to `240`). |
| `server.upnp` | `false` | `HALO_SERVER_UPNP` | `true`: ask the router (UPnP) to forward the tunnel's port (as `network.allow_upnp`, for a server at home). |
| `server.coop_difficulty` | `"normal"` | `HALO_SERVER_COOP_DIFFICULTY` | The difficulty of co-op entries of the rotation (`<level>:coop`): `"easy"`, `"normal"`, `"hard"` or `"impossible"`. |
| `server.list_on_brokers` | `false` | `HALO_SERVER_LIST_ON_BROKERS` | `true`: the server is also listed with the games players host (through the brokers), for server browsers without master servers. |
| `server.master_publish` | `true` | `HALO_SERVER_MASTER_PUBLISH` | `true`: a public server is published to the master servers, signed with the publisher key. |
| `server.masters_file` | `"masters.txt"` | `HALO_SERVER_MASTERS_FILE` | The master servers the server is published to, next to `config.toml` unless a full path: on each line an `https://` URL and the master's key (`ed25519:<hex>`). None named: the official masters, built in. |
| `server.publisher_key_file` | `"publisher.key"` | `HALO_SERVER_PUBLISHER_KEY_FILE` | The operator's Ed25519 key for the master servers (`halo --server --keygen` makes it), next to `config.toml` unless a full path. In a container, `HALO_SERVER_PUBLISHER_KEY` can hold the key itself. |
| `server.instance` | `""` | `HALO_SERVER_INSTANCE` | A short name that tells this server from the operator's other servers on the master servers (letters, digits, `-` and `_`). Empty: made from `server.name`. |
| `server.region` | `""` | `HALO_SERVER_REGION` | A region the server browser shows (`eu`, `na-east`...): 16 characters. Empty: none. |
| `server.chat_filter` | `"off"` | `HALO_SERVER_CHAT_FILTER` | The words the server keeps out of its chat and its players' names (streamer mode's list): `"off"`; `"censor"`, a line's words shown as stars; `"block"`, a line with them refused (its sender told why) and a player whose name has them refused at the door. Links are `network.text_chat`'s. |
| `server.chat_filter_slurs`, `server.chat_filter_swearing`, `server.chat_filter_insults` | `"mild"`, `"off"`, `"off"` | `HALO_SERVER_CHAT_FILTER_SLURS`, `_SWEARING`, `_INSULTS` | With `server.chat_filter`, each group's words kept out: `"off"`, `"severe"` (the worst), `"strong"` or `"mild"` (all). |
| `server.vpn_policy` | `"link"` | `HALO_SERVER_VPN_POLICY` | Machines joining from the address of a VPN, a Tor exit or a datacenter (the master servers' netlist): `"link"`, refused unless the player shows a Discord account linked at a master server this server publishes to; `"block"`, refused; `"off"`, let in. Refer to `docs/dedicated_server.md`, "VPNs and linked Discord accounts". |
| `server.vpn_fail` | `"open"` | `HALO_SERVER_VPN_FAIL` | Until a netlist is held: `"open"` lets every machine in, `"closed"` refuses those from the internet as `server.vpn_policy` `"block"` would. |
| `server.vpn_list` | `""` | `HALO_SERVER_VPN_LIST` | A netlist file checked besides the master servers' (next to `config.toml` unless a full path): for a server that publishes nowhere, or a test. Read at the start and by `sv_reload`. |
| `server.vpn_check_lan` | `false` | `HALO_SERVER_VPN_CHECK_LAN` | Check the LAN's machines' addresses against the netlist too (tests). |
| `server.link_min_age_days` | `365` | `HALO_SERVER_LINK_MIN_AGE_DAYS` | A machine joining over a VPN with a linked Discord account is refused when the account is younger than this many days (0: any age). |
| `server.link_one_seat` | `true` | `HALO_SERVER_LINK_ONE_SEAT` | Refuse a second machine of a linked Discord account already in the game. |
| `server.max_machines_per_address` | `0` | `HALO_SERVER_MAX_MACHINES_PER_ADDRESS` | The machines of one address (an internet play peer's real one) that may play at once; one more is refused ("too many players from your address"). `0`: no limit. |
| `server.afk_kick_minutes` | `5` | `HALO_SERVER_AFK_KICK_MINUTES` | The minutes a player may be away from the controls in a game (no button, stick, trigger or turn of the view) before being kicked, told a minute before (`0`: never; up to `60`). The lobby, the postgame, cinematics and time dead do not count. |
| `server.afk_kick_when_full` | `false` | `HALO_SERVER_AFK_KICK_WHEN_FULL` | `true`: players away are kicked only while the game is full, after `server.afk_kick_full_minutes`. |
| `server.afk_kick_full_minutes` | `3` | `HALO_SERVER_AFK_KICK_FULL_MINUTES` | With `server.afk_kick_when_full`, the minutes away before a kick (`2` to `60`). |
| `server.coop_bsp_switch` | `"majority"` | `HALO_SERVER_COOP_BSP_SWITCH` | A co-op loading zone: `"majority"`, it switches the level's part once more than half of the living players who are not away stand in zones to it (the others are told how many more must cross); `"anyone"`, the first player in one. A mission script's switch is not held, except one back while players still stand in the volume a script switched it for (NETCODE.md). |
| `server.coop_bsp_switch_cooldown_seconds` | `15` | `HALO_SERVER_COOP_BSP_SWITCH_COOLDOWN_SECONDS` | The seconds after a loading zone switched the level's part before another may (`0` to `300`). Each switch is told, logged and a `coop_bsp_switch` event. |
| `server.vehicle_riding_override_gametype` | `false` | `HALO_SERVER_VEHICLE_RIDING_OVERRIDE_GAMETYPE` | `true`: turns the gametype's override off on a dedicated server, so multiplayer uses the base setting, `network.vehicle_riding`; a map's own choice still wins. Counts from the next map. Ignored by a listen host. |
| `server.enemy_vehicle_entry` | `false` | `HALO_SERVER_ENEMY_VEHICLE_ENTRY` | Allow players to enter empty seats in vehicles occupied by opponents when the dedicated server overrides the gametype. |
| `server.enemy_vehicle_entry_override_gametype` | `false` | `HALO_SERVER_ENEMY_VEHICLE_ENTRY_OVERRIDE_GAMETYPE` | Use `server.enemy_vehicle_entry` in place of the gametype's ENEMY VEHICLE ENTRY rule in multiplayer. From the next map, enabling it disconnects players without support and requires version 45 with this rule. |
| `server.map_vote` | `false` | `HALO_SERVER_MAP_VOTE` | `true`: as the lobby opens after a game, the players vote for the next game among `server.map_vote_choices` entries of the rotation at random, on a screen of their lobby; the rotation goes on after the winner. |
| `server.map_vote_choices` | `4` | `HALO_SERVER_MAP_VOTE_CHOICES` | The entries a map vote offers (`2` to `8`). |
| `server.map_vote_seconds` | `20` | `HALO_SERVER_MAP_VOTE_SECONDS` | How long a map vote runs (`5` to `120`); it ends sooner once every player has voted. |
| `server.master_publish_address` | `false` | `HALO_SERVER_MASTER_PUBLISH_ADDRESS` | `true`: the master servers can give this server's address to players. `false`: only their probe uses it. |
| `discord.application_id` | the application of the project (Chupathingy) | `HALO_DISCORD_APPLICATION` | The Discord application the game shows as. Empty: no Discord. |
| `discord.presence` | `"full"` | `HALO_DISCORD_PRESENCE` | What Discord shows: `"full"` (game type, map, score, players, time, pictures), `"minimal"` (only "Playing" and the Discord application's name, `discord.application_id`'s: Chupathingy's) or `"off"`. The buttons say "Get Fractum Halo" (the fork's releases) and the logo is the fork's. Network Setup in the Chupathingy menus. |
| `discord.show_server_name` | `true` | `HALO_DISCORD_SHOW_SERVER_NAME` | `true`: Discord shows the name of the network game. |
| `discord.show_join` | `true` | `HALO_DISCORD_SHOW_JOIN` | `true`: while this machine hosts a public game (in the server browser, no password), Discord friends can join it: Join and Ask to Join on your profile, and a Join card for an invite sent in a chat. |
| `discord.accept_join_requests` | `false` | `HALO_DISCORD_ACCEPT_JOIN_REQUESTS` | `true`: the game accepts every Ask to Join for the public game you host. `false`: Discord handles the request. |
| `discord.register_launch` | `true` | `HALO_DISCORD_REGISTER_LAUNCH` | `true`: once connected to Discord, the game tells it how to start Fractum Halo, as Discord's own SDK does. Then Discord shows Join to friends whose game is closed, and starts the game for it. Windows: `HKEY_CURRENT_USER\Software\Classes\discord-<application>`. Linux and FreeBSD: `discord-<application>.desktop` in `~/.local/share/applications`. macOS: the app becomes the handler of `discord-<application>://`. An entry of another program's is left alone (ChupathingyCE's is taken as the fork's own: the two share the Discord application, and either one joins its games). `false`: nothing is registered. |
| `maps.torrents` | `true` | `HALO_MAP_TORRENTS` | `true`: a Custom Edition map that this machine does not have is downloaded when joining a game on it, from other players and seed boxes (BitTorrent), if the index of the maps' torrents has it. `false`: never downloads (and never seeds). Refer to [docs/map_torrents.md](../../docs/map_torrents.md). Not in the browser build. |
| `maps.download_screen` | `true` | `HALO_MAP_DOWNLOAD_SCREEN` | `true`: while a map downloads before its game is joined, Halo's loading screen covers the menus, its light sweeping across as the map comes, with the map's name and how much has come; B stops the download (`port/linux/game/download_screen.c`). It follows every download: over BitTorrent, from the map repositories and archives of Online Games, and from the host's own map sharing (there B leaves the lobby). `false`: the menus stay up, and their status line says how the download goes. Also in the browser build, for a map the page fetches before the Server Browser joins. |
| `maps.seed` | `"host"` | `HALO_MAP_SEED` | Seed the Custom Edition map that this machine's network game is on: `"host"` while hosting, `"all"` also while joined, `"off"` never. |
| `maps.upload_limit` | `512` | `HALO_MAP_UPLOAD_LIMIT` | The most that seeding sends, in KB each second, however many players download, so that the game's own traffic comes first. `0`: no limit. |
| `maps.download_limit` | `0` | `HALO_MAP_DOWNLOAD_LIMIT` | The most that a map download takes, in KB each second. `0`: no limit. |
| `maps.torrent_port` | `0` | `HALO_MAP_TORRENT_PORT` | The TCP port that the downloads of other players connect to, and the UDP port of the DHT. `0`: the game selects a port. Forward a fixed one on the router so that players behind other routers can reach this machine. |
| `maps.dht` | `true` | `HALO_MAP_DHT` | `true`: the peers of a map are found through the mainline DHT. `false`: only through the trackers. |
| `maps.trackers` | the map archive's tracker (`halovps.fractumseraph.net:6969`, UDP and HTTP) | `HALO_MAP_TRACKERS` | The trackers that every map's torrent is announced to (`udp://host:port/announce` or `http://host/announce`), with commas between them. Empty: none. |
| `maps.web_seeds` | `"http://halomaps.fractumseraph.net/maps/"` | `HALO_MAP_WEB_SEEDS` | The `http://` folders that hold the maps under their file names, with commas between them; a download also takes pieces from them. Empty: none. |
| `maps.archives` | `"halonet,halomaps"` | `HALO_MAP_ARCHIVES` | Linux, Windows and macOS. When BitTorrent does not give a map (the download fails, or brings nothing for 30 seconds), it is taken out of the zip that the index names for it in the community's archives, in this order: `halonet` (maps.halonet.net), `halomaps` (halomaps.org), and checked against the index's info hash. Empty: none. Refer to `docs/map_torrents.md`. |
| `maps.torrent_index` | `"map_torrents.txt"` | `HALO_MAP_TORRENT_INDEX` | The index of the maps' torrents (`tools/map_torrents.py`), next to `config.toml` unless a full path. The builds put `port/assets/network/map_torrents.txt` there. |
| `maps.index_url` | `"https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt"` | `HALO_MAP_INDEX_URL` | Comma-separated `https://` URLs of the approved map list as published, each with its signature at `<url>.sig`; looked at when the game starts and every hour while internet play is on (`network.online`). A list signed with the fork's release key and newer than `maps.torrent_index`'s is used in its place, and cached, so maps approved since the build are downloaded too (`docs/map_torrents.md`, "The list, fetched"). Empty for none. |
| `update.auto` | `true` | `HALO_UPDATE_AUTO` | `true`: at start-up, the game looks for a new version. Refer to "Updates". `false`: the game does not look. |
| `crash_reports.upload` | `"yes"` (this fork's; ChupathingyCE's is `"ask"`) | `HALO_CRASH_REPORTS` | Desktop builds (releases and nightlies). `"yes"`: the game sends a report of each crash to the developers, through `network.browser_url`. `"no"`: the game sends no reports. `"ask"`: the game asks after the next crash (on Linux, macOS and Android, when it starts the next time) and writes the answer here. On the PRIVACY page of Network Settings (Chupathingy menus) and the setup screen's Network tab. Refer to "Crash reports" below and in [port/windows/README.md](../windows/README.md#crash-reports). |
| `streamer.enabled` | `false` | `HALO_STREAMER_MODE` | `true`: streamer mode hides offensive words, as stars, in the names and text of other players, maps and mods, at the levels below. Refer to "Streamer mode". STREAMER MODE in Settings > Network Setup > Streamer Mode. |
| `streamer.slurs` | `"mild"` | `HALO_STREAMER_SLURS` | With `streamer.enabled`, the slurs (race, ethnicity, sexuality, gender, disability) hidden: `"off"`, `"severe"`, `"strong"` (strong and severe) or `"mild"` (all). CENSOR SLURS in Settings > Network Setup > Streamer Mode. |
| `streamer.swearing` | `"strong"` | `HALO_STREAMER_SWEARING` | With `streamer.enabled`, the swearing and sexual words hidden: `"off"`, `"severe"`, `"strong"` or `"mild"`. CENSOR SWEARING in Settings > Network Setup > Streamer Mode. |
| `streamer.insults` | `"off"` | `HALO_STREAMER_INSULTS` | With `streamer.enabled`, the insults that are not slurs hidden: `"off"`, `"severe"`, `"strong"` or `"mild"`. CENSOR INSULTS in Settings > Network Setup > Streamer Mode. |
| `update.channel` | `"release"` (a test build: `"testing"`, a nightly: `"nightly"`) | `HALO_UPDATE_CHANNEL` | Which builds to update to. `"release"`: releases. `"testing"`: test builds and releases. `"nightly"`: nightlies, test builds and releases. Refer to "Update channels". |
| `update.offer_64bit` | `true` | `HALO_UPDATE_OFFER_64BIT` | The 32-bit Windows build only. `true`: on 64-bit Windows, when the game looks for a new version, it offers the 64-bit build once. `false`: it doesn't, and "Keep 32-bit" writes this. |
| `debug.update_answer` | `""` | `HALO_UPDATE_ANSWER` | The answer to the update question, for automatic tests: `yes`, `no` or `never`. Empty: the game asks. |
| `debug.network_test_devices` | `0.0` | `HALO_NETWORK_TEST_DEVICES` | In a test game every machine logs its devices each second, and every this many seconds the host flips each device's position group, for `tools/device_sync_check.py`. `0`: never. |
| `debug.network_test_looks` | `0.0` | `HALO_NETWORK_TEST_LOOKS` | In a test game every machine logs its vehicles' regions' permutations each second, and every this many seconds the host gives each vehicle's first region of several permutations its next. `0`: never. |
| `debug.network_test_extras` | `0.0` | `HALO_NETWORK_TEST_EXTRAS` | In a test game every machine logs each player's flashlight and weapon heat each second, and every this many seconds the host turns every player's flashlight the other way and heats every one's weapon. `0`: never. |
| `debug.network_test_shots`, `debug.network_shots_own_random` | `false`, `false` | `HALO_NETWORK_TEST_SHOTS`, `HALO_NETWORK_SHOTS_OWN_RANDOM` | In a test game every machine logs each round it fires and where it went off (`tools/shot_sync_check.py`); the second has each machine draw the rounds' error from its own random numbers, as before 0.9.3c, to compare. |
| `debug.exit_after` | `0.0` | `HALO_EXIT_AFTER` | The game stops after this number of seconds (from when its window opens; with `debug.null_renderer`, or no display, from its first frame; a dedicated server stops as `quit` stops it). `0`: never. |
| `debug.screenshot_directory`, `debug.screenshot_every` | `""`, `0` | `HALO_SCREENSHOT_DIR`, `HALO_SCREENSHOT_EVERY` | The game writes each Nth frame to this folder as a BMP file. |
| `debug.screenshot_window` | `false` | `HALO_SCREENSHOT_WINDOW` | `true`: those screenshots are of the window as shown, with the overlay's screens (Online Games and others) on the frame. |
| `debug.hidden_window`, `debug.null_renderer` | `false` | `HALO_HIDDEN_WINDOW`, `HALO_NULL_RENDERER` | `true`: no visible window, or no graphics. |
| `debug.campaign_checkpoint` | `false` | `HALO_CAMPAIGN_CHECKPOINT` | `true`: with `debug.determinism`, the run starts from the staged checkpoint `u:\bench\savegame.bin` (a solo campaign segment), and a recording reads the real controllers, keyboard and mouse. A checkpoint that can't be used exits with a non-zero status. See [campaign benchmarks](../../tools/campaign_bench.md). |
| `debug.frame_log` | `""` | `HALO_FRAME_LOG` | A file to write a line to for each frame drawn once a determinism replay's game has started: the tick, the frame's microseconds, the game thread's CPU microseconds (`-1` where not known). The fixed benchmark, `tools/bench.py`, reads it to compare builds and renderers (bgfx against OpenGL) over the same ticks. Empty: none. |
| `debug.freeze_at_tick` | `0` | `HALO_FREEZE_AT_TICK` | The game stops at this tick of a map, as `game_speed 0` does, and keeps drawing it, so every run shows the same moment: `tools/renderer_gate.py` compares OpenGL's and bgfx's pictures this way. With it, the console's `screenshot <name>` saves the next frame as `screenshots/<name>.png`. `0`: never. |
| `debug.frame_hitches` | `0` | `HALO_FRAME_HITCHES` | Log each frame in a map's first minute that comes more than this many milliseconds after the one before it, then how many there were: the measure of what was still made in play. `33` is two frames at 60 Hz; a software renderer needs more. `0`: none. |
| `debug.draw_every_shader` | `false` | `HALO_DRAW_EVERY_SHADER` | Draw a map's first frame first, unseen, through every shader its tags hold, so its shader list (`display.prepare_shaders`) has them all: how `tools/shader_keys.py` makes the stock maps' list. Based on work by goatbutt and the OpenH1 team. |
| `debug.gpu_stats`, `debug.gpu_trace_frame`, `debug.gpu_trace_constants`, `debug.gpu_dump_shaders`, `debug.texture_dump_directory`, `debug.texture_log`, `debug.gl_debug`, `debug.texture_no_cache` | off | `HALO_GPU_STATS`, `HALO_GPU_TRACE`, `HALO_GPU_TRACE_CONSTANTS`, `HALO_GPU_DUMP_SHADERS`, `HALO_TEXTURE_DUMP`, `HALO_TEXTURE_LOG`, `HALO_GL_DEBUG`, `HALO_TEXTURE_NO_CACHE` | Tools to find problems in the graphics: counts for each frame, all the GL state of one frame, the GLSL code, the textures. |
| `debug.gpu_draw_list`, `debug.gpu_capture` | off | `HALO_GPU_DRAW_LIST`, `HALO_GPU_CAPTURE` | The draw list: with it on, the console's `draw_list` (or `draw_list <name>`) writes the next frame's draws and clears to `logs/draw-list-<name>.txt`, one line each with its vertex shader (id and code hash), pixel shader (combiner hash), textures (format, size, pixel hash), target, viewport, states, primitive count and what the renderer did with it (drawn, or skipped and why). OpenGL and bgfx write the same form from the same state, so `python3 tools/draw_hash.py lists a.txt b.txt` names the first draw two renderers or two builds did differently at one camera spot (`debug_camera_load`). `debug.gpu_trace_frame` writes the list of its frame too. On bgfx the list also notes each view and bgfx's times for it; with `debug.gpu_capture` on Metal (and the game started with `MTL_CAPTURE_ENABLED=1` in its environment) the frame is also captured beside it as a `.gputrace` for Xcode (a few hundred MB). For Vulkan or Direct3D 11, start the game from RenderDoc and capture there (RenderDoc's own key). With the `bgfx` renderer `debug.gpu_stats` also logs each vertex and pixel shader pair a draw was left out for, once, and why (failed, or not made yet), and the game's `rasterizer_wireframe` draws the triangles' edges as on OpenGL. |
| `debug.bgfx_telemetry` | `false` (`true` in bgfx tester builds) | `HALO_BGFX_TELEMETRY` | With the `bgfx` renderer, the numbers a tester's debug.txt needs: at the start the build, renderer, GPU, driver, window and present mode; each minute bgfx's handles in use against its limits (textures, frame buffers, buffers, programs, shaders, uniforms, occlusion queries), any memory bgfx reports, the frame times (min, average, 99th percentile, max) and the shaders and pipelines made in that minute with the slowest; and one loud line the first time bgfx cannot make a handle of a kind. A bgfx tester build is one whose version ends in `-bgfx.<n>` (made by hand from the bgfx-testing branch): it also draws with `bgfx` by default, OpenGL one choice away on the RENDERER row, and never asks Mac players about Metal. |
| `debug.discord_log` | `false` | `HALO_DISCORD_LOG` | Log each activity sent to Discord, without the invite. |
| `debug.service_choice` | `false` | `HALO_SERVICE_CHOICE` | Show ONLINE SERVICE (`network.service`) in Network Settings while only Delta is available. |
| `debug.menu_open` | `""` | `HALO_MENU_OPEN` | Start on this screen of the menus (`main_menu/settings_select/...`, as `port/assets/menus` names it), a player profile being edited, to look at it. A settings screen's `#view=<name>` opens that nested list (`#view=buttons`). |
| `debug.draw_hash`, `debug.draw_hash_trace` | `false`, `-1` | `HALO_DRAW_HASH`, `HALO_DRAW_HASH_TRACE` | The draw-stream hash: each frame, a line in the log with a hash of every draw and clear the game gave the renderer in order (`stream`), the same in any order (`set`) and the frame's colours (`picture`, OpenGL only), to show that a change to the renderer draws the same frames. `tools/draw_hash.py` compares two settings of a build this way on frozen views. With `_trace`, every draw of the first frame at that tick is logged with its parts' hashes, to find what differs. Consoles: with their developer tools only. |
| `debug.fixed_step` | `false` | `HALO_FIXED_STEP` | `true`: a game of this computer alone runs one tick a frame, whatever time has passed, so that it plays the same every time (tests, `tools/stagekit`). It is also the draw hash's repeatable run: every frame is one tick (a thirtieth of a second) of game time however long it took to draw, and each game starts from the same random numbers (`debug.determinism_seed`), so frame by frame two runs show the same moment. With smooth motion on (`display.max_fps` other than 30). Consoles: with their developer tools only. |
| `debug.gpu_skip_vertex_shaders`, `debug.gpu_debug_expression`, `debug.gpu_debug_flat`, `debug.gpu_debug_texture0` | off | `HALO_GPU_SKIP_VS`, `HALO_GPU_DEBUG_EXPR`, `HALO_GPU_DEBUG_FLAT`, `HALO_GPU_DEBUG_T0` | Tools to find problems in the graphics: skip the draws of a vertex shader, or replace the output of all pixel shaders with a GLSL expression (for example `t0.rgb`). |
| `debug.network_test`, `debug.network_test_start`, `debug.network_test_kill`, `debug.network_test_score`, `debug.network_test_shoot`, `debug.network_test_shoot_walls`, `debug.network_test_shoot_flight`, `debug.network_test_shoot_weapon`, `debug.network_test_vehicle`, `debug.network_test_pickup`, `debug.network_test_pickup_weapon`, `debug.network_test_fall`, `debug.network_test_bomb_in_goal`, `debug.network_test_bomb_throw`, `debug.network_test_bomb_keep`, `debug.network_test_mcc_request`, `debug.network_test_team_change`, `debug.network_test_pause`, `debug.network_test_moderate`, `debug.network_test_moderate_time`, `debug.network_test_local_players`, `debug.network_test_split_leave`, `debug.network_test_password`, `debug.network_test_invite_file`, `debug.test_input` | off | `HALO_NETWORK_TEST`, `HALO_NETWORK_TEST_START`, `HALO_NETWORK_TEST_KILL`, `HALO_NETWORK_TEST_SCORE`, `HALO_NETWORK_TEST_SHOOT`, `HALO_NETWORK_TEST_SHOOT_WALLS`, `HALO_NETWORK_TEST_VEHICLE`, `HALO_NETWORK_TEST_PICKUP`, `HALO_NETWORK_TEST_PICKUP_WEAPON`, `HALO_NETWORK_TEST_FALL`, `HALO_NETWORK_TEST_BOMB_IN_GOAL`, `HALO_NETWORK_TEST_BOMB_THROW`, `HALO_NETWORK_TEST_BOMB_KEEP`, `HALO_NETWORK_TEST_MCC_REQUEST`, `HALO_NETWORK_TEST_TEAM_CHANGE`, `HALO_NETWORK_TEST_PAUSE`, `HALO_NETWORK_TEST_MODERATE`, `HALO_NETWORK_TEST_MODERATE_TIME`, `HALO_NETWORK_TEST_LOCAL_PLAYERS`, `HALO_NETWORK_TEST_SPLIT_LEAVE`, `HALO_NETWORK_TEST_PASSWORD`, `HALO_NETWORK_TEST_INVITE_FILE`, `HALO_TEST_INPUT` | Automatic tests of system link (`game/network_test.c`). Refer to `NETCODE.md`. |
| `debug.map_repositories` | `""` | `HALO_MAP_REPOSITORIES` | Tests: the community map repositories a missing map is asked from, their addresses split by spaces (a fake one, when testing). Empty: HaloNet's. |
| `debug.network_test`, `debug.network_test_start`, `debug.network_test_kill`, `debug.network_test_score`, `debug.network_test_shoot`, `debug.network_test_shoot_walls`, `debug.network_test_shoot_flight`, `debug.network_test_shoot_weapon`, `debug.network_test_vehicle`, `debug.network_test_flip`, `debug.network_test_enemy_entry`, `debug.network_test_enemy_entry_rule`, `debug.network_test_pickup`, `debug.network_test_pickup_weapon`, `debug.network_test_fall`, `debug.network_test_vehicle_kill`, `debug.network_test_bomb_in_goal`, `debug.network_test_bomb_throw`, `debug.network_test_bomb_keep`, `debug.network_test_mcc_request`, `debug.network_test_team_change`, `debug.network_test_pause`, `debug.network_test_moderate`, `debug.network_test_moderate_time`, `debug.network_test_local_players`, `debug.network_test_split_leave`, `debug.network_test_password`, `debug.network_test_invite_file`, `debug.network_test_name`, `debug.network_test_preview`, `debug.test_input` | off | `HALO_NETWORK_TEST`, `HALO_NETWORK_TEST_START`, `HALO_NETWORK_TEST_KILL`, `HALO_NETWORK_TEST_SCORE`, `HALO_NETWORK_TEST_SHOOT`, `HALO_NETWORK_TEST_SHOOT_WALLS`, `HALO_NETWORK_TEST_SHOOT_FLIGHT`, `HALO_NETWORK_TEST_SHOOT_WEAPON`, `HALO_NETWORK_TEST_VEHICLE`, `HALO_NETWORK_TEST_FLIP`, `HALO_NETWORK_TEST_ENEMY_ENTRY`, `HALO_NETWORK_TEST_ENEMY_ENTRY_RULE`, `HALO_NETWORK_TEST_PICKUP`, `HALO_NETWORK_TEST_PICKUP_WEAPON`, `HALO_NETWORK_TEST_FALL`, `HALO_NETWORK_TEST_VEHICLE_KILL`, `HALO_NETWORK_TEST_BOMB_IN_GOAL`, `HALO_NETWORK_TEST_BOMB_THROW`, `HALO_NETWORK_TEST_BOMB_KEEP`, `HALO_NETWORK_TEST_MCC_REQUEST`, `HALO_NETWORK_TEST_TEAM_CHANGE`, `HALO_NETWORK_TEST_PAUSE`, `HALO_NETWORK_TEST_MODERATE`, `HALO_NETWORK_TEST_MODERATE_TIME`, `HALO_NETWORK_TEST_LOCAL_PLAYERS`, `HALO_NETWORK_TEST_SPLIT_LEAVE`, `HALO_NETWORK_TEST_PASSWORD`, `HALO_NETWORK_TEST_INVITE_FILE`, `HALO_NETWORK_TEST_NAME`, `HALO_NETWORK_TEST_PREVIEW`, `HALO_TEST_INPUT` | Automatic tests of system link (`game/network_test.c`). Refer to `NETCODE.md`. |
| `debug.map_fetch_folder`, `debug.map_fetch_result`, `debug.map_fetch_name`, `debug.map_fetch_held`, `debug.map_fetch_maximum` | `""`, `""`, `""`, `""`, `512` | `HALO_MAP_FETCH_FOLDER`, `HALO_MAP_FETCH_RESULT`, `HALO_MAP_FETCH_NAME`, `HALO_MAP_FETCH_HELD`, `HALO_MAP_FETCH_MAXIMUM` | The map bot's fetch (`debug.network_test = "fetch:<host>"`): the folder the map goes in, the result file (empty: `result.json` in the folder), the map it came for (its file's name; empty for any), the map versions already held (8 hex digits each, commas between), and the largest map taken in MB (up to 512). Refer to "Map sharing". |
| `debug.test_gamepads` | 0 | `HALO_TEST_GAMEPADS` | Virtual gamepads (SDL's, up to 4) for tests of split screen: `debug.test_input`'s `menu:` script presses their buttons and sticks as `pad<n>:<button>` (`pad2:a`, `pad1:rs_left`) and takes them out and back with `pad<n>:unplug` and `pad<n>:plug`. |
| `debug.join_screen` | `""` | `HALO_JOIN_SCREEN_PREVIEW` | The join screen over the main menu once, with nothing joined, for tests and screenshots: `"connecting"` or `"downloading"`, then `":<game name>"` if you like. B closes it. |
| `debug.prompt_device` | `""` | `HALO_PROMPT_DEVICE` | Draws every button prompt for one device, whatever is used, for screenshots and tests: `keyboard`, `xbox`, `playstation`, `nintendo`, `steam_deck`, `wiiu` or `steam_controller` (`src/ui_overlay.c`). Empty: the device used last, as `src/xinput_sdl.c` tells it (a Steam Deck and a Steam Controller by Valve's USB numbers, `include/halo_prompt_schemes.h`). |
| `debug.replay_camera` | `false` | `HALO_REPLAY_CAMERA` | `true`: in an input replay (`debug.determinism`), the first-person and following cameras look where each local player's recording aims, not where the live controls do. `false`: as before. |
| `debug.determinism`, `debug.determinism_hashes`, `debug.determinism_positions`, `debug.determinism_ticks`, `debug.determinism_seed` | off | `HALO_DETERMINISM`, `HALO_DETERMINISM_HASHES`, `HALO_DETERMINISM_POSITIONS`, `HALO_DETERMINISM_TICKS`, `HALO_DETERMINISM_SEED` | The input-replay check of the simulation (`game/determinism_check.c`, `tools/test_determinism.py`): `record:<file>` writes every tick's player actions, `replay:<file>` plays them back, with a line of hashes of the game's state after each tick, and each player's unit position, velocity and vitality (for checking trick replays). A recording keeps its seed and the host's rules that change the simulation (`network.air_turn_aim`), and a replay plays by those, whatever its own settings say. |
| `debug.ce_replay_check` | `false` | `HALO_CE_REPLAY_CHECK` | The check of the Custom Edition corrections' replay (`game/ce_replay.c`, `tools/test_ce_replay.py`): in a game hosted here, the first player's biped is run again every half second from a snapshot of its state, as a server's correction runs it, and the log says how far the replay ends from the game's own run. It changes the game it checks, so it runs only in a solo game (never with other players or on a Custom Edition server). Off by default. |
| `controls.walk` | `""` | `HALO_KEY_WALK` | A walk key: while held, the keyboard moves at half speed, as a stick pushed halfway does, so a keyboard player can walk as a controller's can. Empty, the default, is none, as before. Controls Setup's Movement: Walk. |
| `controls.delta` | `"F3"` (macOS: `"F3, Backslash"`) | `HALO_KEY_DELTA` | The keys that open and close the Delta Guide (`game/guide.c`), separated by commas: `"F3"` to `"F8"` (F9 and F10 are the screenshot and clip keys), or another key the game doesn't use (never \`, the console's). On a Mac, F3 is Mission Control and the F keys are the Mac's own unless fn is held, so the Mac's default adds the backslash key (`Backslash`), and the Delta Guide's prompts there show it. The Delta Guide's SETTINGS has OPEN KEY to pick. Not on the consoles yet. |
| `controls.delta_button` | `true` | `HALO_DELTA_BUTTON` | The first player's controller Guide button opens the Delta Guide, where SDL can read it (Steam and the Xbox Game Bar may keep it). Split screen's other players never open it, and it doesn't open over chat typing. The Delta Guide's SETTINGS has GUIDE BUTTON, named as the controller in use names it (PS BUTTON, HOME BUTTON, STEAM BUTTON). |
| `controls.screenshot` | `"F9"` | `HALO_KEY_SCREENSHOT` | Saves a screenshot (`src/capture.c`): what the window shows, the HUD, the Delta Guide, Online Games and the other overlay screens included (not the black bars, and not the toast of the screenshot before), at the window's size, as a PNG in `<data root>/screenshots/`, named `<map>_<YYYY-MM-DD_HH-MM-SS>.png`. Print Screen always works too. With OpenGL it is read back without waiting for the GPU; the bgfx renderer's screenshot of the window waits for it, a one-frame hitch per screenshot. Written on a thread of its own. Desktop only (`HALO_CONSOLE_NO_CAPTURE`). |
| `controls.capture_buttons` | `false` | `HALO_CAPTURE_BUTTONS` | A controller takes screenshots too: its Share button, or Back and the right stick together. Back and the left stick save a clip. |
| `controls.clip` | `"F10"` | `HALO_KEY_CLIP` | Saves the last `clips.seconds` as an MP4 in `<data root>/clips/`, named as screenshots are, when `clips.enabled` is on (`src/capture_clips.c`). |
| `clips.enabled`, `clips.seconds` | `false`, `30` | `HALO_CLIPS`, `HALO_CLIPS_SECONDS` | Keep the last 5 to 120 seconds of the game encoded in memory, picture and sound, for `controls.clip`: H.264 where the system has an encoder FFmpeg can drive (the hardware's on macOS through VideoToolbox, up to 1920x1080 at 60; Windows's own through Media Foundation, up to 1280x720 at 30; the GPU's on Linux through VAAPI, up to 1920x1080 at 60, with the system's libva loaded at run time, `src/capture_clips_vaapi.c`), else FFmpeg's MPEG-4 Part 2 (up to 1280x720 at 30), which browsers and Discord don't play; AAC sound. On Linux without a VAAPI H.264 encoder (no libva, or NVIDIA's driver), clips are MPEG-4 Part 2 as before; the CLIPS row shows UNAVAILABLE only if neither encoder is there. The renderer scales and reads the frame back behind fences and lends it to an encoder thread; nothing runs while off. Read at start. `debug.clips_software` forces the software encoder, for tests. |
| `films.record`, `films.keep` | `false`, `25` | `HALO_FILMS_RECORD`, `HALO_FILMS_KEEP` | Films of your last games (`game/films.c`, the file's form in `game/film_rules.h`): each game's start and every tick's player actions, written to `<save root>/films/`, the newest `films.keep` kept. For now the games this machine runs alone (split screen, bots); not a game hosted for others, the campaign, Halo 2 mode, a joined game or a Legacy session. The recorder only reads the game, so a game plays the same with it on or off. Read at start. |
| `delta.hold_back` | `false` | `HALO_DELTA_HOLD_BACK` | Holding Back (a controller's, or F1) about 0.6 s in the menus opens the Delta Guide. While it is on, the menus get Back only once it is let go (a tap), never for a hold, so a hold on the main menu doesn't also ask to quit. Off by default, as the Xbox's Back acts on press. |
| `delta.menu_item` | `false` (Android: `true`) | `HALO_DELTA_MENU_ITEM` | The Delta Guide on the main menu (DELTA before QUIT, in the Chupathingy menus), and under ONLINE GAMES in the Multiplayer menu, each opening it on PARTY. Off by default: the Delta Guide is summoned like an overlay (its key, the Guide button, Back held), and the main menu says so instead, each time the game starts (`delta.hint_shown`). On by default on Android, where a touch screen has no Guide button. The Delta Guide's SETTINGS has SHOW IN MENUS. It takes effect the next time the menus load. |
| `delta.hint_shown` | `0` | `HALO_DELTA_HINT_SHOWN` | How many times the main menu has said how to open the Delta Guide ("Press F3 for the Delta Guide", or a controller's way when one was used last: "Hold Back for the Delta Guide" with `delta.hold_back`, else "Press the Guide button", never on a Mac, where macOS often keeps the Home button; each button named as that controller names it: "Hold Share" and "Press the PS button" on a PlayStation controller, "Hold Minus" and "Press the Home button" on a Nintendo one). It says so the first time the main menu is reached each time the game starts (counted once drawn; opening the Delta Guide takes it away), and never with `delta.menu_item` on. |
| `delta.pause_menu` | `true` | `HALO_DELTA_PAUSE_MENU` | The Delta Guide in the pause menu of a multiplayer game or a network co-op game, after CONTROLS, in all three menu sets. A campaign played on one machine (alone or split screen) has none in its pause menu. |
| `delta.guide_background` | `"auto"` | `HALO_DELTA_GUIDE_BACKGROUND` | What the Delta Guide draws behind its panel: `"plain"`, a dark shade over the game, `"cellwall"`, the Xbox dashboard's cell wall (a mesh inside a slowly turning sphere, as the TeamUIX site draws it) in the theme's colors (the dashboard's own per skin, from Theseus), or `"auto"`, the cell wall with Dashboard Green and the shade with the other themes. The Delta Guide's SETTINGS has BACKGROUND (AUTO, PLAIN, CELLWALL). OpenGL ES 2 builds draw the shade. |
| `delta.confirm_button` | `"bottom"` | `HALO_DELTA_CONFIRM_BUTTON` | The controller button that picks in the Delta Guide: `"bottom"`, the Xbox's A, or `"right"`, as Nintendo's controllers have it, with the bottom one going back. The Guide's prompts show the buttons that way while it is open. Only the Delta Guide: the game's own menus, the HUD and the keyboard's Enter and Escape keep theirs. The Delta Guide's SETTINGS has CONFIRM BUTTON (GUIDE, under CONTROLLER). |
| `delta.rumble` | `false` | `HALO_DELTA_RUMBLE` | A short buzz on the first player's controller when A is pressed in the Delta Guide where it does nothing (no A in the prompt bar). Off by default, as the game's own menus have none. The Delta Guide's SETTINGS has RUMBLE (GUIDE, under CONTROLLER). |
| `delta.notify_in_game` | `false` | `HALO_DELTA_NOTIFY_IN_GAME` | The Delta Guide's notifications (a new invite or friend request) during a game. They always show in the menus. |
| `delta.notify_online` | `false` | `HALO_DELTA_NOTIFY_ONLINE` | A notification in the menus when a friend comes online. Never during a game. |
| `delta.bring_party` | `true` | `HALO_DELTA_BRING_PARTY` | The Delta Guide's BRING PARTY TO MY GAME: when you lead a party, the games you join or host are told to its members, who follow you (each can stay with B). |
| `delta.follow_leader` | `"ask"` | `HALO_DELTA_FOLLOW_LEADER` | When your party's leader goes to a game: `"ask"` gives you a few seconds to stay and then follows, but in a game you stay unless you press join. `"always"` follows when the seconds run out, in a game too. `"never"` doesn't offer it. FOLLOW LEADER in the Delta Guide's PARTY. |
| `debug.party_test` | `""` | `HALO_PARTY_TEST` | Party steps once the menus are up, separated by commas, for tests: `"create"`, `"join:<code>"`, `"invite:<handle>"` or another action. |
| `debug.delta_open` | `false` | `HALO_DELTA_OPEN` | Opens the Delta Guide once the menus or a map are up, for tests and screenshots. |
| `debug.delta_toast` | `""` | `HALO_DELTA_TOAST` | Shows a test notification with this text once the main menu is up. |
| `debug.delta_section` | `""` | `HALO_DELTA_SECTION` | The section `debug.delta_open` opens on, by name (`PARTY`, `CLAN`). Empty: the first. |
| `debug.delta_row` | `-1` | `HALO_DELTA_ROW` | With `debug.delta_open`, chooses this row of the section it opened on once the row is there, for screenshots. |
| `debug.battery` | `""` | `HALO_BATTERY` | A battery for the Delta Guide's card to show, for screenshots: its percent, with `c` after it while charging (`"40"`, `"40c"`). Empty: the real one. The card shows the battery only on one or charging (a laptop or a handheld), from 15% down in the warning color; a desktop shows nothing. |
| `debug.delta_test` | `""` | `HALO_DELTA_TEST` | Buttons pressed in the Delta Guide once `debug.delta_open` opened it, one at a time, separated by `;` (`up`, `down`, `left`, `right`, `a`, `b`, `x`, `y`, `lb`, `rb`, `start`, `back`, `lt`, `rt`), for tests. Debug builds only: a release build (`--release`) ignores it. |
| `debug.chat_test` | `""` | `HALO_CHAT_TEST` | A script of text chat for the tests (`game/chat.c`): `"<seconds>:<what>[:<text>]"` steps separated by `;`, from when this copy is in a game: `all` and `team` say a line, `server` says one as the host's server, `mute` and `unmute` mute a machine as a moderator does (the host), `localmute` mutes one for this copy, `log` and `close` open and close the log, `type` shows a line being typed. |
| `debug.network_test`, `debug.network_test_start`, `debug.network_test_kill`, `debug.network_test_score`, `debug.network_test_shoot`, `debug.network_test_shoot_walls`, `debug.network_test_shoot_flight`, `debug.network_test_shoot_weapon`, `debug.network_test_vehicle`, `debug.network_test_pickup`, `debug.network_test_pickup_weapon`, `debug.network_test_fall`, `debug.network_test_bomb_in_goal`, `debug.network_test_bomb_throw`, `debug.network_test_bomb_keep`, `debug.network_test_mcc_request`, `debug.network_test_team_change`, `debug.network_test_pause`, `debug.network_test_moderate`, `debug.network_test_moderate_time`, `debug.network_test_local_players`, `debug.network_test_split_leave`, `debug.network_test_password`, `debug.network_test_invite_file`, `debug.test_input` | off | `HALO_NETWORK_TEST`, `HALO_NETWORK_TEST_START`, `HALO_NETWORK_TEST_KILL`, `HALO_NETWORK_TEST_SCORE`, `HALO_NETWORK_TEST_SHOOT`, `HALO_NETWORK_TEST_SHOOT_WALLS`, `HALO_NETWORK_TEST_VEHICLE`, `HALO_NETWORK_TEST_PICKUP`, `HALO_NETWORK_TEST_PICKUP_WEAPON`, `HALO_NETWORK_TEST_FALL`, `HALO_NETWORK_TEST_BOMB_IN_GOAL`, `HALO_NETWORK_TEST_BOMB_THROW`, `HALO_NETWORK_TEST_BOMB_KEEP`, `HALO_NETWORK_TEST_MCC_REQUEST`, `HALO_NETWORK_TEST_TEAM_CHANGE`, `HALO_NETWORK_TEST_PAUSE`, `HALO_NETWORK_TEST_MODERATE`, `HALO_NETWORK_TEST_MODERATE_TIME`, `HALO_NETWORK_TEST_LOCAL_PLAYERS`, `HALO_NETWORK_TEST_SPLIT_LEAVE`, `HALO_NETWORK_TEST_PASSWORD`, `HALO_NETWORK_TEST_INVITE_FILE`, `HALO_TEST_INPUT` | Automatic tests of system link (`game/network_test.c`). Refer to `NETCODE.md`. |
| `debug.virtual_gamepads`, `debug.virtual_gamepad_script` | `0`, empty | `HALO_VIRTUAL_GAMEPADS`, `HALO_VIRTUAL_GAMEPAD_SCRIPT` | Desktop: attach this many SDL virtual gamepads (`0` to `4`), which the game takes for gamepads plugged in, and press their buttons from a script of `<seconds> <pad> <what>` entries separated by semicolons: the seconds from when the network lobby first opens, the pad `1` to `4` (`0`: the keyboard, whose `a` is SPACE and `start` Enter), and a button (`a`, `b`, `x`, `y`, `start`, `back`, `up`, `down`, `left`, `right`, `lb`, `rb`, `lt`, `rt`), `walk` (the sticks move from then on) or `still`. For testing split screen without four controllers, for example `"3 2 start; 6 2 a; 8 0 a; 10 1 a; 11 1 a; 14 0 start"` with `debug.network_test = "host:bloodgulch"`. |
| `debug.network_test_cues`, `debug.network_test_cue_players` | none, `1` | `HALO_NETWORK_TEST_CUES`, `HALO_NETWORK_TEST_CUE_PLAYERS` | Console lines a test runs at their seconds, from the first tick that many players are in (`"<second> <line>\|..."`; not on the web). |
| `debug.bot_trace` | `0` | `HALO_BOT_TRACE` | Every this many seconds, each bot's state is written to the log: where it is and where it goes, its path, its target and its weapon. `0`: never. |
| `debug.structure_culling` | `true` (`false` on a console with `HALO_CONSOLE_NO_STRUCTURE_CULLING`) | `HALO_STRUCTURE_CULLING` | Skips the level's surfaces that are off screen or face away. Turn it off to draw them as the original game does, to check whether a missing wall comes from this. Read as each map loads. |
| `debug.touch_targets` | `false` | `HALO_TOUCH_TARGETS` | Outlines the tap targets of the menus (item green, value blue, list slot yellow, legend button red, the band beside the slots of a list orange, keys of the on-screen keyboard white), marks where the last finger went down and the last tap landed for 3 seconds, and logs each tap with the target that it hit (for a value, also where it splits into previous and next): to judge the accuracy of touch. |
| `debug.solo_game` | retired | `HALO_SOLO_GAME` | The older name of `game.start_with_one_player`. An old config.toml that has it still loads: a `true` moves to `game.start_with_one_player` once, and the old line is taken out. `HALO_SOLO_GAME=1` still turns `game.start_with_one_player` on for one run. |
| `debug.log_addresses` | `false` | `HALO_LOG_ADDRESSES=1` sets `true` | `true`: other machines' internet addresses are written whole in `debug.txt` and the console, for debugging your own network. `false`: a public address is written as a tag (`addr#3f2a9c`) that matches up only within one run; local network addresses are always whole. Do not post a `debug.txt` written with this on. |
| `controls.guide`, `controls.guide_button`, `guide.*`, `debug.guide_*` | retired | `HALO_KEY_GUIDE`, `HALO_GUIDE_*` | The names of the Delta Guide's settings until 0.9.1. An old config.toml that has them still loads: each value a player chose moves to its new name (`controls.delta`, `controls.delta_button`, `delta.*`, `debug.delta_*`) once, the old lines and the empty `[guide]` section are taken out, and nothing is asked. The old environment variables still work when the new one isn't set. |
| `debug.network_latency`, `debug.network_loss`, `debug.network_corrupt`, `debug.network_corrupt_stream`, `debug.network_corrupt_after` | `0` | `HALO_NETWORK_LATENCY`, `HALO_NETWORK_LOSS`, `HALO_NETWORK_CORRUPT`, `HALO_NETWORK_CORRUPT_STREAM`, `HALO_NETWORK_CORRUPT_AFTER` | The game holds all the data that it receives for this number of milliseconds, ignores this percentage of the datagrams, and damages this percentage of the datagrams it receives, and this percentage of its reads of streams, at random (bytes changed, cut short, stretched or replaced), from this many seconds after the start. Use the first two to test the netcode as on the internet, and the others to test that nothing another machine sends can crash the game (a damaged stream is closed, so a little goes a long way; a host's messages to its own client are damaged too, so start damaging once the game has started). |
| `debug.riding_damage_speed`, `debug.riding_teleport_step`, `debug.riding_moved_alone`, `debug.riding_transition_leash`, `debug.riding_look_carry`, `debug.riding_air_grip` | `0`, `4`, `0.25`, `0.25`, `true`, `0.045` | `HALO_RIDING_DAMAGE_SPEED`, `HALO_RIDING_TELEPORT_STEP`, `HALO_RIDING_MOVED_ALONE`, `HALO_RIDING_TRANSITION_LEASH`, `HALO_RIDING_LOOK_CARRY`, `HALO_RIDING_AIR_GRIP` | Calibration of `network.vehicle_riding`: the closing speed in world units a tick above which a vehicle still hurts a player who just left it (`0`: twice the player's run and jump speed); the move in one vehicle update taken for a teleport, whose riders are put in the air from the vehicle with their motion kept; how far a rider may have been moved by something else before it is put in the air the same way; the host-only position allowance in world units during takeoff and landing disagreement, never a velocity allowance or an extension of accumulated movement (non-finite or negative: `0`); whether the vehicle turns the rider's view; how much, each tick, the motion of a player in the air over the vehicle they left may change to follow its turns and its speed back up to the speed they jumped with (inside a vehicle that encloses them, any speeding up), in world units a tick (`0`: none); a slowing vehicle is followed at once, so it never carries them ahead of it, and on an open deck one that speeds up leaves them behind. The riding tunables stay settings because they may still be tuned. A negative or non-finite damage speed, teleport step or moved-alone distance falls back to `0`, `4` or `0.25`, respectively. Taken when a map or a saved game loads; in a network game a client uses the host's values, all but the transition leash, once the host has sent them. |
| `debug.riding_enclosure_grace_ticks` | `4` | `HALO_RIDING_ENCLOSURE_GRACE_TICKS` | Calibration of `network.vehicle_riding`: how many player ticks in a row a player standing inside an enclosed vehicle (a ceiling within a jump and the vehicle's own floor under them) may miss that test while sliding about before the vehicle counts as open again, `0` to `30`; a fraction is cut off, a value that is not a number is `4`. Taken when a map or a saved game loads; in a network game a client uses the host's value. |
| `debug.voice_test` | `false` | `HALO_VOICE_TEST` | Automatic tests of voice chat: a tone replaces the microphone, and each voice that the game hears is written to the log once each second. |
| `debug.presence_detail` | `false` | `HALO_PRESENCE_DETAIL` | Your Delta friends see a little more of what you're doing in Halo 2 (the campaign's difficulty, or whether a playlist's game is under way), for testing. Off, they see what they always did. |
| `debug.show_all_games` | `false` | `HALO_SHOW_ALL_GAMES` | Online Games and the Server Browser list every game, including those this build can't join (newer or older network versions, GOAT H1 games closed to other builds), marked by version, for tests. Off, they list only games you can join. |
| `debug.telnet_console`, `debug.telnet_console_port` | `false`, `2323` | `HALO_TELNET_CONSOLE`, `HALO_TELNET_CONSOLE_PORT` | The game listens on 127.0.0.1, on this port, for a script console (connect with telnet). The console has no password, so only this computer can reach it. |
| `debug.profile_record`, `debug.profile_record_when`, `debug.profile_memory` | `false`, `"start"`, `256` | `HALO_PROFILE_RECORD`, `HALO_PROFILE_RECORD_WHEN`, `HALO_PROFILE_MEMORY` | Profiling builds only (`configure.py --profile`). Record without a command; `"start"` records from the first frame until the first map change, `"game"` records each game outside the main menu. Memory is 4Ã¢â‚¬â€œ1024 MB. Numbered `profile_<stamp>_<role>.part<n>.json` files remain in `profiles/` after recording. Refer to "Profiling builds" in the main README. |
| `display.screen_width`, `display.round_screen`, `input.touch_controls`, `input.touch_aim_assist`, `debug.sample_seconds`, `debug.memory_watch` | `0`, `"auto"`, `"on"`, `true`, `0.0`, `true` | `HALO_SCREEN_WIDTH`, `HALO_ROUND_SCREEN`, `HALO_TOUCH_CONTROLS`, `HALO_TOUCH_AIM_ASSIST`, `HALO_SAMPLE`, (none) | Android only: refer to [port/android/README.md](../android/README.md#settings). |


With Mesa drivers, the game sends its GL calls through the GL thread of
Mesa. To stop this, set the environment variable `mesa_glthread=false`.

### Tuning

The `[tuning]` section (`config_tuning_apply` in `port_config.c`) holds the
performance knobs that change only what is drawn, never the simulation, so
a game plays the same on every machine whatever they say. Every default is
the build's own, which is the retail game on the desktop and the original
Xbox; the Xbox 360, Wii U and Switch already start with their own light and
particle caps.

The knobs are the settings themselves. `display.preset`'s Performance does
not copy them into `[tuning]`: it changes what an unset knob means, so
`display.particle_limit` and the others keep working as before and stay the
one place each value lives. A knob given by `config.toml` (as a value, not
commented out) or by its environment variable keeps that value; the others
take the preset's, or their default. A preset never raises a limit above
the build's own default (the Xbox 360's 1024 particles stay 1024 in
`"performance"`). Writing a knob from the menus makes it the player's;
setting it back to its default (Defaults, `config_reset`) makes it follow
the preset again.

Each knob is checked: a number out of its range is held in it (the light
limits 0 to the renderer's most, `display.particle_limit` 0 to the particle
pool, `tuning.texture_cache` 19 to 512 MB before the console's own limit),
and a word that is none of a knob's is its default, each said once in the
log. Nothing in it can stop the game from starting.

The log lines, short and the same on every build, so they can be searched:

    tuning: at=boot preset=performance lights=8(preset) specular=2(preset) particles=512(hand) ... present=vblank
    tuning: differs from the defaults: preset=performance lights=8(preset) specular=2(preset) particles=512(hand) ...
    tuning: change particles=4096->512(hand)
    tuning: at=map preset=performance lights=8(preset) ...
    tuning: did lights=-2.1 shine=-1.0 sprites=-35.2 shadows=-3.0 passes=-shine,-reflections (a frame, over 300 frames)

A value is followed by where it came from when that is not the default:
`(preset)`, `(hand)`, `(clamped)` or `(invalid)`. `at=map` is written at each
map's start (`game_initialize_for_new_map`). `did` is written every 300
frames while a knob or limit leaves something out (`render_tuning_count`
in `source/render/render.c`, counted where each is left out): a frame's
average of the dynamic lights let go (`lights`) and lit without their shine
(`shine`), the particles let go or not made (`particles`), the loose
particles' sprites thinned (`sprites`), the shadows (`shadows`, those the
Xbox's 30 pixels would have cast) and objects (`objects`) left out, and the
passes `tuning.effects` left out (`passes`), with `a network game` when the
holds below apply. A crash report's JSON has the
log's last line as `"tuning"` (from `preset=`), and Send my logs sends it
as a `tuning` field and in its note. The dedicated server has no knobs and
writes none of these lines.

Fairness: in a network game `display.particle_limit` is held at the Xbox's
1024 or more (`source/effects/particles.c`), since smoke and dust hide
players, and the log says so once (`tuning: display.particle_limit 512 held
at 1024 in a network game`). The light limits only choose which lights
light the level; every light still lights the players near it.

The drawing knobs (`render_tuning` in `source/render/render.c`, read again
when the settings change) are held the same way in a network game:
`tuning.particle_thinning` only thins past the Xbox's 1024 loose particles
in view and never a particle system's mist, steam or smoke;
`tuning.effects` always draws the detail objects, weather, contrails and
lens flares; and `tuning.object_cull_pixels` leaves out only items lying
around, never a player, vehicle, projectile or anything that could be
cover. The decals, the shine and reflections that `tuning.effects` leaves
out and `tuning.shadow_pixels` are not held: they are cosmetic, local
and never sent. Each holding is said once a value (`tuning: effects=minimal draws
the grass, weather, contrails and lens flares in a network game`). A
determinism replay (`debug.determinism`) counts as a local game for them,
so `tools/test_determinism.py --tuning-most` and `tools/bench.py` see all
they do. They leave out only sprites and passes, after the game's own
bookkeeping for them, so the simulation is the same: `--tuning-most`
replays a retail recording with every knob at its most and checks every
tick's hashes.

The ideas for these four come from Bruno Santana's modified build of Lord
BirchWood's Vita port. The code here is our own.

Not knobs yet: explosion particles, decal draw distance and
tire tracks. Each needs engine work, sized first by testers'
`console.perf_log` lines.

## MCC maps

Halo 1 MCC packages use a separate `mcc_maps` folder and MCC-owned readers,
conversion, rendering and script adapters. On desktop, **Steam Discovery** finds
installed Workshop packages. Android and browsers can import local packages.
**Campaign Missions** uses a campaign's authored mission order. In co-op the host
advances the campaign. Both settings are on by default and respect saved choices.
See [MCC maps](../../docs/mcc_maps.md) for supported formats, resources and limits,
[MCC previews](../../docs/reading/mcc_level_previews.md) for menu discovery, and
[browser imports](../../docs/reading/browser_imports.md) for browser storage.

The 32-bit and the 64-bit builds play MCC maps alike (the 64-bit builds since
2026-11-12: their tag addresses are Xbox addresses, refer to "Current
boundaries" in [MCC maps](../../docs/mcc_maps.md)). To check a build on
local packages, `python tools/mcc_native_smoke.py --executable <halo.exe>
--data-root <folder with maps/ui.map and mcc_maps/> --output <folder>
<package>/<level>` loads each level with a hidden window and runs a console
command after 150 ticks.

A Steam Workshop map shows its publisher: the Steam name of the account that
published the item, who may not be the map's original maker.

- The lobby: "Publisher:" and the name under the map's name, cut short with
  "..." to stay one line. A player still downloading the map sees it too, and
  so does the lobby of a game under way before joining it, when this machine
  has the map.
- The MCC map lists (multiplayer and campaign): "Publisher" and the name under
  the map's description, which is cut short above them, and under a Workshop
  item's folder. A collection's folder holds several makers' maps and shows
  none.

Steam is asked once a run, without signing in, so the name shows a moment
after the map is shown, and not at all offline or in the web build (Steam
does not answer a web page's requests).

All map families use network version 46 (camera mode 32745), OpenCE
1.1.0's. Games announce 45 by default (OpenCE's own hosts say 44), so
players on versions 43 to 46 can join, and clients of 46 join with 46's
features (the roster preview before joining, the lobby status). MCC maps
require at least 44: refer to "Versions" in `NETCODE.md` and
`network.advertise_version`. MCC content identity, sharing
consent and load-progress checks remain separate from the existing Xbox/CE paths;
see [the network agreement](NETCODE.md#opence-network-agreement).

## Updates

The builds from GitHub Actions (refer to [docs/install.md](../../docs/install.md#download))
can update themselves. At start-up, the game asks GitHub for the latest
release of the repository it was built in (a fork's builds, the fork's:
`HALO_UPDATE_REPOSITORY`, from `tools/ci_build.py`). The game does not wait for the answer. If the latest release is not
newer, the game does nothing.

If the latest release is newer, the game asks: "Do you want to update?"

- Select "Yes" to update. The game downloads the release for this platform,
  replaces its files and starts the new version. The old files get the
  extension `.old`. The new version deletes them. If the connection breaks
  off or stalls, the game tries that download again by itself, up to four
  times, 2, 4 and 8 seconds apart, before it says that the update failed.
- Select "No" to continue. The game asks again at the next start.
- Select "Do not ask again", then "Yes", to stop the questions. The game
  writes `auto = false` in the `[update]` section of `config.toml`. To get
  the questions again, set `auto = true`.

This fork's release versions end in the release's run number,
`<version>-fs.<run>` (for example `0.9.2c-fs.00439`). The fork's builds from
0.9.1-fs.00240 to 0.9.2c-fs.00439 could not read those versions, so they
never asked to update. If you have one of them, download and install a
release after 0.9.2c-fs.00439 yourself once. From then on, the game asks again.

### Update channels

`update.channel` picks the builds the game updates to: `"release"` (the
default), `"testing"` or `"nightly"`. The test builds and the nightlies look
for updates too, and start on their own channel.

- Release reads the latest release, as above.
- Testing also reads the testing channel's list,
  `releases/download/testing/updates.json`, on the fixed `testing`
  pre-release. The list names the newest test build's files on its own
  pre-release (`v0.9.1-testing`).
- Nightly also reads the nightly channel's list,
  `releases/download/nightly/updates.json`.

The game offers the newest of these, and never a build older than the one it
runs. Versions are in this order: by their numbers, then the hotfix letter,
then a release before all test builds and nightlies of its version. The test
builds and the nightlies are `<version>-testing.<serial>` and
`<version>-nightly.<serial>`. The serial is the time the build was made
(`202611101530`, UTC). They are in the order they were built, whatever their
channel:

    0.9.0d < 0.9.1-nightly.202611100400 < 0.9.1-testing.202611101200
           < 0.9.1-nightly.202611110400 < 0.9.1 < 0.9.2-testing.202611200900

So after a test build, a player who goes back to Release keeps it until the
next release newer than it.

A channel's list has `"channel": "testing"` or `"nightly"`, and its version
must be that channel's. It is signed like a release's (`updates.json.sig`),
by the prerelease key (`src/update_prerelease_key.h`) or a release key. The
prerelease key is trusted for the testing and nightly lists only, never for a
release's list or zip. A release's list says `"channel": "release"` from
0.9.1 on; the builds before it skip that field. Android checks a channel's
list only on Android 13 or later (Ed25519); before that it offers releases
only.

The 32-bit Windows build on 64-bit Windows also offers the 64-bit build,
once. The 32-bit graphics drivers crash much more often. "Yes" installs the
64-bit build of the new version, or of the version you have, and your saves
and settings stay. "Keep 32-bit" writes `offer_64bit = false` in the
`[update]` section of `config.toml`, and the game doesn't ask again.

Under gamescope (the Game Mode of the Steam Deck), the game does not ask,
because a system dialog stops the game there. The main menu's version line
says the new version is out, and the log has it. To update, pick INSTALL
UPDATE in Settings > Network Setup > Updates (it shows up once a new version is
found), or UPDATE on the setup screen's UPDATES tab. Both show the download
and any error on the page itself, with no window or dialog, so they work in
Game Mode too.

An update that finishes downloading during a game waits: the files are put
in place and the game restarts only once you are back at the main menu (a
host's game would otherwise end for everyone). The page and the version line
say so meanwhile.

After an update, the game restarts as the same process (on Linux it
`execve`s the new version, with the same arguments, as it exits), so Steam
and gamescope keep the game's window. If the game dies before that, a small
watcher process it left behind starts the new version instead. An AppImage is replaced by the new one under its own name and
mode, and the old one waits as `<name>.old` until the new version starts. If
the new version can't be started (its folder is mounted `noexec`, say), the
game says so on the page and keeps running.

A packaged install (a package manager's, such as the AUR's
`chupathingy-bin`) never updates itself. A package turns it on with a file
named `packaged` next to the executable, `HALO_PACKAGED=1` in the
environment, or a build made with `configure.py --packaged`. Then
`update.auto` is off and stays off, and a newer release only puts "update
Chupathingy with your package manager" on the main menu's version line and in
the log (`auto = false` in `config.toml`, or `HALO_UPDATE_AUTO=false`, stops
that look too). On Linux, the maps, `config.toml` and the logs go in the save
root's usual place, `~/.local/share/chupathingyce`, as an AppImage's do. So do
those of a game in any folder it cannot write, unless that folder has its own
`assets_halo/maps` or `config.toml`.

The game downloads through HTTPS. It examines the certificate of the server
against the certificate authorities of the system: on Linux, the bundle of
the distribution (`src/posix_update.c`, with Mbed TLS); on Windows, the
certificate store of Windows (WinHTTP). The folder of the executable must
let the game write to it.

On Linux, the downloads of the updater and of the map archives use Mbed TLS
in turn with the game list's requests. They hold the lock of the requests
only while they use Mbed TLS: while a download waits for the server, the
game list can make its requests. Mbed TLS itself is built with its own locks
(`MBEDTLS_THREADING_C`, `tools/linux_build.py`), because the DTLS of
internet play with browsers (`src/posix_dtls.c`) uses it on the thread of
the game at the same time, and does not wait for the requests.

The game installs only files that the release key signed. First, it reads
the list of update files of the release (`updates.json`) and examines the
signature of the list (`updates.json.sig`). Then it downloads the file that
the list gives for this platform and examines its size and SHA-256 against
the list. A release from before version 0.8.0 has no list. For such a
release, the game examines the signature of the zip (`<zip>.sig`).

This fork's builds (Fractum Halo, FractumSeraph/OpenCE) look for updates in
the fork's releases, which the fork's own release key signs (the release job
of `.github/workflows/build.yml`, with the `UPDATE_SIGNING_KEY` secret; its
public half and its recovery key's are in `update_key.h` and
`UpdateManifest.java` beside ChupathingyCE's). A fork build from before
2026-10-16 knows only ChupathingyCE's key, so it cannot install the fork's
releases: install a newer one by hand once.

The AppImage (`chupathingyce-linux64-release.AppImage`) updates as one
file. The game downloads the new AppImage that the signed list names, checks
its size and SHA-256, and puts it in place of the AppImage it runs from,
with the same file name, so a renamed AppImage or a menu shortcut to it keeps
working. The old AppImage is kept as `<name>.old` until the next start. The
folder of the AppImage must let the game write to it. A release without a
list, or with no AppImage in its list, is not installed over an AppImage:
the game says to download the new AppImage instead. A packaged AppImage
(`HALO_PACKAGED=1`) never updates itself. (This fork's releases have no
AppImage yet: its Linux builds are the zips.)

The macOS application does not replace itself yet. When a newer release is
out, it offers the release page, where you download the new application.

Builds that you make yourself have no build number. They do not look for
updates.

## Frame rate

The game calculates its world at 30 Hz, as on the Xbox. On the Xbox, the
game showed one frame for each calculation (tick). This port shows one frame
for each refresh of the display, for example at 60, 120 or 240 Hz.

Each frame shows the world between the last two ticks
(`game/render_interpolation.c`):

- After each tick, the game keeps the camera, the position of each part of
  each object, and the first-person weapon.
- Each frame mixes the last two ticks. The mix agrees with the time since
  the last tick.
- Rotations use quaternions. Positions and scales are linear.
- A teleport, a respawn or a cut of the camera does not mix. It jumps.
- An object whose pose changes at once (an actor waking, a model swapped:
  a part of it moving further in a tick than any limb does) is not mixed
  either. A part moving steadily, however fast (it moves about as far, and
  the same way, as it did the tick before), is mixed: a30's lifepod sheds its
  airbrakes as it falls, and the whole pod, with the camera that follows it,
  had stepped once a tick.
- A cut the scripts make (a cinematic's camera set to another point at
  once, a timed move finished immediately, an animated camera started,
  the scripted camera turned on or off)
  starts a new shot: for that tick the camera and every object are drawn as
  the tick left them, as the Xbox drew them. Mixed, the camera swept from
  one shot to the next when they were too close to tell for a cut (the
  Captain's bridge in a10's opening), and what the script moved for the new
  shot slid there (Sergeant Johnson's next walk).
- The first-person weapon's animations the game starts without blending
  into them (a melee, the weapon readied or overheated) are not mixed into
  either: the pose cuts, as on the Xbox. Mixed, the shotgun's melee swept
  the gun and the arm across the view.
- After a long frame (several ticks in one frame), the camera mixes the
  last tick only, as the objects do.
- In cinematics, a camera that moves with an object (the lifepod in a30,
  a Pelican) moves with the object as it is drawn.
- In a network game, the beam of another player's flashlight follows their
  aim a little behind (two thirds of the way in a tick). Their input comes
  a tick late now and then, so their unit stops for a tick and turns twice
  as far in the next. The beam on the walls showed each of those as a jump.
- In a first-person vehicle seat, the part of the view that the vehicle
  moves (the limits and the leveling of the seat) mixes with the vehicle.
  Only your own turn mixes by the times of the frames. Thus the view is
  smooth at all frame rates, also at rates that do not divide a tick
  (144, 165, uncapped).

Thus the frames are one tick (33 ms) after the calculation. The calculation
does not change.

The direction of the view is an exception. The game reads the mouse and the
sticks in each frame. In first person, on foot, each frame points the view
where the player aims at that time (`display.direct_camera`). Thus the view
turns in the frame that the mouse moves. In a vehicle and in cinematics, the
view mixes as the other things do. Your flashlight turns with the view too
when no weapon in your hands carries it (empty-handed, or holding the flag
or the oddball): it hangs on your unit's head, which is drawn a tick behind. On Android, the view mixes as before.

To get 30 frames each second, the game's own, set FRAME RATE to 30 (Xbox) (`display.max_fps = 30`).

When the GPU is slower than the game, the frames come at the GPU's pace,
evenly: each frame waits until the GPU has finished the frame three before
it (`display.frames_in_flight`). Without the wait, a driver queues frames up
to its own limit and then stops for several at once: on Intel graphics on
Windows, measured on a large Custom Edition map, a frame of 50 to 60 ms
every sixth frame, which looks like 15 frames each second where the mean
is 80. With the wait the same machine drew 108 to 142 frames each second,
with one frame of more than 33 ms in a minute instead of about 300.

To see the frame rate:

1. Push \` to open the developer console.
2. Enter `display_framerate true`.

Or set `display.show_fps` (Video Setup > Graphics' SHOW FRAMES, which on Android is
where the console is not at hand), which turns on the same counter.

In the game of another host, the console runs only the commands that change
nothing of the game (such as `display_framerate`), and the game puts back
cheats, the game speed and the settings of the drawing that show more of
the world (such as `rasterizer_wireframe`). Refer to `NETCODE.md`.

The frame rate shows at the bottom right of the screen. It is the mean over
half a second. With the `bgfx` renderer, the GPU memory the game uses shows under
it (`VRAM`), and debug.txt gets each map's most when the next map loads.

## Field of view

Video Setup's VIEW list (ChupathingyCE's) sets the field of view:

- FIELD OF VIEW (`display.field_of_view`): the first-person view's width
  in degrees, 50 to 120; the Xbox's is 70. A scope's zoom levels widen or
  narrow with it, so a scope magnifies as much as before.
- VEHICLE FOV (`display.vehicle_field_of_view`): the view in a vehicle's
  seat, first or third person. SAME (`0`) keeps the view as before. Getting
  in or out eases between the two over half a second.
- VIEWMODEL FOV (`display.viewmodel_field_of_view`): how wide the weapon
  and arms are drawn, 50 to 120. SAME (`0`) follows the view.
- RETICLE FOLLOWS FOV (`display.reticle_scales_with_fov`): the reticle is
  sized to the view, so that it still covers the weapon's spread; times
  RETICLE SIZE (`display.reticle_scale`, Interface).

`display.viewmodel_visible` hides the weapon (its firing, sounds and lights
go on). This fork had OpenCE's `display.fov` and `display.viewmodel_fov`
before 2026-11-17; they are no longer read (`game/view_fov.c` keeps the
weapon's visibility).

FIRST-PERSON LEGS (`display.first_person_legs`, ChupathingyCE's since
2026-12-30; this fork had OpenCE's before, under the same name) draws your
own legs and lower torso below the view, posed as everyone else sees them.
Hit boxes, markers and everything the game does with the body are
unchanged.

Only this machine's view changes. Nothing the machines send each other
changes, so players with different settings play together.

## System link

The Xbox game lets 16 players on 4 machines play a system link game. This
port lets up to 128 players on up to 128 machines play. Each machine can
have up to 4 players (split screen).

- `include/halo_port_limits.h` sets the limits.
- `include/halo_port_capacity.h` sets the memory for the limits. The game
  state is 16 MB at `0x81A00000` (3.3 MB on the Xbox). The pools of objects,
  effects, particles, contrails, lights and sounds are also larger.

Obey these rules:

- All the machines in a game must use a build with the same limits.
- The port uses protocol version 2. It does not see the Xbox game or older
  builds of the port. They do not see the port.

These are the differences from the Xbox:

- The host waits up to 60 seconds (15 seconds on the Xbox) for the other
  machines to load the map.
- If a machine does not read the messages of the host for two seconds, the
  host removes it from the game.
- The saved games contain all the game state. Thus a saved game is 16 MB.
  Saved games from older builds of the port do not operate.
- In campaign and in games of up to 16 players, the game removes garbage
  (bodies, dropped weapons) as on the Xbox. In larger games, it keeps more
  garbage, in proportion to the players.
- The lobby shows the local machine and the first three remote machines.
  The other machines are also in the game.
- In free-for-all games, each player is a team.

Linux, Windows and Android machines can play in the same game. Each machine
simulates the players from the same inputs, and the host does not correct
all of the game. Thus each machine must calculate the same floating-point
results, and all the ports:

- Compile without fused multiply-add (`-ffp-contract=off`).
- Use the math functions of musl (`port/include/halo_math.h`,
  `port/third_party/musl-math`), not the math functions of the system.

### Play on one computer

More than one copy of the game can play on one computer. Each copy must
have a different loopback address. A copy with an address gets no
broadcasts. Thus each copy must send its broadcasts to the other copies.

For a host and two clients, enter these commands in three terminals:

```sh
HALO_NET_ADDRESS=127.0.0.200 HALO_NET_BROADCAST=127.0.0.201,127.0.0.202 build/linux/halo
HALO_NET_ADDRESS=127.0.0.201 HALO_NET_BROADCAST=127.0.0.200 build/linux/halo
HALO_NET_ADDRESS=127.0.0.202 HALO_NET_BROADCAST=127.0.0.200 build/linux/halo
```

Do not give 127.0.0.1 to a copy. Each copy gets to its own address through
127.0.0.1. Linux and Windows send all of 127.0.0.0/8 to the loopback
interface.

### Test with many machines

`tools/system_link_bots.py` adds simple machines to a game. Each machine has
one player. The machines obey the system link protocol, but they do not
calculate the game or move their players.

1. Start a game on the host.
2. Enter `python tools/system_link_bots.py --host 127.0.0.200 --machines 127 --start`.

Each machine uses its own loopback address, from 127.0.0.2. The option
`--start` starts the game when all the machines are in the lobby. If the
host has no `network.address`, do not give `--host`.

## Internet play

Machines with an invite link can play system link on the internet. This
project has no server.

When a copy of the game starts to host a system link game, it makes an
invite link: `halo://join/<64 hexadecimal digits>`. What the game copies
(INVITE LINK, `network.copy_to_clipboard`) is the site's join page for it,
`https://chupathingy.org/join/<digits>`, since Discord and chat programs
make no link of `halo://`; the page's button opens the `halo://` link. The
game reads both forms wherever it reads an invite. In the same way, the Delta Guide's
COPY PARTY LINK copies `https://stats.chupathingy.org/party/<CODE>`, whose
page opens `halo://party/<CODE>`. The game writes the link
to the standard error. With `network.copy_to_clipboard` set to `true`, it
also puts the link on the clipboard. The game reads the clipboard only when you paste (PASTE
LINK, Ctrl+V), or when `network.join_from_clipboard` is `"ask"` or
`"always"`. The links of older
versions of the game (44 digits) do not operate. The game writes a message
when it gets one.

The site's Play page opens `halo://find/<playlist>` (the playlist's ID as
`/v1/match` lists it: 1 to 32 of `a-z`, `0-9` and `_`). The game opens
FIND GAME once its menus are up, with that playlist chosen, and searches
only when you press A.

To join a game, do one of these steps:

- Open the link. The game is the handler of `halo://` links: at start it
  registers itself (on Windows, `HKEY_CURRENT_USER\Software\Classes\halo`;
  on Linux and FreeBSD, `chupathingy-links.desktop` in the user's
  applications folder, made the default with `xdg-mime`; on macOS, the
  bundle's `Info.plist`). It never replaces another program's handler; the
  log says when it leaves one (`src/link_register.h`). If the game already
  operates, the new copy gives the link (an invite, a party's
  `halo://party/` link, or a `halo://find/` link) to it and stops. A key in a
  file that only the user can read (`halo-ce-universal.key` in
  `$XDG_RUNTIME_DIR`, else `~/.halo-ce-universal.key`; on Windows in
  `%LOCALAPPDATA%`) encrypts the link, so the programs of other users cannot
  read it.
- Copy the link and select PASTE LINK in Join Game's Direct Link. With
  `network.join_from_clipboard` set to `"ask"` or `"always"`, going to the
  game after copying the link is enough.
- Enter `halo <link>`.
- Accept a Discord invite. Refer to "Discord".

The game also takes the address of the web build's page with an invite
(`https://halocombatevolved.com/?join=<64 digits>`), as a link.

A link that you open goes straight in. This is true of the first step and
of a Discord invite. When the main menu is up, Online Games opens. It
connects to the host and joins its game, as a game picked there does. If
the link started the game, this happens after the start.

A link that you open while you play a game works as before, and so does a
pasted link. When the machines connect, the game of the host shows in
Multiplayer, System Link. Join the game as on a local network. System link
on a local network does not need an invite.

### Browsers

The web build ([port/web/README.md](../web/README.md)) plays internet games
with the Linux, Windows and Android builds: it hosts and joins by invite, and
the server browser lists its public games and theirs. A browser has no UDP
socket, only WebRTC, so a native build takes a browser's WebRTC on the port
of its tunnel (`network.tunnel_port`), as little of it as one data channel
needs (`src/p2p_webrtc.c`):

- ICE: the native build is an ICE-lite agent. It answers the checks of the
  browser, and the browser chooses the path. The credentials come from the
  secret of the session, which both machines have. Until the browser
  connects, the native build sends STUN indications to the addresses of the
  browser, which open its NAT to the checks of the browser.
- DTLS 1.2 (`src/posix_dtls.c`, Mbed TLS: `port/third_party/mbedtls`): the
  native build is the server, with a certificate that it makes when it
  starts (ECDSA P-256). Each machine sends the SHA-256 of its certificate in
  its signalling messages, which the token seals and the proof of the
  session authenticates; the other machine accepts only that certificate.
- SCTP, over DTLS: the browser opens the association, and one data channel,
  agreed before (unordered, without retransmissions), carries the packets of
  the tunnel. They are sealed as on UDP, and KCP makes the streams reliable
  as on UDP. A packet that is lost stays lost. The native build gives up its
  own lost packets after 300 ms (FORWARD-TSN), and the lost packets of the
  browser after 200 ms if the browser has not given them up first: the SCTP
  of Chromium and Firefox (dcsctp) can stop doing so on a path that loses
  packets, Firefox's before Firefox 158 in particular when the first packet
  of the connection is lost, and the connection would then stop.
  When a connection does not flow (the native build gives up a packet of
  the browser for it, or the browser acknowledges nothing), the log says
  so once, with the state of SCTP.

Two browsers connect to each other with their own WebRTC. There is no relay:
as between native builds, two networks that do not let a direct connection
through (some company and school networks block WebRTC) cannot play
together.

### Text chat

Network games have a text chat, as the PC version had. Press T
(`controls.chat`) to type a line to all the players, or Y
(`controls.team_chat`) to type one to your team (in a game without teams,
to all the players). While you type, Tab changes who the line is to, in
turn: all the players, your team, or your vehicle (the players riding in
the vehicle you ride in, whatever the map's vehicles are, Custom Edition
maps' too; on foot, only you see it). Enter sends the line, Escape cancels
it. While you type, your player does not move.

With a controller, D-pad Up opens an on-screen keyboard at the bottom right
(on Android, at the bottom in the middle) for a line to all the players:
the left stick (or D-pad Left and Right) moves between the keys, A types
the key, X deletes, Y switches capitals, D-pad Up and Down change who the
line is to (all the players, your team, your vehicle), Start sends the
line, and B closes the keyboard (the button that closed it does nothing in
the game until you let it go). Its last row has Aa (capitals), #+= (the
symbols), space, DEL and SEND. In a browser on a phone or tablet, the touch
controls' Chat button opens it, a tap on a key types it, and a tap anywhere
else closes it: the touch controls hide while it is up. On Android, the
touch controls' Chat button brings up Android's own keyboard instead: Enter
sends the line, and back or a tap above the keyboard cancels it (the touch
controls hide while it is up too). While either keyboard is up the
controller and the touch controls move nothing in the game. The face buttons are the same places on
other controllers (on a PlayStation controller: Cross types, Square
deletes, Triangle switches capitals, Circle closes).

The lines show above the motion sensor, in a column a little over half the
screen wide: a long line wraps onto the next rows, and the line you type
shows its end when it is wider. The player's name is in the colour of
their team (blue in a game without teams), the text in a pale blue, and the
host's notices in a pale gold; WHITE in OPENCE CHAT COLORS in Settings >
Online > CHAT (`display.chat_style`) draws them all white, as
Custom Edition does. A line to the
team says "(team)" after the name, one to the vehicle "(vehicle)". The
lines go after ten seconds; while you type, the last six rows show. Where
the touch controls are (Android, and a browser whose touch controls you
use), the lines go at the top left, the newest highest. They move under
the kill feed, pickups and lap count when these share the corner. If space
is tight, the newest message shows its first rows until the feed clears.
In split screen,
each player's view shows the lines that player hears, and the first player
types. No line shows, and none can be typed, in a menu, in a cinematic or
while the HUD is hidden; opening a menu ends the line being typed. In
network co-op only a menu hides the chat: the players can talk through the
cinematics (above the letterbox's bars) and while a level's scripts hide
the HUD; in split screen, the one view a cinematic shows has the line any
of its players types. The touch controls hide in a cinematic, so their Chat button opens
nothing then; a keyboard's or a controller's does. A new
game starts with no lines. The players can also chat at the carnage report
after a round (OpenCE 1.1.0's; its hosts and this fork's take the lines
there). A line holds up to 63 bytes of UTF-8, or 21
three-byte Chinese characters. The game leaves `|` and control characters
out of typed text. `debug.txt` gets every line. Hosts send older players
ASCII, using short emoticons for common emoji and a question mark for
other non-ASCII characters. When the host only supports ASCII, the sender
sees a notice and everyone gets the ASCII version. Commands starting with
`!` must use ASCII on these hosts.

In a game in progress the host announces when another player finishes
loading or leaves, including after a disconnect. Players already present
at the start of a round enter together without join notices. With chat
hidden, joins are silent and departures use the usual HUD quit message.
Important host notices, such as the message of the day, still appear in red.

Streamer mode (refer to "Streamer mode") hides offensive words in the
chat's lines and players' names as it does in all the text the game draws:
only on your screen, never in what is sent, and never in the line you are
typing.

The host sends each line on: a player of an older build does not see the
lines and cannot send them. The host takes 5 lines at once from a machine,
then one each 1.5 seconds; a machine that joins starts afresh.

OPENCE CHAT in Settings > Online > CHAT (`display.text_chat`)
can HIDE the chat entirely, for purists and streamers: no lines show, and
its keys open nothing.

The host chooses the text chat for its games with TEXT CHAT in Server
Setup > Teamplay Options (in co-op, Voice and Voting; `network.text_chat`):
ON (the default: a line with a link, such as `discord.gg/...`,
`example.com`, `www.`, an address, or `example [dot] com`, is refused),
WITH LINKS, or OFF. A domain that is a word as well (`.me`, `.to`, `.is`)
counts only with a path after it (`youtu.be/...`), so that `go.to` and
`he.is` are not refused. Every game has the chat as its host chose: a
public internet game a player hosts (listed in the server browser), a
private game joined by its invite, a LAN game, and a dedicated server's
(whose operator sets `network.text_chat`, on by default, live with `sv_set`).
Players on a build older than this one have no text chat in a public game a
player hosts: their game takes no line from that host and sends none.
Pressing T where the chat is off says so, and a refused line tells its
sender why.

On the scoreboard (right-click, then click the player), Mute voice and chat
mutes a player for you alone: you no longer see their lines or hear their
voice, and nobody else is told. The host's scoreboard also has Mute for
everyone: no machine sees the player's lines or hears their voice for 20
minutes, or until the host picks Unmute for everyone, and all the players
see "Milenko muted for 20 minutes". The mute holds in the lobby too. A
machine's voice is one: muting one of two players in split screen mutes
the other's voice too.

The host can also mute a player from the chat: type `/mute <player>
<minutes>`, as `/mute Milenko 5` (20 minutes when you give none, 1440 at
most), which mutes their voice too. The player is found as the console's `kick` finds one: the whole
name in either case, else the one player whose name begins with what you
typed. All the players see "Milenko muted for 5 minutes". The muted
player's lines go to no one, and they see how many minutes are left. The
mute ends when its minutes are up, or with `/unmute <player>`. A player
who leaves and joins again under the same name, in either case, is still
muted. Only the
host mutes: a player's `/mute` is not sent.

### Voice chat

(This fork, since 2026-11-11) The desktop and Android builds have
ChupathingyCE's voice chat (`port/linux/game/voice_game.c`, over Delta Peer;
`docs/delta.md`, "Voice"): it is off until you set VOICE CHAT in Settings >
Audio to PUSH TO TALK or OPEN MIC. You talk on one channel at a time, party,
team, near or everyone (the host decides which it allows): B, or the D-pad
left, switches it, and V, or the D-pad right, talks. Who is talking shows at
the top right (`display.voice_speakers`), and the lobby's and the
scoreboard's speaker icons and mutes still work. The host's VOICE CHAT, LOBBY
VOICE CHAT, VOICE QUALITY and VOICE NEAR DISTANCE are Server Setup's. The
browser build and the Android app's 32-bit build (`fractum-halo-android.apk`,
whose guest has no microphone of ChupathingyCE's kind) keep OpenCE's voice
chat, described below; the two do not hear each other.

Network games have voice chat, on the local network and on the internet.
Hold V (`controls.push_to_talk`, Settings > Controls Setup) to talk, or set
VOICE CHAT in Settings > Audio to OPEN MIC. VOICE VOLUME sets the volume of
the other players. On Android, set VOICE CHAT to OPEN MIC to talk: the game
then asks for the microphone.

OUTPUT DEVICE and INPUT DEVICE in Settings > Audio select the speakers and
the microphone (SYSTEM DEFAULT, the default, follows the system). The list
has the devices that the computer had when the game started.

The host sets voice chat for all players in Server Setup > Teamplay Options
(`network.voice_*` in `config.toml`):

- In the lobby, before and after a game, all players hear all players
  (LOBBY VOICE CHAT).
- During a game (VOICE CHAT): OFF; TEAM NEAR; ANYONE NEAR; TEAM; or TEAM,
  ENEMIES NEAR (the default). Near is VOICE NEAR DISTANCE (45 metres is the
  default), and both players must be alive. A player who is near sounds
  quieter when further, and from their direction. In a game without teams
  all players are enemies; in co-op, all are teammates.
- The quality (VOICE QUALITY), 8 to 64 kilobits per second (24 is the
  default), in the lobby and in the game.

In co-op, Server Setup has no Teamplay Options: the same settings are in
Server Setup > Voice and Voting.

A speaker shows next to the name of a player who talks: in the lobby, on
the scoreboard, in a list at the left of the screen during a game, and
beside the name above their head (when names are shown there:
`display.player_names`). To mute a player, open the scoreboard,
right-click, click the player, and click Mute voice and chat. You no longer
hear them or see their text chat lines, and nobody else is told. The host's
Mute for everyone silences a player's voice for every machine (refer to
"Text chat").

The host sends each voice on to the players who can hear it. The host
accepts a voice only from the machine of the player (with a key that it
gives each machine on its connection), only at the quality it set, at most
50 frames each second from a machine, and from at most 8 players at a time.
The voices are compressed with Opus (`port/third_party/opus`).

### Server browser

Server Setup in Create Game > Internet has a LISTING row:

- PUBLIC (the default): the game also shows in Join Game > Server Browser
  on every machine. Anyone can see and join the game.
- PRIVATE: only players with the invite link can join.

Each new game starts as PUBLIC (`network.host_public = false` makes new
games start as PRIVATE). An online co-op game starts as PRIVATE, and keeps
the last choice of its LISTING (`network.coop_public`). A LAN game is never listed. `network.public_lobby = false` turns the server browser off.

A PUBLIC game can also have a PASSWORD (a row of Server Setup, below
LISTING). The Server Browser shows a lock at the left of a game with a
password. A player who selects that game must type the password, and JOIN
GAME joins only with the correct password. The invite link of a game with a
password also asks for the password before it joins, wherever the link
comes from (a copied link, a link opened in the browser, Discord). A wrong
password is refused, and the game asks again. The host keeps the password
only while the game runs.

In the Server Browser, as in Custom Edition's, a click selects a game
(outlined in yellow), and a click on the selected game, a double click, A,
Enter or JOIN joins it. The game joins the invite of the game, as for a
link. When it reaches the host, it opens the lobby. If it cannot reach the
host in 30 seconds, it marks the game FAILED; when this machine's NAT gives
each destination its own port and no router forwards
`network.tunnel_port`, the line below the games says so (turn on UPnP on
the router, or forward the port: refer to "Connection").

The PING column shows the round trip to each host in milliseconds. The
browser times it as a join would reach the host: it makes the tunnel with
the listing's invite, keeps the shortest of three pings, and closes the
tunnel again. It times a few hosts at once, top first in the list as it
is shown (its sort, tab and Filters: a new sort orders the hosts timed
next, and the games hidden come last), each again every two minutes and
on REFRESH; a game being timed with no ping yet, or timed again on
REFRESH, shows moving dots, and the line below the games says
"Refreshing..." until REFRESH's pings are in (10 seconds at most).
Joining a host whose tunnel is open uses that tunnel. A game with a
password, whose invite the listing hides, shows no ping, nor does a host
not reached; a game that is full or starting shows CLOSED. REFRESH also
asks the hosts for their listings again, and removes in 7 seconds the
games whose host does not answer. It asks the master servers for their
lists again too, and does not remove a game that one lists.

The gametype column names an OpenCE gametype's kind (SWAT, INFECTION, GUN
GAME, or HC and the game engine for Hardcore: HC CTF, HC SLAYER), which the
host sends with the game (network version 37), and otherwise the game
engine's (SLAYER, CTF, KING OF THE HILL). The browser of LAN games, and the
preview of a game before joining it, name it the same way.

The browser lists two kinds of games: the dedicated servers that the
master servers list (`masters.txt`, `network.masters_file`; the official
masters, `https://master.opencommunityedition.com`,
`https://ocemaster.halobase.net` and `https://masterce.unicade.io`, built
in, when the file names none), and the games
that players host, which come through the brokers. `network.listings`
chooses the kinds that the browser asks for: both (the default), only the
master servers, or only the brokers.

- The top-left tab chooses the games that the list shows: ALL GAMES (at
  first), DEDICATED or P2P GAMES (left and right, `network.browser_source`).
  When `network.listings` is `"masters"`, the tab shows DEDICATED only;
  when it is `"brokers"`, P2P GAMES only.
  PLAYERS, the sum of the players in the games shown, is in the middle tab.
- The column titles sort the list (A or Enter on a title, or a click).
  The titles are: server name, map, game, players, the lock (the games
  with a password first) and the dedicated icon (dedicated servers first).
  A second choice of the same title reverses the order, and an arrow on
  the title shows the direction. The default order is the games with the
  most players first, then by name, dedicated or not. The browser keeps the
  order in `network.browser_sort`.
- FILTERS opens the Filters screen of Custom Edition. It has SHOW EMPTY
  SERVERS, SHOW FULL SERVERS, GAME TYPE (ANY or one game engine) and SHOW
  MISSING MAPS (NO, YES, or IF DOWNLOADABLE, for a Custom Edition map that
  Map Sharing can download when you join). OK writes the
  `network.browser_*` settings. Settings > Network Setup > SERVER BROWSER
  writes the same settings, and also shows LISTS, SORT BY (PLAYERS,
  DEDICATED FIRST, NAME, MAP, GAME TYPE or LOCKED FIRST; an order that a title reversed
  shows as the same choice) and MASTER SERVERS
  (the number of master servers that answered the last request of the
  browser, for example `2 OF 2`). The PING and TEAMPLAY OPTIONS rows of
  Custom Edition are not on the Filters screen.
- A dedicated server's row shows the dedicated icon of Custom Edition.
  Instead of a ping, a dedicated server shows its region (EU, NA-E),
  because the browser does not ping the servers that the master servers
  list. The row shows JOINING while a join runs. A game of a network
  version this build does not play with stays in the list in grey, after
  the other games, with NEWER or OLDER (a game of an older version it plays
  with, such as 43, is listed as any other). Its row does not join the game: it shows the message about the
  version. The server count above the list adds the number of dedicated
  servers (`SERVERS: 8 (5 dedicated)`) when the list shows all the games on
  one page. PAGE shows only when the list has more than one page.
- The two lines below the list describe the selected game. The first line
  shows its players, map, game and region. The second line shows where the
  game comes from: "Dedicated server by <publisher>, listed on N master
  servers" (the operator's name comes from the master server, and only this
  line shows it), "Hosted by a player (anonymous listing)", "Password
  required", or, for a game of another version, the update that it needs.
  During a join, the second line shows the steps of the join, and how many
  seconds it has taken. The steps are: the request to the brokers for the
  host, the answer of the host and the connection attempt (UDP hole
  punching), and the connection to the host. If the join fails, the line
  shows the reason:
  - the host did not answer;
  - no route to the host (the line says strict NAT when that is the cause);
  - the host refused the join: the game is full or closed, this machine is
    banned, the password is wrong, the version is different, or the invite
    changed.
  The browser shows a refusal when it opens again after the main menu
  error.
- If no master server answers but the brokers do, the second line shows "No
  master server answered: showing player-hosted games only", and the list
  shows the games from the brokers. An error panel covers the list in two
  cases: internet play is off, or nothing answers (no master server and no
  broker) after 15 seconds. OK, Enter or B closes the panel.
- In the lobby of a dedicated server, the panel at the right shows the
  name of the server and "dedicated" on its first line. It shows "Waiting
  for players" while the server waits for enough players
  (`server.min_players`) to start its countdown.

How it operates (`src/p2p_lobby.c`):

- The host of a public game publishes a listing: the invite, and the name,
  map, gametype and player counts of the game. The listing goes to the
  same MQTT brokers as the invites (`network.brokers_file`), retained,
  to a topic of the host (`hceu/3/lobby/s/<hash of its key>`).
- The key of the host signs the listing (Ed25519). The key is the key of the
  invite, so no other machine can list the invite of the host, change its
  listing, or list a game with false details.
- The host publishes the listing again every 30 seconds, when the game
  changes, and when a browser asks. If the topic of the host is empty or
  holds another listing, the host publishes again in 5 seconds or less. Thus
  a broker that deletes the listing does not remove the game.
- When the host stops (it stops hosting, the game becomes private, or the
  game quits), it publishes a closed listing, and then empties its topic.
  If the host loses its connection, the broker empties its topic (the will
  of the connection). A browser removes a game that it does not hear for 90
  seconds.
- When a public game becomes private, the host makes a new invite. Thus a
  player who saw the listing cannot join with the old invite.
- The listing of a game with a password does not hold the invite in clear
  text. The secret part of the invite (its token) is encrypted with a key
  from the password (Argon2id, salted with the key of the host, then
  XChaCha20-Poly1305). The browser makes the key from the password that the
  player types, and opens the invite only if the password is correct. When
  the host sets or changes the password, it makes a new invite. A player who
  has the listing can try passwords on their own machine without the host,
  so use a long password.
- The invite link of a game with a password (`halo://join/p...`) holds a
  random door, not the token. The token is a key from the password and the
  door (Argon2id, salted with the key of the host, then HMAC-SHA256), and
  the host listens only with the token. The link also holds a short check
  of the password, so a wrong password is refused at once. Older versions
  read the link as no invite. As with the listing, a player who has the
  link can try passwords on their own machine, so use a long password.

A public game does not publish the address of the host. But any machine
with the invite can ask the host to connect, and the host then sends its
addresses. Thus anyone can learn the address of the host of a public game,
as for any public server.

The brokers are in `brokers.txt` next to the executable (from
`port/assets/network/brokers.txt`; on Android, the app writes it next to
`config.toml` at each start), one `host:port` on each line. The game uses
all of them at once (up to 5), so one that works is enough. Without the
file (the dedicated server's container, the macOS application, whose
`config.toml` is in Application Support), the game uses its own copy of the
list. An update replaces `brokers.txt`: to use brokers of your own, put them in another
file and name it in `network.brokers_file`. All the players must use the
same broker to see each other's games. The game uses
MQTT 5 if the broker has it, else MQTT 3.1.1. A broker that does not keep
retained messages, or does not let clients subscribe with wildcards, carries
only invites, not listings.

Chupathingy's own parts of the server browser:

- A game hosted from the Xbox menus (System Link, or Online Games) is an
  internet game too, and public as `network.host_public` says, so it shows
  in the Server Browser of OpenCE and Chupathingy. The dedicated server
  (`server/`) is public unless `HALO_DEDICATED_PUBLIC=false`.
- Builds with the game list (`configure.py --game-browser`) also show the
  games of `network.browser_url` (stats.chupathingy.org). While the Server
  Browser is open, the game reads the list with an HTTPS GET of
  `/v1/games.txt` (at most every 5 seconds), and shows the games of its
  network version, not its own. A game that is also listed on the brokers
  shows once, with its listing (the same invite token). Joining a game of
  the list joins its invite, as for a link.
- A game on a Halo PC map, listed as `<map>@ce` (`@md`, `@pc`), shows PC
  (MD) after the map's name. It can be joined only with the map in its
  folder (`assets_halo/ce/`, `assets_halo/md/`, `assets_halo/pc/`),
  on a build that plays Halo PC maps (`HALO_CUSTOM_EDITION`); otherwise
  the Server Browser says what is missing (`game/server_browser.c`).
- Column titles sort the games (players, name, map, gametype, ping). Select
  a title again to sort the other way. The chosen game stays chosen while
  the list changes. The lines below the rows show the players (by name,
  when the host sends a roster) and the rules of the chosen game.

### MCC package sharing

MCC delivery is host-only and separate from Custom Edition's transfer path.
The existing **SHARE MAPS** setting in Server Setup > Map Sharing
(`network.map_share`, on by default) automatically offers validated local and
Workshop packages. No second toggle or manual approval file is required.
The obsolete `network.mcc_map_share` setting and its environment variable no
longer control sharing. An existing `mcc_share.txt` is read only for optional
maker attribution; missing attribution is shown as "Not provided".
Loose maps and the `_shared` base-resource folders are not shared packages.

The joiner uses **DOWNLOAD MAPS** (`network.map_download`, on by default).
Missing or differing content opens an offer showing size and maker; accepting
starts the host download. Matching installed content is reused. If host sharing
or client downloads is off, no host-download action is offered: use the
Workshop page when available, or install matching content manually, or cancel.
The latest Workshop package may still differ from the host's copy; installation
must be checked again. The prompt does not infer which version is newer.

On desktop the prompt offers **OPEN IN STEAM** and **OPEN IN BROWSER**.
The Steam action opens a fixed `CommunityFilePage` URI built from the validated
numeric item ID. The prompt stays available so the browser action remains a
fallback if Steam is absent or fails to navigate. Android uses the browser;
the web build presents a browser-side click dialog. No URL opens merely
because a host advertises an item, and the ID is not proof of provenance.

The offer includes the current map and its actually used package resources,
required recognized JSON, eligible referenced PNG previews and attribution
files. Campaign metadata is obtained upfront; mission binaries/resources are
obtained as needed. Unrelated resource files are omitted. A package depending
on root/shared base resources can be shared: those files are omitted, and
joiners use their own matching MCC installation or `mcc_maps/_shared` copies.
Package resource copies matching locally installed base files are also omitted.
The complete fingerprint still includes required base contents; missing or
mismatched local resources prevent joining. A local dedicated-server folder needs
no invented Workshop metadata or artwork to qualify.

Each accepted download is checked in an exclusively owned staging directory,
then published as a separate `mcc_maps/dl_<digest>` snapshot. Existing local
packages, Steam installations and saves are not overwritten. Required metadata
and gameplay identities must match the host; invalid optional art uses the
placeholder. Cancelled or failed transfers remove only their owned staging
files. A host-delivered snapshot is not a Steam subscription or an automatic
Workshop update. Receipt-based storage controls remove only verified host-download files;
installed packages are preserved.

The host's limit is `network.map_share_upload` (default 1024 KiB/s); clients do
not seed MCC downloads. Android requires no Steam for these files, but device
runtime validation remains a separate requirement. Browser imports and host downloads use origin-private storage with
transaction recovery and cross-tab locking. See [NETCODE.md](NETCODE.md#mcc-package-sharing)
for bounds, lifecycle and network version **44**.

### Map sharing

When you join a game on a Custom Edition map that you do not have, the game
downloads the map from the players of the game, if the host shares its maps
(SHARE MAPS in Server Setup > Map Sharing, `network.map_share`, on by
default). This operates on a local network and
on the internet. It also downloads the resource maps that the map needs
(`bitmaps.map`, `sounds.map`, `loc.map`) if you do not have them. A line at
the top of the screen shows the progress. In the lobby, the game starts when
every player has the map. If the game already operates, you join it when
the download is complete. If no player sends any of the map for a minute,
you leave the game, and the main menu tells you why. If the downloaded map
cannot be played, the game deletes the files that it downloaded, and you
leave the game.

All the players help (HELP SEND MAPS in Settings > Network Setup > Map
Sharing, `network.map_seed`), as the peers of a torrent do:
the downloaded map comes in pieces from the host and from each player who
has it or has a part of it. The game checks each piece against its hash, so
a player cannot send a different map. A player who sends a bad piece is not
asked again. To keep the upload free for the game, the host sends at most
`network.map_share_upload` (1024 KB/s: UPLOAD LIMIT in Server Setup > Map
Sharing) and each other player at most `network.map_seed_upload` (256 KB/s:
UPLOAD LIMIT in Settings > Network Setup > Map Sharing). Set these lower on
a slow connection. A download from one machine goes at most about 1 MB a
frame (some 50 MB/s at 60 frames a second, 100 MB/s at 144), whatever the
limit; the host's limit is shared by every download at once, so a host with
a fast connection can choose up to 250 MB/s. DOWNLOAD MAPS there
(`network.map_download`) turns downloading off: you then leave a game whose
map you do not have.

**This fork never renames, moves or replaces a map file.** Maps keep their
names. Since network version 29 (OpenCE's build-206), a game is on a map by
its name (`hugeass`), and says which version of it by the start of the map's
hash, so a game always loads the version of the host, whatever your copy is
called. (OpenCE's builds 189 to 201 renamed each map in `custom_maps`
`hugeass_0e2b3ee4.map` and named the game's map so, and build-206 gives
those names back; this fork did neither.)

- **Hosting.** The game names its map by its name (`hugeass`) and sends the
  start of its hash as its version; OpenCE's players (build-206 and later)
  and this fork's without the map download it. The host shares the map from
  any of its Custom Edition folders (`maps_ce`, `custom_maps`, ...).
- **Joining.** The game looks for the host's version: by the start of its
  hash (hosts of version 29), or by the checksum in its header (hosts of 28
  and before, which may name the map `hugeass_0e2b3ee4`): your own
  `hugeass.map`, or a version beside it named `hugeass_<hash>.map` (OpenCE's
  name, or one this game downloaded).
- **Downloading.** A map you do not have goes into `maps_ce` under its own
  name. When you have another version of it, the host's goes beside yours as
  `hugeass_<hash>.map`: yours is never touched, and stays the one you host
  with. A download that stops leaves a `.part` file there; the next download
  of that map continues from it.

**Only approved maps are downloaded (this fork).** The maps' torrent index
(`map_torrents.txt`, `maps.torrent_index`) is the approved map list: a map
comes from a host or its players only when its map sharing hash is one of the
index's (its `share:` column), and from the map repositories only when its
name and the host's version are there; BitTorrent and the archives fetch only
the index's maps anyway. A host does not offer a map that is not on it. A
player who would get one is told the map's file name and hash, and to contact
@FractumSeraph to have it approved (`docs/map_torrents.md`, "Approving a
map"). The browser version reads every map from the site, whose maps are the
index's. A map approved after a build was made reaches it without an update:
the game fetches the list as published (`maps.index_url`), signed with the
fork's release key, when it starts, every hour, and soon after a map is
refused, and uses it when it is newer than its own (`docs/map_torrents.md`,
"The list, fetched").

Over the internet, the players of a game connect only to the host. To send
each other a map, a player answers the other players of the game (who have
its invite) as the host does, and a player who downloads connects to them in
the same way that it connected to the host. Map sharing uses port 5153 for
its connections. Refer to `NETCODE.md`, "Map sharing".

### Security

Only machines with the invite can find the game:

- Each copy of the game makes an Ed25519 key pair when it starts, and from
  it an X25519 key pair (Monocypher, `port/third_party/monocypher`). Its
  identifier is from the hash of its X25519 public key. The Ed25519 key
  signs the listing of a public game.
- The link contains a 16-byte hash of the public key of the host and a
  random 16-byte token. The identifier of the host is from the first 6
  bytes of the hash.
- The machines exchange their public keys and addresses through public MQTT
  brokers (`network.brokers_file`). The topics are HMACs of the token.
  A key from the token encrypts and authenticates the messages
  (`src/p2p_signal.c`, `src/p2p_crypto.c`). The host authenticates its answer
  with a key that only it and the player can calculate. Its public key must
  agree with the hash in the link. The hash is long, so no other machine can
  find a key with the same hash.
- Then the player shows in the same way that it has the private key of its
  public key. Only then does the host make a session for the player. Thus
  other machines with the invite cannot make sessions in the name of a
  player (such a session would keep the player out).
- Each two machines get the keys of their packets from their key pairs and
  a random number from each. The keys do not go through the brokers. Thus
  other machines with the invite cannot read or change the packets.
- Each packet is encrypted and authenticated, with a different key in each
  direction. A machine ignores a packet that it already received. To and
  from a browser, the packets also go through DTLS, with the certificates
  that the signalling messages named.
- A machine can send only to the ports of the game on the other machine.
- The host makes one session from each request of a player. If a person
  sends a copy of an old request again, the host ignores it. A player that
  must ask again sends a new request.
- The host tries to reach at most 8 new players at the same time. The
  other players ask again.
- The host answers a request that is not proven at most one time each
  second through each broker. It answers at most 20 of these requests each
  second, after a first 32. Each answer goes only through the broker that
  brought the request. Thus a flood of requests does not use much of the
  bandwidth of the host.
- The host does the key work of at most 20 requests each second from keys
  that it does not know, after a first 32. It keeps the key work of the
  last 256 keys. Thus the proof of a player does not need more key work. A
  flood of requests can make players join more slowly. A player asks again
  for 90 seconds.
- The host refuses the predicted movement of a player whose game runs
  faster than time (a speed hack). If the messages on the player's
  connection were also ahead for ten seconds, the host drops and bans the
  player: each player sees who in red on the console, and the host adds a
  line to `cheaters.txt` and `bans.txt` (beside `debug.txt`) with the
  address (as a keyed hash, its key in `ban_addresses.key` beside them) and
  hardware id of the player, and the Discord name and id that
  the game of the player told it, marked `(self-reported)` (a player can
  change these). The host refuses a machine whose address or hardware id is
  in `bans.txt`. If only the player's datagrams were ahead, the host does
  not drop the player, because another machine can send datagrams with the
  player's address: it adds an `unverified` line to `cheaters.txt`.
- The host can ban a player with `ban <player name>` in the developer
  console (Tab completes the name). Remove a line from `bans.txt` to unban.
  Refer to `NETCODE.md`. `kick <player name>` drops the player the same
  way, but keeps nothing: no line in `bans.txt`, and the player can join
  again at once. The host can also do both from the pause menu: MODERATION
  (or Y, or M) lists the other players. Pick a player and Kick or a Ban
  (1 hour to forever), then confirm with A. Left and right pick a reason,
  which is optional. A timed ban ends by itself. Only the host has this,
  and the host's own machine is never on the list. In co-op, `bringto`
  brings every player to the host.
- Players can vote to kick a player. The host turns this on or off with
  VOTE KICK in Server Setup > Teamplay Options (`network.votekick`; in
  co-op, Server Setup > Voice and Voting). Hold the scoreboard key, right-click to
  show the pointer, and click the name of the player. Then click **Start
  a vote to kick**. While a vote runs, every player sees its box at the
  left of the screen: F1 votes yes, F2 no, or with a controller the D-pad's
  left and right (only while the vote runs: then they do nothing else; the
  box shows the keys of what you last used). `!yes` and `!no` in the chat do
  the same. A dedicated server's OPs cannot be voted out, and have chat
  commands of their own (`docs/dedicated_server.md`, "OPs"). Players can also vote to end the game: say `!endgame` in the
  chat (`network.vote_end_game`). `votekick <player name>` in the developer console does
  the same. The host also gets **Kick** and **Ban** in this menu: these do
  the same as the `kick` and `ban` commands (click **Ban** two times). The
  host counts the votes, and these rules prevent abuse:
  - The yes votes needed scale with the players: more than half of them up
    to 8 players, then 40% (at least 5) up to 32, then 30% (at least 13),
    and at least two; and there must be more yes than no. The host can set
    a fixed percentage instead (`network.votekick_threshold = "static"`,
    `network.votekick_percent`, 50 by default). The player of
    the vote is counted, but cannot vote. Thus, in a small game of two
    equal teams, one team cannot kick a player of the other team without
    help.
  - The host counts one vote for each internet address (for internet
    play, the real address of the player, not the address of the tunnel).
    Two machines at one address, or with one hardware id, have one vote.
  - To start a vote, a player must have played for
    `network.votekick_minutes` (5) on this server. To vote, a player must
    have played for 2 minutes (or less, if that setting is less). The host
    counts the time. When a player joins again, the time starts again.
    Players who cannot vote yet are not counted.
  - The host only accepts a vote that comes on the connection of the
    player, not a datagram, which another machine can send with the
    address of the player.
  - One vote runs at a time, for 45 seconds, with 30 seconds before the
    next vote. If a vote fails, the player who started it cannot start a
    vote for 5 minutes, and nobody can start a vote against the same player
    for 10 minutes.
  - Nobody can vote to kick a player of the host.
  - A player kicked by a vote cannot join again for
    `network.votekick_ban_minutes` (30), by address and hardware id.
  - A player who leaves during a vote against them is kept out the same
    way, as if the vote passed. While the vote runs, the host refuses the
    player if they try to join again. Thus nobody can avoid a vote by
    leaving.
  So that every player can be named, the host trims the spaces around a
  name and removes characters that draw as nothing. A
  letter with a mark is typed as the plain letter (`ban jose` for "JosÃ©").
  A name with nothing left to type becomes "Player", and a name that another
  player already has gets a number ("Player 2"). The game refuses a profile
  name that is blank, and a multiplayer game refuses a profile whose name was
  made blank before this check.
- The host keeps each machine's lobby requests (its settings, its players,
  joining and leaving) to a burst of 32, then 16 a second. Requests past
  that are dropped. The host's own machine has no limit.
- The host logs a client's hit on a target behind a wall, and refuses it
  with `network.hit_line_of_sight` on (off by default for now); it refuses
  a hit report stamped before the game began. On a Custom Edition map, it refuses a client's update with a
  facing that is not a number or is far too large.
- In a public internet game, the host's own console and cheats cannot
  change the game once another machine is in it, unless
  `network.host_cheats` is on. In every network game, they may make only
  `network.host_console_objects` objects.
- An invite operates while the copy of the game that made it operates.

### Connection

Each machine gets its public address from public STUN servers. Then the two
machines send packets to each other until the packets get through (UDP hole
punching). There is no relay.

Some networks give a different port for each destination (for example some
mobile and company networks). Two machines behind such networks cannot
connect. To connect, forward the host's port (UDP 2302 by default,
`network.tunnel_port`) on its router to the host. Server Setup's status line
names the port, and says "Forward UDP <port> on your router to this
computer" when UPnP did not forward it.

#### IPv6

A machine with a global IPv6 address (2000::/3, as most home fibre, cable and
mobile networks give now) also offers that address, on a second UDP socket of
the same port (`network.ipv6`). IPv6 has no NAT, so two machines behind
carrier-grade NATs (CGNAT), which let no IPv4 connection through and which
UPnP cannot open, usually connect over IPv6: both send at once, and each
router's firewall takes the other machine's packets as answers. The game
traffic then goes straight from one machine to the other; the brokers only
carry the few messages that set it up. The log says which machine connected,
and with `debug.log_addresses` the address too (`connected to host ... at
[2001:db8::1]:51234`).

- Both machines need a global IPv6 address. Teredo (2001::/32) and 6to4
  (2002::/16) addresses are not offered.
- A router whose firewall drops all IPv6 from the internet, answers too,
  stops it: allow the game's UDP port (`network.tunnel_port`, fixed) in the
  router's IPv6 firewall. On Windows, allow the game in Windows Defender
  Firewall when it asks.
- Browsers connect over IPv4 only (their WebRTC).
- Builds without IPv6 play with this one as before, over IPv4: the address
  goes where they do not look.
- To use IPv4 alone, set `network.ipv6` to `false`.

A host's bans and kick votes take an IPv6 player by their /64, the network
their router gives them: `bans.txt` names it as `ip=2001:db8:1:2::/64`.

The game can ask the router to forward the port (UPnP,
`src/posix_upnp.c`, with `port/third_party/miniupnpc`):

- The host asks its router when it hosts an internet game, for the port
  it hosts on. Another copy of the game asks when a player uses its invite.
- A player that joins asks its router when it does not reach the host in
  5 seconds.
- The forwarded port is one more address that the machine gives to the
  other machine.
- The forward has a duration of one hour. The game makes it longer while
  it operates. When the game stops normally, it removes the forward. It
  does not remove the forward after a crash, or if a request to the router
  is still under way 3 seconds after the game starts to stop. Some routers only make forwards without a duration.
- When the game finds the router, it removes the forwards to this machine
  that have the description "Halo internet play" and that no copy of the
  game uses now (forwards that a copy of the game did not remove).
- UPnP does not help behind a second NAT, for example the NAT of a mobile
  network provider. Then the router has a private address, and the game
  does not ask.

To stop all UPnP requests, set `network.allow_upnp` to `false`.

In the game, each machine has an address in 100.64.0.0/10:

- `src/xnet.c` gives the datagrams that the bound UDP sockets of the game
  send to such an address to `src/p2p.c`. Other datagrams (of sockets that
  are not bound yet, or that are connected to the address) and the TCP
  connections of the game go through local sockets on 127.0.0.1 (or
  `network.address`). The traffic from the other machines comes to the
  game from local sockets too.
- `src/p2p.c` sends that traffic through one UDP socket. UDP datagrams go
  as they are. TCP connections go as KCP streams (`port/third_party/kcp`).
- The broadcasts of the game go to all the machines. Thus the game of the
  host shows on the other machines.

### Discord

If the Discord desktop client runs, Discord shows what the player does
(through the application of `discord.application_id`, whose name is what
Discord says is being played): the game type and the map ("Team Slayer on
Blood Gulch"), a team game's score, the network game's name and players,
the time since the game started, or the campaign's level and difficulty, or
the menus. The pictures are the game list site's, by URL.

A host of a public game (in the server browser, with no password) can be
joined from Discord. The activity carries the game's invite (`halo://join/`)
as its join secret, with the party's size ("3 of 16"). Your friends see Join
and Ask to Join on your profile, and an invite you send from Discord's chat
shows up as a card with a Join button. When someone picks Join, their game
joins yours as if they had opened the invite link. This works between
Chupathingy players only: Discord hands the secret only to players of the
same Discord application, so OpenCE players still use the invite link or
the server browser. If a friend's game is closed, Discord starts it
(`discord.register_launch`), and the join waits until the game is up.
Players in a public game they joined from the server browser, Online Games
or a Join share its invite too, while they play in it. A password game
never sends its invite, and the
invite is a code, never an address. Discord allows no buttons with an
invite, so the big picture's hover text says "Free at chupathingy.org"
instead. Otherwise the activity has buttons to the project's site and
Discord server. `discord.presence`,
`discord.show_server_name`, `discord.show_join` and
`discord.accept_join_requests` choose what shows and who gets in (only
`"full"` presence shares the invite); `debug.discord_log` logs each
activity sent (without the invite).

### Online Games and the profile

Builds with the game list (`configure.py --game-browser`) have Online Games
in the Multiplayer menu: the games on `network.browser_url`
(stats.chupathingy.org). The screen looks like the Xbox's menus, drawn by the
game itself in the menus' fonts (`port/assets/fonts`). Each game's map has a
tag for its family: XBX (the Xbox's maps), HCE (Custom Edition), HMD
(HaloMD) and GBX (Halo PC retail). It lists every game the Server Browser
lists, co-op games too. A lock marks a game with a password, and A asks for
the password before it joins. The ping column shows the round trip to a host
that this machine is connected to (a game that you join), else nothing:
nothing measures a host before you join it. Sorted by ping, such games come
last. The details show the map's picture from the menus, or from Halo PC's
`ui.map`. Without either, a stock map's picture comes from the site
(stats.chupathingy.org/art/maps), downloaded in the background only while
`network.online` is on and kept in the save root's `map_art` folder. So
does a HaloMD or Custom Edition map's picture, when the site has one
(art/maps/md, art/maps/ce). Any other map gets a card with its name in its
family's color. LB and RB (Q and C on the keyboard) switch between four
views of the list, each sorted with the most players first (the chosen
order breaks ties): ALL; CHUPATHINGY + PUBLIC, the default, which leaves
out OpenCE's dedicated servers; CHUPATHINGY (our servers and Delta hosts);
and OPENCE (OpenCE's dedicated servers). The view shown stays for the
session, and `display.online_games_view` picks the first. In ALL and
OPENCE, the empty OpenCE dedicated servers fold into one EMPTY SERVERS row
at the end, which A opens and closes (`display.opence_empty_servers`). The
filter (Back) works in every view. Once this copy is linked to a profile
(on this copy, kept in the save root's `game_list_profile.txt`, or a
profile the site has for this copy's player ID), Start's prompt names the
profile. Each copy of the game has a player key in the save root
(`game_list_player.key`). The key confirms the player's lines in finished
games. The game sends the key only to an HTTPS server, or to a server on
this computer (`http://127.0.0.1`, `http://localhost`) for tests.

Builds from 0.9.1 on also make a device key (`delta_device.key`, beside the
player key, made the same way and readable by you alone). Its private half
never leaves the computer. The first time the game reaches the site with a
player key, it sends the player key once more to enroll the device, and the
site answers a device certificate (`delta_device.cert`, public), which the
game refreshes every few days with the device key alone. From then on the
game sends the site an hour's token instead of the player key, and sends
the key only to a site that doesn't know device identity. Restoring another
player key makes a new device key, which enrolls with it. The device key can
always be made again; the player key file stays: older sites and servers
know only it. Neither file nor any token is ever written to
`debug.txt` (docs/delta/link.md, "Device identity").

To link the game to a profile on the site, do one of these steps in Online
Games:

- Press Start. The game opens the profile page in the web browser, signed
  in as this player.
- Press Start, or F2 on the keyboard, and pick LINK PROFILE (with
  `display.delta_profile` off, Start opens it directly). Use this step where no web
  browser opens: Steam's Game Mode, a Steam Deck, a console. The game shows
  a short code and a QR code. On a phone or a computer, go to
  `<server>/connect` (the address that the game shows), sign in, and enter
  the code, or scan the QR code. Then the game asks "Connect this game to
  <name>?" (or "Move this game from <old name> to <name>?"). Press A to
  connect, or B to cancel. A code operates for two minutes, and the question
  for two minutes. Press RB (or C) for a new code.

You link once. The link stays until you change the save root or the player
key: the profile keeps the link, and the games the key played before it
count too. Linking by code needs no key import.

To use a key from another computer (or a backup of the profile's key) on
Linux, either copy `game_list_player.key` into the save root, or start the
game with the key's link as its argument: `chupathingy 'halo://key/<64 hexadecimal
digits>'` (the profile page's "Copy key link"). The game asks before it
replaces its key. The file is the 32 bytes of the key. The game ignores a
key file that another user owns or that others can read, and then has no
key at all: `chmod 600 game_list_player.key`. The profile page's Install in
Game button needs a desktop that opens `halo://` links for the game
(it registers itself at start); on a Steam Deck's Game Mode, or in a
sandbox, use the argument.

Link Profile uses these requests to the server (`src/browser.c`, on the
thread of the game list): `POST /v1/connect/start` with the key (and the
name of the profile) gives `ok <code> <seconds> <token>`.
`POST /v1/connect/status` with the token, each 3 seconds, gives `pending`,
`confirm <name> [<old name>]`, `connected <name>`, `declined` or `expired`.
`POST /v1/connect/confirm` with the token and the answer gives
`connected <name>`, `declined` or `expired`. The QR code is from
`port/third_party/qrcodegen`.

### Discord account

Dedicated servers refuse by default players who join from the address of a
VPN, a Tor exit or a datacenter (`server.vpn_policy`), unless the player has
linked a Discord account at a master server the server publishes to.
Settings > Network Setup > Discord Account links one: a row for each master
server of `masters.txt` (up to 4) says whether the account is linked with
it; LINK: WITH MASTER n, then OK, opens that master's page in the browser
(`player_link.c`), which shows a code that the master's row shows too, and
logs in with Discord (its username and id alone). The game then holds a
pass that master signs, for 72 hours, and asks for a new one before it runs
out. A server that refuses the game for its VPN asks for it, and the game
joins again at once with the pass of the master it is linked with among
those that list the server (any it holds, in turn, for a game joined by an
invite): the server sees the account's username and id (SHOW TO SERVERS,
`network.link_share`, also offers ALWAYS and NEVER). A server listed by none
of the masters the game is linked with is refused for it with "link Discord
with its master": the screen marks that master (A SERVER NEEDS IT) and LINK
has it chosen. Masters share no links: linking with one master does not link
with another. UNLINK ALL deletes the key and its passes; each master's page
`/link/manage` deletes its record of them.

The game keeps its key in `player.key` and the passes in
`pass-<master key id>.bin`, next to `config.toml`. The key is this
machine's: whoever has it joins as the account. Refer to
`docs/master_protocol.md`, "Player keys, links and passes".

## Dedicated server

`halo --server` (or `server.enabled = true`) runs the game as a host with no
window, sound or player of its own, for a VPS, a container or a game panel.
It hosts the games of `server.rotation` one after another: the lobby counts
down when `server.min_players` are in, the game is played, its scores show,
and the lobby opens with the next entry. Players join it as they join any
host: on the LAN, with its invite link, or from the server browser.
`docs/dedicated_server.md` is the reference: the command line, the exit
codes, the commands, the HTTP API, the remote console, the events and the
files.

```sh
./halo --server                                  # the settings of config.toml
HALO_SERVER_ROTATION="bloodgulch:ctf, prisoner:slayer+score=25" ./halo --server
./halo --server --config /srv/opence/config.toml
```

The server needs the game data (`maps/`, as for the game); without
`maps/ui.map` it stops at once with exit code 2. At the first start it
writes the `server.*` settings to `config.toml` (they are written only by a
server) and a web password if there is none. It writes one line for each
event to the standard output (`server.log_format = "json"` for JSON
lines), and the game's own log to `debug.txt` as the game does
(`paths.logs` moves it, so that the data root can be read-only).

- **Commands.** The standard input, `init.txt` (`server.init_file`) and the
  web page take the same commands: `sv_status`, `sv_players`, `say`, `tell`,
  `kick`, `ban <player> 2h <reason>`, `unban`, `mute`, `sv_map`,
  `sv_map_next`, `sv_end_game`, `sv_rotation_set`, `sv_set <setting>
  <value>`, `sv_reload`, `sv_ban_address <address|hardware id>`,
  `sv_stop [now|game|empty] [notice]`, `sv_restart`, `quit`. `help` lists
  them. `sv_stop game` (or `empty`) withdraws the listings, refuses new
  players and stops once the game is over (or nobody plays), without
  cutting a game short; `sv_stop cancel` undoes it. The game's own console
  commands need the owner role: the standard input and `init.txt` take
  them, and the web page and the remote console with
  `server.web_owner_password` from the machine itself; with another
  password they do not (and `kick` and `ban` are always the server's).
- **Web page.** `server.web_port` (8080, on `127.0.0.1`) serves an admin
  page, a JSON API, a remote console over WebSocket, `/healthz` and
  `/metrics`. Sign in with `server.web_password` (the admin); the moderator
  and viewer passwords give fewer rights, and `server.web_owner_password`,
  from the machine itself alone, the owner's. To reach it from another
  computer, use an SSH tunnel, or a reverse proxy with TLS,
  `server.web_bind` and `server.web_trusted_proxy`; bound beyond loopback,
  every web password must have 8 characters or more.
- **Signals.** SIGTERM and SIGINT stop the server cleanly (a game in
  progress shows its scores, every machine is told, the listings are
  withdrawn); SIGHUP reads the settings and the rotation again.
- **Listing.** A public server (`server.public`) with `network.online` is
  published to the master servers of `masters.txt`, signed with the
  operator's key: `halo --server --keygen` makes `publisher.key` and prints
  the public key, which the operator gives to a master server's Discord
  bot: `/apply` in the master's Discord server (the master's `/apply` page
  links to it), with `halo --server --sign <nonce>`'s proof of key. Until a
  master approves it, the server is not listed
  there (its log says so), but players can join it with its invite link
  and on the LAN. A change the lists show (public or private, the
  players, the name, the map) is published within 5 seconds; made
  private, the server makes a new invite and takes itself off the
  masters' lists, as `network.public_lobby = false` does
  (`docs/dedicated_server.md`, "The listing"). `server.list_on_brokers`
  also lists it with the games players host. A player's public game is published to the masters too
  when `publisher.key` is next to `config.toml` (not as a dedicated
  server), and withdrawn when it ends. `docs/master_protocol.md` is the
  protocol.
- **Ports.** The tunnel's UDP port (`network.tunnel_port`, 2302 for a
  server) must be reachable from the internet; `network.public_address`
  names the address and forwarded port behind a NAT. The web port is TCP
  and best kept private.
- **Updates.** `server.auto_update = "install"` (the default) installs a
  new release as soon as a check finds it (every 30 minutes,
  `server.update_check_minutes`; on a thread of its own: the server goes on
  meanwhile), and stops with exit code 5, so that what runs it (systemd,
  Docker, a panel) starts the new build: once it has been empty for 10
  minutes, or, for a release of a new network version, when the game ends
  (a game is ended after `server.update_game_minutes`, 30). An install that
  fails is tried again at the next check.
- **Probe.** `halo --probe <invite>` prints the state of the invite's game
  (a server's name, map, gametype and players) as one line of JSON, for a
  list site, and exits: the game of the invite's host alone. It never
  starts a server, whatever the settings say, and writes nothing to
  `config.toml`.
- **Vehicle riding.** `network.vehicle_riding` is the base setting. In
  multiplayer each gametype file's `[universal]` `vehicle_riding` rule
  overrides it, and a gametype without the rule is off (`+riding=true` in a
  rotation entry turns it on); in co-op an
  entry's own rule does (`a10:coop+riding=true` or `=false`).
  `server.vehicle_riding_override_gametype = true` turns the gametype's
  override off, so multiplayer uses the base setting. Both settings default
  to `false`; `sv_set` (or the web page's settings) changes them from the
  next map. A map's own choice still wins. Every player's game uses the
  server's `debug.riding_*` values.

`deploy/` has a systemd unit (`deploy/systemd`), a Docker image and compose
file (`deploy/docker`), a Pterodactyl and Pelican egg (`deploy/pterodactyl`),
a Helm chart (`deploy/helm/opence-server`), PufferPanel and MCSManager
templates (`deploy/pufferpanel`, `deploy/mcsmanager`), example gametype
files (`deploy/gametypes`, described in `docs/dedicated_server.md`,
"Gametype files": their rules have their full names, `team_vehicles`, not
the rotation's short names) and an example `init.txt`
(`deploy/init.txt.example`). The README of each of the first six folders
says how to use it. `deploy/release-key.pub` is the public key of the
releases' signed `SHA256SUMS` (`docs/dedicated_server.md`, "Releases").

**Fleets.** For many servers on many machines, beside the panels,
`opence-fleet`
([github.com/OpenCommunityEdition/opence-fleet](https://github.com/OpenCommunityEdition/opence-fleet))
is one control plane over them all: an agent on each machine runs its
servers and drives each through the API as the owner, from the machine
itself (`server.web_owner_password`), drains a server before an update
(`sv_stop game`, `POST /api/stop`) and bans an address on every server at
once (`POST /api/bans`); `docs/dedicated_server.md`, "Panels and fleets".

## Mods

A mod is a folder in `mods/` in the data root with a `mod.toml` and a
`tags` folder of Halo PC tag files, as the Halo Editing Kit and Invader write
them: sounds, bitmaps, string lists and models that play over the maps' tags
of the same names, on this machine only (a high-res audio or texture pack, a
translation, higher-detail models that keep the map's nodes, markers and
regions). Every mod in the folder is on, in alphabetical order moved as the
mods ask (`load_after`, `load_before`); the main menu's Mods (this fork's, in the
Chupathingy menus, below SETTINGS) lists them as a
resource pack list does, the mod at the top playing over those below it,
turns them off and moves them, and keeps that in `mods/load_order.toml`.
Mods that say they cannot be played together (`incompatible`) are asked
about at startup. The console's `mods_list` lists them, `mods_reload` reads
their files again and `mods_enable false` plays the maps' own tags. The game
checks every file before it plays it, and leaves out (with a line in
`debug.txt`) one it cannot trust or that does not fit the map's tag it
replaces. A mod changes nothing that the machines of a
network game agree on. Refer to [docs/mods.md](../../docs/mods.md).

## Streamer mode

Streamer mode (Settings > Online > STREAMER MODE > HIDE WORDS, `streamer.enabled`)
hides offensive words as stars wherever the game draws text that other
people or files wrote: the text chat's lines, players' names over their
heads, in the chat, in the kill feed, on
the scoreboards and in the lobbies, the server browser's games, the host's
notices in the console, map and mod names, and the text of a map's or mod's
own string lists, as well as the message boxes about mods and maps. It
changes only what this machine shows: the names others see, and what the
machines send each other, stay as they are.

The words come from Surge AI's rated list of English profanities, reviewed
for the game (`port/assets/text_filter`), in three groups, each with a level
that hides that severity and worse:

| Group | Setting | Default | What it has |
| --- | --- | --- | --- |
| SLURS | `streamer.slurs` | `"mild"` (all) | Slurs about race, ethnicity, nationality, religion, sexuality, gender and disability |
| SWEARING | `streamer.swearing` | `"strong"` | Swearing and sexual words; the mildest (damn, hell) show at `"strong"` |
| INSULTS | `streamer.insults` | `"off"` | Name-calling that is not a slur |

A word is found however it is dressed: in capitals or with accents, in
look-alike letters (Cyrillic, Greek, full-width, small capitals), in leet
(`0` for o, `@` for a, `ph` for f), with its letters stretched ("fuuuck"),
with punctuation between them (`f.u.c.k`), spaced out (`f u c k`, `fu ck`),
and with characters the game does not draw (zero-width spaces, the menus'
`|` codes) between them. Each word may be found inside a name, at a word's
start, or only as a whole word, as fits it, and some words are never
hidden though a hidden one is inside them (Scunthorpe). `python3
tools/text_filter_terms.py --check "some text"` shows what would be hidden.

What it cannot catch: letters added into a word or its letters scrambled, new
spellings, a word split between two names or two lines, voice chat (mute a
player from the scoreboard, or set `audio.voice_volume` to 0), and pictures.
What you type is shown as you type it.

Your own words: `text_filter.txt` in the data root, with lines of `add
<word>` (hidden whenever streamer mode is on) and `allow <word>` (never
hidden), read when the game starts and when the settings change. The web
build's page draws its own list of mods, which is not filtered.

### Server monitor

The server monitor shows how a public game's host really behaves, from one
quiet guest, so a dip a player sees can be told apart: the host's, the way
between, or the player's own machine. `tools/server_monitor.py run` starts
the game headless in a folder of its own (its own HOME, saves and data
root) with `debug.network_test = "monitor:<listed name>"`
(`port/linux/game/net_monitor.c`), waits for it, and writes a report (JSON
and Markdown); `compare` puts reports side by side.

The monitor opens the Online Games screen, finds the game listed under
that name (the same name, else the same name in any case, else the one game
whose name holds it), and joins it as A on it does, once. It joins only a
game with no password, open to joins, of a version it plays, and with
`debug.monitor_free_slots` free after its own player (2 unless set, 1 at
least). Its player is named `debug.monitor_name` ("Chupa" unless set) and
plays nothing: no chat, and no input (this machine's gamepads, keyboard and
mouse never reach the game); the tool turns voice, profile sharing, map
downloads, the game list's reports and the lobby off. It leaves when
`debug.monitor_minutes` are up and the game under way has ended (20
minutes later at most), after `debug.monitor_games` games (it won't run
with neither), at once when the game has fewer free slots than it keeps,
and for good when the host drops it. The tool runs it once a server at a
time (a lock file), and not again on a server whose join failed or that
dropped it until it is told to (`--clear-failed`).

Nothing it writes names an address or a player. Games go by their listed
names (a player's own game, often named after the player, only counted),
and the server's lines by their channel, length and a hash: a line may
name players, so its text goes only to a local file beside the output, and
only with `debug.monitor_keep_text`; a report never has it. The game's log
reaches a report only as counts of what kind of line it was.

Every ten seconds a line of JSON goes to `debug.monitor_output`:

- the host's ticks as they arrived: new ticks a second, the gaps between
  them (mean, spread, largest, and counts by length), the ticks skipped,
  and the host's clock against this machine's;
- the corrections, by what they moved (this machine's own player, other
  players, vehicles it drives or not, AI), with how far and how many were
  snaps. The net health line's `corrections` counts all of these but the
  host's; its `own` count is this machine's own players alone;
- the distributed messages each way by kind, and the datagrams and bytes
  each way;
- every byte it read, from the join on: each game packet type (stream or
  datagram: the game's reliable connection is TCP), each distributed kind,
  the batches' framing, a layout's header bytes (44's checkpoint epoch),
  Delta Peer's, and each reason a message was dropped; what no layer took
  up is the report's "unaccounted" row;
- the server's lines, by how they came (Delta's chat, or the host's
  notices, OpenCE's servers' server messages, which a Delta client shows
  on its console), and the players' chat, counted;
- the players, the bots (on a dedicated server, players sharing a machine:
  its own plays no one; a player's game's split screen is not counted as
  bots), and how often the host told this machine of each;
- this machine's own frames (the longest, those over 50 and 100 ms): a gap
  in the host's ticks while every frame here was short wasn't this
  machine's;
- the warnings: kinds it doesn't know, messages too far from the host's
  clock, reordered ones, short ones.

## Map checks

The game reads a map's tags straight into memory and uses them as its own
structures: every pointer, count, index and enum in them is the map's, and
the game writes values into tags as it runs. So before anything reads a
map's tags, the port checks every tag against a schema of its group
(`game/tag_schema_*.c`, read by `game/tag_validate.c`), and each structure
BSP as it loads:

- Every block and every piece of data must lie in the tags (or the BSP) and
  overlap no other. Otherwise the game refuses the map.
- A block with more elements than the game has room for is cut to the
  maximum. A tag reference that is not a tag of the right group becomes
  none. So do an index past its block and an enum past its values (or they
  become 0, where the game cannot take none). A string gets its terminator.
  Values that the game sets as it runs are reset.
- Checks that the schema cannot express run last: the BSPs' and the models'
  graphs, vertex and index buffers, and indices into other tags.

Custom Edition and HaloMD maps go through the same checks as their tags
load, in Halo PC's layout (`game/tag_schema_pc.c`): its own groups
(gbxmodels and a few the Xbox has no tags of) before the Xbox's, which Halo
PC's tags share. Their resources' tags are checked with them, after the
repairs and before the conversions, and each BSP before its vertices are
compressed. Halo PC's retail tools left some blocks overlapping others.
In both kinds of map those are checked as their own, as HaloMD does, or
made empty where the check would write over another tag.

Each correction goes to `debug.txt`. The game's own maps need none.
`build/linux/map_validate [--strict] map.map...` runs the same checks on map
files without the game, and `tools/test_linux_port.py` runs it on the maps
in `assets/maps`. `map_validate --fuzz <runs> map.map` changes a few words
of the tags at random in each run. The checks must not crash or hang, and a
map that they let through must need no more corrections.

When a Halo PC map is refused (its file cut short, its tags damaged, or
not a cache file of its family's version), the port also hashes the file
and says whether the file is the one it should be: a hashed name
(`<name>_<hash>.map`) says which, and in a game the host's version of the
map does. So the console and `debug.txt` say either that the file is
damaged or another version (delete it, and the next join downloads it
again) or that it is intact and the map itself is refused. A client joining
a game on such a map leaves it with that message in the main menu's error,
instead of the damaged disc error and a restart. A dedicated server opens a
playlist's map before it hosts it: a map that is missing or refused is
skipped, and the log and `sv_status` say why, instead of the server stopping
on the damaged disc error. `sv_map` checks a Halo PC map first, without
closing the map being played, and says why it refuses one; OpenCE's `halo
--server` checks its `server.rotation` entries and its `sv_map` the same way.

Some Halo PC maps have flaws Halo PC's engine let through, and the port takes
them as it did: a model part that names a shader past its model's (left from
a shader the tag no longer has: bigass_v3's oak tree, cmt_snow_grove_v2) is
not drawn, and an animation of more nodes than its object's model (an
overlay, a replacement, a device's) is skipped (hydra_4's flag, tactics).

A map's scripts can call only the script functions that a map needs (the
allowlist in `hs/hs.c`). They cannot call the functions for files, the
saved state of the game, the console, debugging or cheats. A script that
calls one does not run. The developer console can call every function.

Defensive checks stay in the game code too. An index into a tag block, the
tags or a tag's data that is out of range gets zeros (`tag_empty_data` in
`tag_files/tag_groups.c`), not other memory.

A map's name must be its file's: the cache file slots are found by the name
in the map's header, so a map file whose header names another map (a
renamed one) is refused, not copied again for ever. The `loading.tga` (or
`xbox_loading.tga`) a map pack may put in the maps folder, shown with
`display.xbox_loading_picture` on, is read only if it is an uncompressed 24-bit
picture of 320 by 240, the loading screen's texture. No disc has it as a
file: the retail `default.xbe` holds the picture (the Halo ring and
LOADING...) as runs of 4-bit greys, and importing a disc
(`src/xiso.c`, `tools/xiso_extract.py`, which also takes it out alone with
`--loading-tga`) writes it as `maps/loading.tga`. Without one, the loading
screen's light sweeps over clouds the game makes (`interface/progress_bar.c`).

A checkpoint (`savegame.bin`, in the profile's folder) and a core are
images of the game state's memory: with the data arrays' pointers to their
elements, the objects' memory pool's blocks and the references to them, and
the caches' procedures. Before one is taken, each of those is checked
against what the game made at startup (`game_state_image_accept` in
`saved games/game_state.c`): an image that does not match (a damaged or
crafted file) is refused, and the level starts over.

The HUD now stores 64 script nav points per local player. Checkpoints and
cores saved with the four-point limit have a different allocation layout
and cannot be loaded. The co-op host's lists for resending these markers
are outside the saved game.

The game state also holds the console's syntax and text, which the threads a
checkpoint saves can still use (about 900 KB, `hs_console_state.inl`, added
with the MCC maps): the checkpoints and cores of the builds before it have
another layout and are refused. A checkpoint whose script threads cannot be
saved with their syntax is not taken; the one before it is kept.

The 64-bit builds' game state is 1 MB larger than the 32-bit builds' (its
CPU part 0x14C0000 bytes, `halo_port_capacity.h`), for an MCC map's script
threads and checkpoint slot: a 64-bit build's checkpoints from before
2026-11-12 are of the smaller size and are refused (their checksum fails),
and the level starts over.

## What operates

| Area | Status |
| --- | --- |
| Game code | Every C file of the game that the build compiles (the `game` set of `tools/modules.txt`). The changes are in "Game source changes". |
| Graphics | Direct3D 8 on OpenGL 4.5 core through SDL3 (`src/d3d8_gl.c`). The port translates the NV2A vertex shaders and register combiners to GLSL; the fixed-function pipeline, which only the loading screen uses (`SetVertexShader` with 0), is a vertex shader of the port's, the positions transformed by the world, view and projection matrices before the draw. The loading screen also reads the front buffer (`GetBackBuffer` with -1), the frame before, whose blur makes its light's trails: a 640x480 render target that takes the middle of the frame once the loading screen has drawn it. It decodes all the Xbox texture formats. The vertex and index buffers come from a GL copy of the Xbox memory. |
| High-res HUD | The HUD is drawn from high-res assets: redraws at 8x the size of the maps' bitmaps (4x for the largest), in `port/assets/hud`. They cover the meters, counters, panels and their outlines, the motion sensor, reticles, waypoints and scopes, but no bitmap with English text. `tools/hud_assets.py` makes them from the SVG redraws (the weapons' reticles from those of the PC HUD sheet that match the Xbox's exactly, the sniper rifle's 2x and 10x set in Overpass), and the build embeds them in the executable. When the game uploads one of those bitmaps, `src/hud_hires.c` gives the high-res texture in its place, if the bitmap's pixels are those of the English maps: another language's maps keep their own. The game sizes and places the HUD from its tags as before. `display.high_res_hud = false` turns this off. |
| High-res text | The menus' and HUD's text is drawn with Cyborg Interface Gothic (`port/assets/fonts`, by fizzy, SIL Open Font License) in place of the maps' bitmap fonts, which are Interstate. `src/text_hires.c` rasterizes each glyph with stb_truetype (`port/third_party/stb`) at the resolution the game draws at, into an atlas that a placeholder bitmap of the game stands for. The game lays the text out from its font tags as before. The menus' titles (the screens' headers and the main menu's items) are pictures of text in the maps, so they are drawn as the high-res HUD is: `tools/title_assets.py` sets each one again at 4x the bitmap's size over its own plate or glow, in two sets (`display.title_font`): in Chupathingy Titles, Aaron Summers' public-domain Halo Classic Title, a recreation of the maps' commercial title typeface (`tools/title_font.py`), each letter placed where the map's letter is, in `port/assets/titles`; and in Cyborg Interface Gothic, the text moved and tracked as a whole to cover the map's, in `port/assets/titles_cyborg`. The postgame carnage report's title is set over a hand-made SVG redraw of its panel (`port/assets/titles/svg`) instead. `display.high_res_text = false` turns it off. |
| Anti-aliasing | Off unless `display.anti_aliasing` is set (`src/d3d8_gl.c`, `src/xgpu_post.c`). FXAA (written in the port) and SMAA (`port/third_party/smaa`, MIT licensed, at its HIGH preset, compiled as GLSL) are passes over the 3D view of each window, after the lens flares and before the HUD and the menus (`render/render.c`). Their programs are built when the setting is chosen. Supersampling draws the render targets the size of the screen at two times the resolution in each direction, and the display blit scales them down. Multisampling draws the back buffer and its depth buffer into multisampled renderbuffers, and with them any target that is drawn together with one of them (a mirror's view, in the secondary target with the back buffer's depth buffer), so that the attachments of a framebuffer are all multisampled or none is. A target's pixels are resolved into its texture before something reads the texture (as a texture, or at the display blit). Visibility tests count samples, divided by the samples of a pixel. An alpha-tested surface (foliage, grates) covers the samples of a pixel in proportion to its alpha past the reference (`gl_SampleMask`, not on Android). |
| HDR | Off unless `display.hdr` is set (`src/d3d8_gl.c`, `src/xgpu_post.c`, `src/xgpu_tone_map.h`; the bgfx renderer's in `src/d3d8_bgfx.inl`). The back buffer's texture, and its multisampled renderbuffer, is `GL_RGBA16F` (bgfx: RGBA16F), with the same depth buffer. The game's pixel shaders give colours from 0 to 1, as the NV2A's register combiners did, so the light past white comes from blending, which a floating-point target does not clamp; a frame whose draws add no light past white is the SDR frame, value for value. The draws the game's code marks as glows (`halo_hdr_draw_kind`: the first-person weapon's own displays and additive parts, a flashing HUD meter and the motion tracker's blips, and the light of the world: a transparent shader the map gives radiosity power, a plasma shader, a light's volume) are brightened past white toward a ceiling where they are bright (1.75, 1.5 and 3 times white's light). The tone mapping pass is a pass over the 3D view of each window, before the anti-aliasing (`render/render.c`): it takes each pixel from gamma 2.2 to linear light, multiplies it by `display.hdr_exposure`, applies the curve, and returns to gamma 2.2. It writes the colour only, since the game keeps its own data in the alpha. The display blit becomes a draw that clamps to 1, or, in a floating-point window, gives scRGB (linear light, paper white at `display.hdr_paper_white`); bgfx's blit encodes PQ for its HDR10 swap chain, and so does the overlay drawn over it. The settings are read between frames; a change of `display.hdr` makes the back buffer again in the other format. The OpenGL path and the curves are hkmodd's, from OpenCE's pull request 280 (before its license changed); the glows and the paper white in nits follow erin.cena's and g0atbutt's HDR in OpenH1, with the OpenH1 team's permission. |
| Sound | Xbox DirectSound on SDL3 audio (`src/dsound_sdl.c`): PCM and Xbox ADPCM, mixed at 48 kHz in stereo, 5.1 or 7.1, with volume, pitch, mix bins, distance, pan, occlusion, obstruction, the Doppler shift (`audio.doppler`) and sound cones, as DirectSound had them. On stereo, Headphone 3D renders the 3D sounds for headphones (`audio.hrtf`, the Xbox's HRTF in `src/dsound_xbox_hrtf.inl`). On surround the game gets the AC-3 speaker setting of the Xbox and sends its 2D sounds to the center and back speakers, 3D sounds pan across the front and back pairs (and the sides on 7.1), and the reverb plays from those speakers. The game sends nothing to the LFE channel. |
| Input | XInput on SDL3 (`src/xinput_sdl.c`): keyboard, mouse, gamepads with rumble, and the debug keyboard for the console. |
| Files | The Win32 file functions and the MSVC file functions on POSIX, with the translation of Xbox paths. |
| Threads | Threads, events, mutexes, critical sections, interlocked operations and alertable waits. |
| Memory | The port reserves the Xbox memory at `0x80000000`. Thus the game gets the fixed addresses that it expects. |
| Saved games | The Xbox `UDATA` layout, with SHA-1 signatures. |
| Networking | Winsock on BSD sockets. System link on a local network and on the internet. |
| Bink video | Decoded with FFmpeg behind the Bink calls the game makes (`port/linux/src/bink_ffmpeg.c`), from the disc's `bink/` folder (`d:\bink\*.bik`). The build makes its own static FFmpeg for its target (`tools/ffmpeg_build.py`; `configure.py --without-ffmpeg` leaves it out), LGPL only, with its license in THIRD-PARTY-NOTICES.txt. A map pack's own movie plays before the game's (`map_pack_menus_movie_path`; the order is in [docs/maps.md](../../docs/maps.md#xbox-map-packs)). A missing or unreadable movie is skipped, as on the Xbox. |

## How the port operates

### The compiler

`tools/linux_build.py` compiles the game with clang and these options, which
give the ABI of the MSVC compiler:

- `--target=i686-linux-gnu`: 32-bit x86.
- `-fms-extensions`: the MSVC extensions.
- `-fshort-wchar`: 16-bit `wchar_t`.
- `-malign-double`: 8-byte alignment of 64-bit members.
- `-fcommon`: tentative definitions, as in C89.

glibc gives only ISO C (`__STRICT_ANSI__`). Thus POSIX names, for example
`random`, do not conflict with the names of the game.

These files supply the MSVC functions that clang does not have:

| File | Contents |
| --- | --- |
| `include/halo_linux_prefix.h` | The first header of each file: the architecture macros of the SDK, MSVC `__inline`, SEH keywords, `__declspec(selectany)`. |
| `include/` | Headers that add MSVC names to the C runtime headers. |
| `port/include/xdk` | The Xbox SDK declarations. The compiler reads this folder after all the other folders. |
| `tools/linux_msvc_semantics.py` | Makes a header that declares each struct tag at file scope, as MSVC does. It also makes the header inline functions weak, as the COMDAT functions of MSVC. `game/msvc_comdat.c` gives one external copy of each. |
| `include/halo_linux_winsock_names.h` | Gives new names to the Winsock functions of the SDK. Thus they do not link to the glibc functions with the same names. |
| `include/halo_linux_source_fixups.h` | Declares the port's functions that the game's sources call. |

`tools/linux_link_check.py` stops the link if a weak reference has no
definition. Without this check, the linker gives the reference the address
0.

### The platform layer (`src/`)

- The files `posix_*.c` use glibc. The compiler uses the ABI of the host
  for these files, because some glibc structures have a different layout
  with `-malign-double`.
- The other files include the SDK declarations through `platform.h`. Thus
  the compiler examines each definition against the SDK prototype.
- `src/halo_linker_common.c` gives weak storage for some globals of the
  January link, and for `fast_ftol_C`.
- `main/d3d_intimacy.cpp` reads a private structure of the Xbox Direct3D.
  The Linux build does not use this file. `src/d3d8_gl.c` gives
  `d3d_find_flipcount`.
- The build returns small structures and unions in registers
  (`-freg-struct-return`), as on Win32.
- The GPU driver cannot open the kernel's `trace_marker`
  (`src/posix_trace_marker.c`). SteamOS keeps kernel tracing on for its GPU
  performance captures (`gpu-trace.service`), and its Mesa then writes a
  marker for each traced driver function: on the Steam Frame, some 480,000
  writes a second, which took the game from the headset's 72 Hz to about
  50 frames a second. The Steam Deck runs the same service, but its Mesa
  (25.3, 32-bit and 64-bit) has no markers to write: there the refusal
  changes nothing (measured: the same frame times and power either way).
  `HALO_GPU_TRACE_MARKERS=1` lets the driver write them, to capture with
  gpuvis.

Before its presentation blit, `D3DDevice_Present` in
[`src/d3d8_gl.c`](src/d3d8_gl.c) restores the window's draw framebuffer after
looking up the source framebuffer. Creating a source entry binds both read
and draw targets; without restoring the draw target, the first presentation
can blit the back buffer onto itself. Loading-screen draws can create that
entry earlier and mask the defect when saved map caches are absent.
The [presentation regression](../../tools/harness/tests/test_present_framebuffer.py)
covers new, reused and changed source framebuffers, HDR presentation and its
blit fallback. This fixes the binding defect found during
[GulchCE issue #80](https://github.com/chestahh/GulchCE/issues/80), but does not
establish the cause of the reported persistent Android geometry loss.

### Consoles and other devices

The console ports and the Steam Link build this same platform layer from
their own repositories ([docs/building.md](../../docs/building.md#console-ports)).
The shared code never tests a console's name. It tests capabilities that a
port turns on: `include/halo_console_features.h` (what a console asks of
the platform layer) and `include/halo_port_features.h` (the desktop's
extras a console leaves out, or adds). Each switch is described there.

The Steam Link (2015, Delta platform 19) uses these, among others:

- `HALO_CONSOLE_GLES2`: the renderer's OpenGL ES path on an ES 2 context,
  which the port fills out to the ES 3 that the renderer uses.
- `HALO_CONSOLE_LIGHT_AUDIO`: linear resampling and no reverb by default,
  for its one slow core.
- `HALO_CONSOLE_HUD_ON_DEMAND`: the high-res HUD's pictures decoded when
  first drawn, for its 256 MB.
- `HALO_CONSOLE_PERFORMANCE_MODE`: a lighter picture that the player
  switches in the game (F9, or Back and down on the d-pad).
- `HALO_CONSOLE_CACHE_SCREEN` and `HALO_CONSOLE_SETUP_SCREENS`: the port's
  own screens for the first start, the map import and updates, on a TV.
- `HALO_CONSOLE_APP_CERTIFICATES` and `HALO_CONSOLE_CONFIG_IN_DATA_ROOT`:
  its own certificate bundle for updates, and `config.toml` in the data
  folder.
- `HALO_PORT_UPDATE_PLATFORM`: updates from Chupathingy's releases, as
  `chupathingyce-<platform>-release.zip` in the signed `updates.json`. A
  release is offered only once it has that zip.

Custom Edition maps on a console (`HALO_CUSTOM_EDITION` with the port's
hooks):

- `HALO_CONSOLE_CE_BITMAPS`: a Custom Edition map's bitmaps are made the
  console's as they are read (`platform_ce_bitmap_loaded`); a HUD meter
  whose bitmap keeps Halo PC's channels (`platform_ce_meter_in_pc_channels`)
  is read from them by the meter shader.
- `HALO_CONSOLE_CE_SHARED_TAG_CACHE`: a console with no room for a second
  tag cache lends its own to the map while it plays (the `platform_ce_*`
  hooks).
- `HALO_CONSOLE_MAP_BROWSER`: the console's own Map Browser, under ONLINE
  GAMES.

The original Xbox shows only the disc's loading picture, not Chupathingy's
(`HALO_CONSOLE_NO_LOADING_PICTURE`). The Xbox 360 and the Wii U show the
disc's picture when the maps folder has it, and Chupathingy's when it
doesn't, as the desktop builds do.

### Game source changes

Five files of the game have changes for clang. These changes do not change
the MSVC objects: a comparison of all 612 C objects showed no difference in
code or data.

| File | Change |
| --- | --- |
| `cseries/cseries.c` | The naked function `stristr` uses `[ebp+8]` and `[ebp+12]` for its parameters. |
| `bitmaps/bitmap_drawing.c` | `*((word *)p)++` is now `*(*(word **)&p)++`. |
| `rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.c` | `&(T *)x` is now `(T **)&x`. |
| `hs/hs.c` | Local prototypes that did not agree with `ai_script.h` are removed. |
| `units/vehicles.c` | The local prototype of `unit_update_animation` uses the type of `units.h`. |

`math/real_math.h` had a copy of `plane2d_from_points` that did not agree
with the function in `effects/decals.c`. clang used the copy, and parts of
levels were not visible. The copy now agrees with the function.

Other changes:

| File | Change |
| --- | --- |
| `scenario/scenario.c` | The BSP connection tables have names, not MSVC offsets. |
| `rasterizer/xbox/rasterizer_xbox_environment_fog.c` | A local pointer gets its value from the file-scope array with the same name. |
| `game/player_control.c` | The mouse aims the player on controller 1 directly. |
| `game/player_control.c` | `dualsense_game_update` (`game/dualsense_game.c`) runs after local input, including menus and dead players, and requests feedback from the weapon, physical action mapping and gameplay state. Map initialization/unload calls `dualsense_game_reset`; the saved-game before-load callback resets checkpoint history too. See the [DualSense walkthrough](../../docs/reading/dualsense.md). |
| `game/player_queues_new.c` | When a client machine's input stops arriving, its player stands still but keeps its one-shot buttons (flashlight, action, equipment, reload) pressed. Holding them does nothing. If they were released, each one still held when the input comes back would fire a second time. |
| `sound/game_sound.c` | The game calculates the obstruction of each sound one time for each tick, not for each frame. |
| `effects/player_effects.c` | A camera shake or impulse is drawn as the first frame after a tick made it by every frame until the next tick, as the Xbox drew it for the tick: its full scale showed only on that first frame, an eighth of the tick at 240 frames a second, so firing shook the view a fraction as much, and the assault rifle's short kick hardly at all. |
| `camera/camera_scripting.c` | A cut the scripts make (a camera point set at once, unless the camera is at it already, an animated camera started, the scripted camera turned on or off, a first-person or dead camera) tells the frames' interpolation (`render_interpolation_cut`), which draws that tick's camera and objects as they are, not mixed from the shot before (`display.interpolation`). |
| `camera/observer.c` | The camera's turns however small are made and measured (`observer_apply_rotational_displacement`, `observer_rotation_vector_from_matrices`). The observer, which the port moves every frame drawn, turns the camera a step a frame toward where it is to look; `normalize3d` calls a vector of less than 0.0001 none, so at thousands of frames a second a slow turn's steps were not made and a turn left of less than 0.0002 was taken for none: the main menu's camera moved but never turned. |
| `sound/sound_manager.c` | Music and scripted dialogue keep their channels when effects fill a pool. Other sounds, including ordinary unit combat chatter, retain their class priorities and distance tie-breaks (OpenH1 issue 1125). |
| `sound/sound_preferences.c` | Larger channel pools accommodate replacement sounds that share music's stereo format. Android and web use smaller budgets; these are allocation limits, not measured device performance guarantees. |
| `sound/sound_definitions.c`, `sound/sound_definitions.h` | Sound ranges can choose from up to 256 variations. Extra played bits are kept outside the tag, reused when mod ranges retire and reset on map changes. Allocation failure temporarily limits a pick to the first 32 without changing the tag; ranges of 32 or fewer keep their original picks and random-seed progression. See [sound channels and variation selection](../../docs/reading/audio_channels.md). |
| `sound/sound_manager.c`, `camera/observer.c`, `camera/director.c` | (OpenCE's; in this fork, the consoles' only: the desktop builds take the observer's velocity over a tick, ChupathingyCE's `observer_get_tick_velocity`, for its mixer's Doppler shift) The listener's velocity, which the Doppler effect takes, is the game's velocity for the camera's position as if it were fixed to the unit the camera follows (`director_get_followed_unit`, `object_get_point_velocity`), as the sounds on that unit get theirs, so that they cancel exactly, from a chase camera too, even through a network client's corrections and a turret's swing, and swinging the camera round adds nothing. With no such unit (a cinematic's camera, a flying one) it is measured from how far the focus moves from one tick to the next (`listener_measure_velocity`, `observer_get_focus_position`), and none across a jump of more than 10 world units a tick. The observer's velocity, which the game gave, is a tick's motion divided by a frame's time on the native ports, several times too fast at a high frame rate, and zero while a cinematic forces the camera, so that sounds moving with the camera rose in pitch. |
| `sound/sound_manager.c`, `sound/sound_dsound_xbox.c` | A stereo sound in the world, panned towards where it is, is shifted by the Doppler effect as a mono one is: the game gives the mixer how fast it comes towards the listener (`dsound_port_set_channel_stereo_position`). The Xbox played stereo sounds flat; panned, without it, a Pelican's wind held its pitch while its engines' changed. The mixer applies it only with `audio.stereo_doppler`, off by default. |
| `sound/game_sound.c`, `objects/objects.c` | A sound on an object moves as the point it is attached to does, with the spin of the object it rides (`object_get_point_velocity`), not only as the object's centre does, for the Doppler effect. The listener's velocity has the spin in it: without the sounds' too, a vehicle's own engine rose and fell in pitch for whoever rode it as it turned. |
| `sound/sound_manager.c` | A track of a looping sound that is gone stops, even in the millisecond it started (`refresh_sound`). The Xbox never drew three frames in one millisecond; the port can (the null renderer, no frame limit), and then read the deleted looping sound and crashed. |
| `cseries/errors.c` | `debug.txt` stays open between lines. A line that is the same as the line before it is counted, not written again (`last line repeated N times`), and so is one of the last four lines said again within 5 seconds (`(the line "..." was said N more times)`, told when the line comes back after 5 quiet seconds, when another line takes its place, before a line starting with `EXCEPTION`, when the game quits, or every 1000). A line starting with `EXCEPTION` is always written. At 64 MB, `debug.txt` becomes `debug.old.txt` and a new `debug.txt` starts. |
| `effects/contrails.c` | Contrail points age a tick at a time, on the first frame after each tick, as on the Xbox, where each of a point's states lasted at least a frame: a Shade's or a Spirit's points (states of 0.01, 0.05 and 0.005 seconds) lived 133 ms there, and about half that aged each frame at 240 frames a second. They are made and aged by the ticks' own time, a 30th of a second each, as the Xbox's frames were, not by the frames' time since the last tick (four or five frames' at 144 frames a second), which made a short trail's fades change from tick to tick: a far plasma turret's trail flickered. A point's physics and fades therefore step once a tick, not on every frame, as on the Xbox. |
| `networking/`, `game/`, `interface/`, `bungie_net/network/` and the pools of objects, effects and sounds | The system link limits and the memory for them. |
| `game/`, `objects/`, `units/`, `networking/` | The distributed netcode. Refer to `NETCODE.md`. |
| `units/units.c` | When a unit readies a weapon, a current weapon it does not carry is cleared, not put away (`unit_ready_desired_weapon`). On a co-op client, the current weapon can be one the host's updates already took away, and putting it away would detach it from a parent it does not have. |
| `cache/cache_files.c` | When a map's tags load and unload, the port finds the bitmaps that the high-res HUD replaces (`game/hud_hires_tags.c`), adds the tags of the menus to the menus' map (`game/menu_tags.c`), and plays the mods' tags (`game/mods.c`). |
| `cache/xbox_sound_cache.c`, `cache/xbox_texture_cache.c` | The samples of a mod's sound are copied from memory, and the pixels of a mod's bitmap read from its file and laid out for the hardware, at once (`game/mod_sounds.c`, `game/mod_bitmaps.c`); a mod's linear bitmap need not have rows of whole steps of the pitch; a mod's bitmap is not drawn in Halo PC's layout on a Custom Edition map, and is sampled in Halo PC's channels where the map draws it as a multipurpose map or a HUD meter (`mod_bitmaps_channel_order`). |
| `hs/hs.c` | The console's `mods_reload`, `mods_enable` and `mods_list`, which a client may run too. |
| `ai/action_vehicle.c` | On Custom Edition maps, AI can take a seat in any unit a script sends it to, bipeds included, as on Halo PC (`ai_scripting_go_to_vehicle_internal` accepts any unit). On Xbox maps, only vehicle seats. |
| `hs/hs_runtime.c`, `hs/object_lists.c`, `units/units.c`, `objects/scenery.c` | A script that holds an object or a list that no longer exists gets none, not a crash: a global, a function's result or an argument with a deleted object's index is none, and walking a list passes over the objects that are gone. `list_count` still counts them. |
| `interface/ui_widget.c`, `interface/ui_widget_event_handler_functions.c`, `interface/ui_widget_game_data_input_functions.c` | The main menu is the PC version's from `port/assets/menus` (`display.menus`); the menus' widgets can call the port's functions (`game/menu_functions.c`) and send the PC version's custom activation event; the port's functions can tell a screen gone back to from one opened (the settings screens' changes kept while a page is open are shown only then); the widgets' memory is 256 KB, not 16 KB; the main menu and Multiplayer clear co-op's controllers, so that a gamepad going back to controller 1 is not a controller unplugged; the lobby's split screen players leave alone, and one who quits in game is not joined to the next game (`interface/player_ui.c`); the PC menus' map lists choose the Halo PC maps of the menus' map list (`game/ui_map_list.c`), and a Halo PC campaign map is hosted as network co-op. |
| `interface/player_ui.c` | Fast setup opens the pregame screen through the port's menus (the lobby), as `interface/ui_widget.c` does. |
| `interface/ui_widget.c` | After a won network co-op level, the host gets the same pregame screen as a client. Its START NOW starts the next level, which `network_game_server_port_cooperative_won` has already set up. The original shows the host the map select, which pauses the countdown and lists multiplayer maps. |
| `game/game_engine.c`, `game/game_engine.h`, `game/game_engine_slayer.c`, `game/game.c`, `game/aim_assist.c`, `game/players.c`, `objects/damage.c`, `objects/objects.c`, `units/units.c`, `items/weapons.c`, `saved games/playlist_profile.c`, `saved games/saved_game_files.c` | OpenCE's gametypes (`game/game_modes.c`, "OpenCE gametypes"): the gametype's PC options carry a mode and Hardcore with their options; the built-in ones are written after the Xbox's default gametypes; Infection's and Gun Game's game engines are Slayer's with their rules; SWAT's headshots, Hardcore's motion sensor, aim assist and restore of the killer; Infection's zombies' skulls, grenades, powerups, seats and melee. |
| `game/game_time.c`, `main/main.c` | With `debug.fixed_step`, a game of one machine runs a tick a frame, each frame taking a tick's time, so that it plays the same every time (`tools/stagekit`). |
| `input/input_abstraction.c`, `game/player_control.c`, `game/players.c`, `game/player_queues_new.c`, `units/units.h` | The keyboard and mouse's actions (`src/xinput_sdl.c`, `include/halo_keyboard.h`) join controller 1's game controls; their reload key reloads on its own, and their action key only acts (a control flag of the port's, sent with the player's action, stops the reload the controller's X falls back to). |
| `saved games/player_profile.h`, `interface/player_ui.c` | A sixth button layout, the Master Chief Collection's Bumper Jumper (`profile.button_preset` 5); then Custom (6: Controller Buttons' own layout, `controls.controller_layout`, the fork's), Fishsticks (7: zoom on the left trigger, melee on the right stick's button, grenade throw on the right bumper, crouch on B, grenade switch on the pad's left, which then does not move you) and Recon (8: the standard buttons with action and reload on the right bumper, grenade switch on the left bumper, flashlight on X). A layout the build does not know (a later build's) gets the standard buttons, not none, which moved start and back and stopped the game. |
| `sound/sound_manager.c`, `interface/hud.c`, `game/game_engine.c` | The music's and the other sounds' volumes; the HUD's and the scoreboard's settings are read again when Settings changes them. |
| `rasterizer/xbox/rasterizer_xbox_shadows.c` | With larger shadow maps (`display.shadow_resolution`), the blur's taps stay half a texel apart, and more passes widen it to cover the same part of the map as on the Xbox. |
| `rasterizer/xbox/rasterizer_xbox_screen_effect.c` | A screen effect's passes (a scope's zoom blur) cover the whole screen when it is drawn at more pixels than the Xbox's: each pass's quad, and its texture coordinates with it, is moved back by the half pixel of the game's 480 lines that the shader translator adds (`src/nv2a_vsh.c`). Without that, the first pixels on the left and top were never drawn, and the zoom's warp spread their stale contents into a dark band down the left and along the top of the blur. |
| `rasterizer/rasterizer_cinematics.c` | In split screen, a cinematic screen effect is drawn without its blur and video effect, which only work with one window. The original quits with a fatal error instead. |
| `rasterizer/rasterizer_lights.c` | Each lens flare's occlusion test has a slot of its own, kept while the flare goes on being tested, and the flare's visibility is read from there. The Xbox waited for each test at the start of the next frame, so the test at each place in the frame's list of flares was that flare's; the native builds read the counts two or more frames late, and as flares come into view and go out of it, a flare was read another's count, and a hidden one's put it out (the Pelicans' thrusters, a corridor's lights). A slot just taken gives the last flare's count while the GPU is behind or drops tests, so it is read only once a count of one of the new flare's own tests has come: the renderer numbers each index's tests and says which one a count is from (`xgpu_visibility_tests_ended`, `xgpu_visibility_test_counted`, `src/d3d8_gl.c`). A flare that finds no slot is tested where no count is read, and keeps its visibility. |
| `rasterizer/rasterizer.c` | The 128 KB of vertices of the debug display of a model's vertices are static, not on the stack: the compiler inlines the function in `render_model`, and the Windows build probed the stack a page at a time for every model drawn. |
| `render/render.c` | The 3D view of each window is tone mapped (`display.hdr`) and antialiased (`display.anti_aliasing`) before the HUD is drawn. |
| `render/render.c` | `render_initialize` reads the structure culling tests from `display.structure_culling`. |
| `models/models.c` | A model's size, which chooses its level of detail and whether it is drawn, is scaled as `display.model_detail` says (`halo_model_detail_scale`, `src/d3d8_gl.c`), and each permutation draws the level `game/model_detail.c` chooses from the model's (stock: the model's). |
| `models/models.c` | With `display.full_model_detail`, models are drawn with their most detailed geometry at any distance. |
| `interface/hud.c` | In multiplayer, players' names are drawn above their heads (`display.player_names`, `display.player_name_scale`). |
| `interface/hud.c` | The seconds left on a player's powerups (`display.powerup_timers`, `game/powerup_timers.c`). |
| `interface/progress_bar.c` | The loading screen is made by the CPU (`game/loading_screen.c`) and put over the back buffer (`src/d3d8_gl.c`): the Xbox drew it from its front buffer, through a texture made from that buffer's address, with no vertex shader, which the port's Direct3D does not have. |
| `units/units.c`, `objects/damage.c`, `game/game_time.c`, `game/game.c`, `saved games/game_state.c`, `render/render_objects.c`, `hs/hs.c` | With `display.ragdolls`, a body that dies and the blow that killed it are told to `../common/modes/ragdolls/game/ragdolls.c`, which steps the dead bodies' ragdolls after each game tick and lets them go on a new map or a checkpoint revert; the render finds a ragdoll in the cluster it lies in, and `game/render_interpolation.c` draws its pose. The console's `ragdolls` command (`ragdolls stats`). |
| `render/render_objects.c` | With `display.first_person_legs`, the unit a first-person view looks out of, which the game leaves undrawn, is drawn as its body below the view with the node matrices `game/first_person_body.c` makes (without what it holds or its widgets), and casts its shadow. |
| `game/game.c` | A level's load holds the loading screen for `display.loading_screen`'s seconds; the menus' accept skips the rest of the wait (`game/loading_screen.c`). |
| `interface/hud.c` | On a map whose globals have no multiplayer HUD bitmap (some Custom Edition campaign maps), no teammate marker is drawn. `hud_draw_player_name` already skips the player's name there. |
| `interface/hud_nav_points.c` | A map's scripts can keep 64 nav points on a player's HUD, not 4 (`include/halo_port_capacity.h`). A map that asked for more left the rest off. |
| `text/draw_string.c`, `interface/terminal.c`, `interface/virtual_keyboard.c` | Streamer mode's words are hidden in every string drawn or measured (`game/text_filter.c`), but in the console's line and the virtual keyboard's text being typed. |
| `objects/widgets/lightning.c` | A lightning's bolt keeps its shape through the frames of a tick and takes a new one with the next, as on the Xbox, which drew a frame a tick: its random offsets (its markers', its points' jitter, its texture's) were drawn each frame, so at high frame rates it took a new shape every frame and flickered several times as fast (the light bridges' lightning in Assault on the Control Room, 343 Guilty Spark's tendrils). The later frames of a tick draw it from the local random seed the tick's first started from, in each window of a split screen, and leave the seed as they found it. |
| `objects/widgets/flags.c` | A flag's cloth steps a tick at a time, as on the Xbox, not every frame (eight steps a tick at 240 frames a second held it eight times as stiff), and is drawn as far from where the frame that stepped it hung it as its first attachment marker has moved since, so that it stays on a running carrier's pole. |
| `rasterizer/rasterizer_text.c`, `text/draw_string.c` | Text is drawn from an atlas of the fonts' glyphs, rasterized at the resolution the game draws at (`src/text_hires.c`), when the font has every character of the string. Text can be drawn scaled about a point (`rasterizer_text_set_scale`), as the players' names are. Each glyph's advance is centred on the font tag character's, so the layout is the same, and a glyph is cut at a text box only where the font tag's character visibly was. |
| `interface/first_person_weapons.c` | The first-person hands are drawn with the unit's shield modifier shader, as its body is (`display.viewmodel_shield`). A first-person animation started without blending into it (a melee, the weapon readied or overheated) tells the frames' interpolation (`render_interpolation_first_person_cut`), which draws that tick's pose as it is, not mixed from the pose before (`display.interpolation`). |
| `render/render_objects.c` | An object's shadow map is centered where the frame draws the object between the ticks (`display.interpolation`, `render_interpolation_object_point`), as its model is drawn into the map, not where the tick left it: a fast vehicle (a Ghost) stood up to a tick's travel off its map's center, and the map's edge and corner fade cut its shadow's trailing side, flickering. |
| `objects/object_lights.c` | Glows the port lights itself (`shield_glow.c`): dynamic lights attached to an object's node, colored and sized each frame by their maker, drawn with a light definition the map has. |
| `objects/objects.c` | A structure bsp switched to forgets the cluster the scripts activate objects from (`object_pvs_set_camera`), which is the old bsp's: the players' pvs read that cluster of the new bsp, an assertion's halt where the new bsp has fewer clusters (d20's captain cinematic, `switch_bsp 4`, with one still set). Reloading the original BSP after a failed switch preserves its cluster. Object-based activation follows the object across a switch. |
| `scenario/scenario.c`, `rasterizer/rasterizer_lights.c` | A structure bsp switched to sees its lens flare markers anew (`rasterizer_lights_reset_for_new_structure_bsp`): their visibilities are kept by their index in the bsp, and the old bsp's markers at those indices had left theirs (a10's switch to the bridge carried 15 lit ones over), so a marker could be drawn behind a wall of the new bsp until its own occlusion test was read, some frames after a loading screen. |
| `render/render_objects.c`, `interface/first_person_weapons.c`, `rasterizer/xbox/rasterizer_xbox_plasma_energy.c`, `items/projectiles.c` | An overshield as `overshield_effect.c` draws it (`display.overshield_effect`): in its own color, its intensity full, its energy slower, faded above the height it has risen to; a hit on it plays the projectile's effect for an Elite's energy shield in place of its own (only the effect: the projectile's response is its own). |
| `render/render_objects.c`, `render/render_sprite.c`, `render/render.c`, `objects/object_lights.c` | Enhanced player shields (`display.shield_look`) use a copy of the plasma settings for each draw, and sprites the renderer makes itself, drawn with `build_sprite_from_bitmap`. Each frame uses one host policy for all views. Changing maps releases the sprites (`shield_look.c`). |
| `rasterizer/xbox/rasterizer_xbox_text.c`, `rasterizer/rasterizer_text.c` | The characters of a string are one draw, not a draw each (and a second for the drop shadow). The batch is drawn early before a character is cached and before the high-res glyph atlas starts over (`src/text_hires.c`). |
| `rasterizer/xbox/rasterizer_xbox_decals.c` | Decals drawn one after another with the same blend function and bitmap are one draw, with each decal's color in its vertices, not a draw each: a long fight leaves hundreds in view. Within a run of decals whose blend functions commute (multiply, add, min, max, reverse subtract), they are drawn by bitmap, so more of them share a draw. |
| `rasterizer/xbox/rasterizer_xbox_widgets.c`, `objects/widgets/light_volumes.c` | A light volume's sprites (a plasma bolt's glow, a couple of hundred) are one draw. |
| `rasterizer/rasterizer.h` | A frame holds 2048 transparent geometry groups, not 384 (`include/halo_port_capacity.h`): a co-op game with many added enemies asked for more, and the Xbox's pool drew the frame without the rest. |
| `objects/object_lights.c` | A flashlight not on a first-person weapon (your own with no weapon in hand, as another player's in a match) shines from the marker on the pose the frame draws (`render_interpolation.c`), not from where the tick left it, which stepped at 30 a second. |
| `structures/structure_render.c` | The structure's visible surfaces are put in order by a radix sort, not `qsort_4byte`: the same order. |
| `cache/cache_files.c`, `networking/network_client_manager.c`, `networking/network_server_manager.c`, `networking/network_server_message_handler.c`, `main/main.c`, `interface/interface.c` | Map sharing (`game/map_share.c`): a client that does not have the game's Custom Edition map asks the host for it instead of leaving, is not given time to precache it until it has it, and adds its players to a game in progress only then; the host gives the game's map its own name and its version (its hash's start), takes the requests from any machine in the game, lobby too, and does not drop a machine that downloads; the transfers run each frame, and their progress is drawn over the screen. |
| `cutscene/cinematics.c` | A scenario's titles (some Custom Edition maps show their name for the whole game) are not drawn over a menu, as the letterbox is not: the screen's overlays are drawn after the players' menus. On a screen wider than 640 columns, a title is moved so the edge it is justified to (its middle, if centered) keeps its place relative to the screen's sides, as on the Xbox's 4:3 screen: a right-justified chapter title ends near the right side, not short of it. |
| `tag_files/tag_groups.h` | `TAG_BLOCK_GET_ELEMENT` returns an element in the block without a call, and calls `tag_block_get_element_with_size` for anything else. |
| `interface/progress_bar.c`, `interface/ui_widget.c`, `rasterizer/xbox/rasterizer_xbox.c` | The loading screen's light sweeps over clouds the game makes when the maps folder has no `loading.tga`, and the rasterizer's caches of the device's states learn what the loading screen set (`rasterizer_forget_hardware_state`). The same screen covers the menus while a map downloads before its game is joined (`game/download_screen.c`, `maps.download_screen`): the menus go on behind it but take no presses, and B stops the download. |
| `cseries/cseries.h` | `DATUM_INDEX_TO_ABSOLUTE_INDEX` is cast to `long`, 4 bytes as on the Xbox. `UNSIGNED_LONG_MAX` does not fit in an `int`, so clang and gcc make every constant of cseries.h's enum of integer limits `long long`, `UNSIGNED_SHORT_MAX` too. Without the cast, the index takes 8 bytes in a printf-style call and shifts the arguments after it. |
| `game/players.c`, `networking/network_server_manager.c` | Bots (`game/bots.c`, `bots.count`): the lobby of a local Slayer game takes the bot players, each the one player of a machine of its own that no real machine is, and every tick their actions come from `game/bots.c` instead of their empty queues. Nothing changes in a system link or internet game. |
| `input/input_xbox.c`, `physics/collision_usage.c` | The clock is read only for a button held, and for collision tests only when their times are shown: a read of the clock is slow in a browser. |
| `main/main.c`, `interface/hud.c`, `interface/hud_unit.c`, `interface/hud_draw.c`, `game/game_engine.c` | The text chat of network games (`game/network_chat.c`): its keys are read each frame, and the debug keys are not while a line is typed; each view's HUD draws its lines, above the motion sensor, whose place the HUD notes (the left of the last picture drawn); the scoreboard's menu has Mute voice and chat, and the host's Mute for everyone. |
| `main/main.c`, `cutscene/cinematics.c`, `saved games/game_state.c` | While a cutscene can be skipped and the checkpoint its skip goes back to is taken, another checkpoint waits until the cutscene can no longer be skipped (`cinematic_skip_stop`) as one that is not safe would: a `game_save` gives up after as many ticks, a `game_save_totally_unsafe` at once, and a skip lets go of it. A map's script that saves every so often (Mercury Rising's `passive_saving`, a50's and b40's `general_save`) replaced the skip's checkpoint with one partway into the cutscene, and the skip played the rest of the cutscene again. |
| `sound/game_sound.c`, `physics/collisions.c`, `physics/collisions.h` | A sound's wall test asks only whether something is in the way (`collision_port_test_vector_blocked`), as a ray tracer's shadow and occlusion rays do, and ends at the first hit: a ray blocked by the level tests no objects, and among objects it ends at the first that blocks. Each sound is tested as often as before and its answer is the same; the nearest hit, which the sound never used, is no longer looked for. In a 32x co-op crowd on Assault on the Control Room, a sound's test took about a quarter less time with this and per-type cluster lists of objects together (1.24 to 0.92 microseconds on average, over about 48,000 rays in each of two runs each way). |
| `math/real_math.h` | `square_root` takes the root in single precision, one instruction on every port (`__builtin_elementwise_sqrt`; the double root, as before, where the compiler lacks it), not of the float as a double rounded back: the same bits for every float (a double carries more than twice a float's precision), without two conversions and the slower double root. `sqrtf` would not do: on 32-bit Windows it can be a call into the C runtime. |
| `main/main.c` | The talking timer (`game/talking_timer.c`) runs each frame. |
| `game/game_engine.c` | Halo PC's countdown of a time limit's end (`display.time_remaining`): each local player's HUD messages get `20:00 Remaining`, `15:00 Remaining`, `10:00 Remaining`, each minute from `5:00 Remaining` to `1:00 Remaining`, ` :30 Remaining`, then ` :05 Remaining` to ` :01 Remaining`, the game's time string and `ui\multiplayer_game_text`'s ` Remaining`, as the scoreboard's title has. |

The x86 inline assembly of the game is replaced by C. Thus the compiler
can optimize that code for each processor:

| File | Assembly | Replacement |
| --- | --- | --- |
| `cseries/cseries.h` | x87 `fistp` (`fast_ftol`) | `__builtin_rint` |
| `bitmaps/bitmaps_inlines.h` | x87 conversions | C conversions |
| `math/matrix_math.c` | SSE `matrix4x3_multiply` | a C loop |
| `effects/decals.c` | an x87 conversion | a C conversion |
| `cseries/profile.c` | `rdtsc` | `QueryPerformanceCounter` |
| `cseries/cseries.c` | naked `stristr` | a C `stristr` |
| `cseries/stack_walk_windows.c` | a read of EBP | `__builtin_frame_address` |
| `interface/hud_draw.c` | a read of `[ebp+4]` | `__builtin_return_address(1)` |
| `bink/bink_playback.c` | `int 3` | `__builtin_trap` |

The x87 control and status words (`_control87`, `_statusfp`, `_clearfp` in
`src/msvc_crt.c`) use `fenv.h`. On Android, they use the FPCR and FPSR. In
the web build, the control word is only remembered.

The web build's changes (`HALO_WEB`: the main loop runs one iteration for
each of the browser's frames, the cache thread starts at a function of
`CreateThread`'s type, `debug.txt`'s lines go to the page's log) and the
declarations given their definitions' types, which WebAssembly needs, are
listed in "Game source changes" in [../web/README.md](../web/README.md).

The [Doppler audio walkthrough](../../docs/reading/audio_doppler.md) explains
listener motion, camera-cut resets and pitch limits.
