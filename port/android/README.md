# Android

The Android download is the native 64-bit build: see "The native 64-bit
build" below (`ninja android64_apk`). The rest of this page starts with the
older build, which is no longer released.

`ninja android` builds the game for 64-bit ARM Android (arm64-v8a).
`ninja android_apk` makes an app from it:
`port/android/app/build/outputs/apk/debug/app-debug.apk`.

The older build shows its graphics with OpenGL ES 3. (The 64-bit app draws
with bgfx on Vulkan by default: refer to "Graphics: OpenGL ES and Vulkan".)
It plays sound through SDL3 (AAudio). It accepts input from game controllers, for example a PlayStation
5 DualSense on Bluetooth, and from the touchscreen (refer to "Controls").
The app needs Android 9 (API 28) or later. It operates on 64-bit-only
devices, for example the Pixel 9 Pro XL, and on Wear OS watches (refer to
"Wear OS", experimental).

The Android build uses the platform layer of the Linux build
(`port/linux/src`). Refer to [port/linux/README.md](../linux/README.md).
Physical mice use the same control bindings. While playing, the mouse is
captured: Android's pointer hides and its relative movement aims without
stopping at the edge of the screen. In the menus and the scores after a game
the capture is released, so the pointer shows again. F12 releases or
captures it by hand.

## Importing MCC packages

Quit the game, then long-press its launcher icon and choose **Import MCC maps**.
The first-run game-data screen also has an import button. Copy a complete Halo 1
Workshop package from your computer to a selectable folder (for example Downloads)
or a ZIP on the phone. Select **Workshop package**, then **Choose folder** or
**Choose ZIP**. Keep `ModInfo.json`, `CampaignInfo.json`, the mission JSON files
and maps together. Steam is not needed on Android.

Keep the supplied PNG previews too, including `assets` when present. Folder
and ZIP imports preserve these images and their relative metadata paths.
MCC level panels automatically use `Images.Large`, falling back to
`Images.Thumbnail` or the question-mark picture. The image fits inside the
existing thumbnail box in each menu style. Supported PNGs are 8-bit RGB/RGBA,
non-interlaced, at most 2048 by 2048 pixels and 8 MiB per file; other encodings
keep the placeholder. See [MCC previews](../../docs/reading/mcc_level_previews.md).

The importer defaults to the Workshop ID as its destination folder; an optional
name can use letters, digits, spaces, underscores and hyphens. It checks package
paths, metadata, campaign completeness and MCC cache headers before offering
installation. It copies the package's maps into `mcc_maps/<package>`, retaining
metadata subfolders and writing `workshop_id.txt`. Folder and ZIP inputs share
the same importer. Android document URIs are read as streams through the system
picker, with no broad storage permission.

Use the shared-resource modes separately: singleplayer requires `bitmaps.map`;
multiplayer requires `bitmaps.map` and `sounds.map`. Select one resource set at a
time. These are installed under `mcc_maps/_shared/singleplayer` or `multiplayer`.
The engine performs its normal full map/resource validation when loading; an
importer's header check does not establish full gameplay compatibility.

An existing destination requires explicit replacement confirmation. New files
are staged outside `mcc_maps`; a failed publish restores the old package. An
interrupted replacement is recovered at the next import. Cancellation removes
staged files, and installed Xbox/CE maps and game saves are preserved. Imports
are serialized and the activity refuses to import while the game process runs.
Limits are 4,096 files, 16 GiB total, less than 2 GiB per map, 256 KiB per JSON
file and 64 declared campaign missions. Hub/flashback mission kinds are refused.

Start the game after importing. **Campaign Missions** uses the package's mission
order and advances to the next mission. It is on by default. If you previously
turned it off, enable it under **Settings > Network Setup > Map Sharing > MCC Packages**.
**Collection Folders** can group identified imported
packages without Steam. See [MCC packages](../../docs/mcc_maps.md) for desktop
discovery, resource rules and compatibility limits.

The archived [Android importer test](https://github.com/chestahh/GulchCE/blob/1db929c5e34101a45f644436e031016b5584c7bf/tools/test_mcc_android_importer.py)
compiles and runs the actual Java core with
JDK 17+, including failure rollback, cancellation, malformed metadata, path
traversal and legacy/save preservation. These checks do not exercise an Android
document provider or establish on-device rendering compatibility. This wider
test is not included in the focused upstream regression subset.

## Requirements

You do not need the Xbox SDK. You need the tools of the Linux build (Python,
ninja) and these items:

- A clang with the `arm64_32` target, for example the clang of the system.
  The option `--android-guest-cc` of `configure.py` selects a different
  compiler.
- The Android NDK. `configure.py` looks for it in `ANDROID_NDK_HOME`, then
  in `$ANDROID_HOME/ndk`, `~/Android/Sdk/ndk` and `/opt/android-sdk/ndk`.
  The option `--android-ndk` selects a different NDK.
- CMake, and a JDK 17 or later for Gradle.
- A network connection for the first build. `configure.py` downloads musl
  1.2.5 and SDL 3.4.16 to `build/android/third_party`. Gradle downloads the
  Android Gradle Plugin.

On Windows, build in WSL2 (Ubuntu 24.04). The Android build does not run
on Windows itself. Enter
`wsl -d Ubuntu -- bash tools/wsl_setup_android.sh` one time: it installs
the tools and the Android SDK and NDK in WSL (apt asks for your
password). Then enter
`wsl -d Ubuntu -- bash tools/wsl_build_android.sh` for each build. The
script copies the repository into WSL (`~/halo-build/src`) with LF line
endings (a Windows checkout has CRLF line endings, which the build's text
tools do not accept), builds there, and puts the APK in
`dist/android/app-debug.apk`. Only the changed files are copied, so the
next build is incremental. Install the APK with the adb of Windows.

A build that you make yourself without `keystore.properties` (refer to
"Signing") has a different signature from the release builds. Android
installs it only after you remove the app, and removing the app deletes
its data folder (`maps/`, `save/` and `config.toml`). Thus a change
between the release builds and your own builds loses the saved games,
unless you copy them first (below).
Your own builds all have the same signature (the debug key of WSL,
`~/.android`), so they install over each other and keep the data
(`adb install -r`).

To keep the saved games before you remove the app, enter
`adb pull /sdcard/Android/data/net.fractumseraph.halo/files/save/u` (the profiles).
After the new install, before the first start of the app, enter
`adb push u /sdcard/Android/data/net.fractumseraph.halo/files/save/u`. The app reads
and overwrites what adb pushes. adb cannot add files to `save/u` or `save/z` once the app made them, or
change files that the app wrote, so push before the first start. adb cannot read
some files that the app writes (the `blam.lst` files of `save/z`), so `adb pull`
of the whole `save` folder stops there.

## Build and install the app

1. Go to the root folder of the repository.
2. Enter `python configure.py`.
3. Enter `ninja android_apk`.
4. Connect the device with adb.
5. Enter `adb install -r port/android/app/build/outputs/apk/debug/app-debug.apk`.

`ninja android` builds only the game image and the native libraries.

The app is `net.fractumseraph.halo` in this fork (ChupathingyCE's is
`dev.horrible.chupathingyce`), and its name on the device is Fractum Halo.
Refer to "App ID, signing and versions".

<a id="the-native-64-bit-build-experimental"></a>

## The native 64-bit build

`ninja android64` builds the game as native 64-bit code (LP64), as the
Linux x86-64, Windows x64 and macOS builds do (`HALO_64BIT`,
`tools/lp64_build.py`). It has no guest image and no host loader: the game
and the platform layer are in `libmain.so`, which calls SDL3 and its
renderer directly (bgfx on Vulkan by default, OpenGL ES 3 as the fallback). `port/android/native64/android64_main.c` is its entry point
(`SDL_main`) and does the work of `host_main.c`. The touch controls
(`host/host_touch.c`) and the OpenGL ES helpers (`host/host_gl.c`) are
shared with the usual build.

`ninja android64_apk` makes the app:
`port/android/app/build-native64/outputs/apk/debug/app-debug.apk`. It is
the same Gradle module built with `-Pnative64`, so the two builds' APKs
sit side by side. It is the same app: the same ID
(`net.fractumseraph.halo` in this fork), name, key and version code. Either build
installs over the other and keeps the data folder and the saves. Its
updates come from the release asset `chupathingyce-android64-<config>.zip`,
the usual build's from `chupathingyce-android-<config>.zip` (refer to
"Updates").

The game does not use fixed addresses. Its Xbox address space (4 GB,
`source/cseries/xbox_address.h`) is reserved wherever the process has room,
aligned to 4 GB (`port/linux/src/xbox_memory.c`). ART's spaces cannot be
in the way, as they can be at `0x80000000` for the usual build (refer to
"The fixed addresses"). The log shows the address, for example `Xbox
address space at 0x7200000000`. If the reservation fails, the game shows a
message and writes the process's mappings to the log.

The native build has the memory window and texture cache of the desktop
builds, and it plays Halo PC maps as they do. Kernels with 16 KB pages
(Android 15 and later) are supported.

To build and install it:

1. Enter `ninja android64_apk`.
2. Enter `adb install -r port/android/app/build-native64/outputs/apk/debug/app-debug.apk`.

Releases and nightlies write a crash report as the Linux build does (refer
to "Crash reports" in [port/linux/README.md](../linux/README.md#crash-reports)),
and Android's own tombstone is still made. A crash report gives addresses in
`libmain.so`. To get the names, enter `llvm-symbolizer --obj=build/android64/symbols/arm64-v8a/libmain.so 0x<offset>`
(the library as linked; the app's copy in `build/android64/jniLibs` is stripped of its debug information, which makes the
APK about 36 MB smaller and the installed app about 115 MB smaller).

## Game data

MCC maps need a fixed 64 MiB virtual address window for their linked tags.
The Android host attempts to reserve the usual `0x50000000` window at app
startup, before the guest and renderer allocate memory. This reserves address
space, not 64 MiB of physical RAM. Unloading an MCC map discards its pages
but retains the reservation for the next load; exiting the process releases it.
Xbox and Custom Edition keep their existing memory paths.

If another mapping already occupies the window, the app leaves it untouched
and MCC loading fails safely. Logcat (`halo`) lists overlapping mappings;
the load error in `debug.txt` identifies the requested address. This is an
address-space conflict, not a duplicate map file. Early reservation cannot
guarantee that every device makes this address available.

The game needs the `maps/` folder of the game. The app downloads it from
this fork's site (https://halo.fractumseraph.net/assets/maps/: the
multiplayer maps alone, about 0.5 GB with Halo Custom Edition's shared maps,
or everything with the campaign's and Halo MCC's shared files, about 2.3 GB;
`MapsDownloader.java`),
or extracts it from an Xbox disc image (`.xiso` or `.iso`) of any version of
the game, with the Bink movies (`bink/`) that the folder lacks, which the
game plays (a download has none: the movies are skipped). The app keeps the
data in `/sdcard/Android/data/net.fractumseraph.halo/files`.

To download the data: start the app and push **Download multiplayer maps**
or **Download everything**. The game starts when the download is done; a
download stopped part way goes on from where it was the next time. After
Multiplayer only, the campaign's maps come from the touch controls' Options
(**Download campaign maps**, while the game runs) or the app icon's
shortcut of that name (hold the icon); a campaign level played without them
says so.

Some Steam Workshop MCC maps leave their textures and sounds to MCC's own
shared files (MCC's `halo1/maps/bitmaps.map`, and `bitmaps.map` and
`sounds.map` from `halo1/maps/custom_edition`). **Download everything**
includes them. Otherwise the touch controls' Options has **Download MCC
shared files** (about 350 MB, while the game runs), and choosing such a map
without them says so. They go into `mcc_maps/_shared/singleplayer` and
`multiplayer` (`maps_mcc/_shared` where the game has that folder). A copy
already there, imported or downloaded from Steam, is kept.

Each time the game starts, it also downloads, in the background and without
asking, the shared files that maps need and the device doesn't have yet:
Custom Edition's `bitmaps.map`, `sounds.map` and `loc.map` (`maps_ce`),
MCC's shared files, and Halo PC's own `bitmaps.map` and `sounds.map`
(`maps_pc`, which Halo PC retail maps and HaloMD maps read their textures
and sounds from) when the site has them. It never downloads maps this way,
and never replaces a file you have. (Your log says what it downloaded.)

To install the data from a disc image:

1. Copy the disc image to the phone.
2. Start the app.
3. Push **Choose disc image**. The file picker of the system opens.
4. Select the disc image.
5. Wait while the app extracts the data (approximately 1.8 GB). Then the
   game starts.
6. You can delete the disc image.

If you have the `maps` folder itself (from a console or a computer), push
**Choose maps** instead and pick its `.map` files, or a `.zip` of them.
The app copies them into `assets_halo/maps`; the game starts once `ui.map`
is there. It also starts with only Halo 2's or Halo 3's files and a
`bloodgulch.map` for their kit (MCC's will do): **Play** then lists Halo as
needing its Xbox maps (`LauncherActivity.canStart`, `android64_main.c`'s
`mode_has_files`).

To install the data from a computer:

1. Start the app one time. The app makes its folders.
2. Enter `adb push <folder>/. /sdcard/Android/data/net.fractumseraph.halo/files/`.

| Item | Location in `/sdcard/Android/data/net.fractumseraph.halo/files` |
| --- | --- |
| Saved games (`z:\` and `u:\`) | `save` |
| Halo PC (Custom Edition) maps, with `bitmaps.map`, `sounds.map` and `loc.map` | `assets_halo/ce` |
| HaloMD maps | `assets_halo/md` |
| Halo PC (retail) maps | `assets_halo/pc` |
| SPV3 (the 64-bit app) | `assets_halo/spv3` and `lua/spv3` |
| Chimera Lua scripts (the 64-bit app) | `chimera/lua/scripts/global`, `chimera/lua/scripts/map`, `chimera/lua/modules` |
| Mods (`docs/mods.md`) | `mods`: `adb push <mod folder> /sdcard/Android/data/net.fractumseraph.halo/files/mods/`; the main menu's Mods orders them and turns them off |
| Log | `logs/debug.txt` (`debug.txt` until 0.8.0) |
| Settings | `config.toml` |

To make a copy of the saved games, enter
`adb pull /sdcard/Android/data/net.fractumseraph.halo/files/save`.

The app plays Halo PC (Custom Edition, HaloMD and retail) maps as the other
builds do: refer to "Halo PC maps" in
[docs/maps.md](../../docs/maps.md#halo-pc-maps).

To add maps on the device, use **Import maps, SPV3, Lua**: hold the app's
icon and choose it, or, in the game, open the touch controls' Options and
choose it. With a controller, use **IMPORT MAPS** on the Delta Guide's
**SETTINGS > GAME** page instead (a handheld's front end shows no app
shortcuts, and a controller can't reach the touch controls' Options; the
Guide calls `HaloActivity.chooseMapFiles` through
`host_choose_map_files`, `host/host_touch.c`). Android's own file picker opens (no
storage permission is asked for). Pick one or more `.map` files, or `.zip`
archives of them, and the app copies each into its folder by its header
(`port/android/app/src/main/java/com/halo/decomp/MapImporter.java`): a
Custom Edition map (cache version 609), and `bitmaps.map`, `sounds.map` and
`loc.map`, into `assets_halo/ce`; a Halo PC 1.0 map (version 7) into `assets_halo/md`
when it is named as HaloMD's are (`<name>_<number>.map`), else into
`assets_halo/pc`. An Xbox map (version 5) goes into `assets_halo/maps`. A map
replaces a file of the same name in its folder. From a zip, only the
`.map` files are taken, by their names alone (never a folder from the
archive). This is the way in on recent Android versions, where file
managers cannot open the app's folder.

The same picker takes two more kinds of file in the 64-bit app. SPV3's
release zip is installed into `assets_halo/spv3` and `lua/spv3`, read where it
is (refer to "Install it on Android" in [docs/spv3.md](../../docs/spv3.md));
with SPV3 installed, the app asks Halo or SPV3 when it starts. Chimera Lua
scripts (`.lua` files, or a `.zip` of a `chimera\lua` folder) go into
`chimera/lua` (refer to "On Android" in
[docs/chimera-lua.md](../../docs/chimera-lua.md)). They run sandboxed, as on a
computer, while CHIMERA SCRIPTS is on, on the MODS page of the Guide's
SETTINGS.

MCC's Steam Workshop items download on the phone as on a computer: the
Delta Guide's **Workshop** tab lists them, **GET** downloads one straight
from Steam, and a join on a Workshop map you don't have offers it (refer to
[docs/mcc.md](../../docs/mcc.md)). Link Steam once with the sign-in window's
**OPEN STEAM APP** (the Steam app on the same phone approves it), by
scanning its code with the Steam app on another device, or with **SIGN IN
WITH PASSWORD** and Steam Guard's code.
The items go in `steam/steamapps/workshop/content/976730` of the data
folder. The import's **Download from Steam (MCC)** opens the same tab for
the player's own Halo 2, Halo 3 and Halo CE files from MCC: Steam is asked
first whether the account owns each (its depot key) and how much is to
come, and the files go where the import puts them (`maps_halo2_mcc`,
`h2_fonts`, `maps_halo3_mcc`; Halo CE's in MCC's install in
`steam/steamapps/common`), only those the game reads
(`steam_bridge_android_keeps`, `steam_bridge_pipe.c`), with 256 MB of the
storage left free. The sign-in's token is sealed with a key in the Android Keystore
and kept in the app's private storage (`SteamSecret.java`,
`native64/android64_steam_secret.c`), never in the data folder.

Steam can be down, slow or refuse a sign-in, so the same files come from
this fork's site too, with no Steam account: **Download Halo 2, Halo 3 or
ODST** (`TitleDownloads.java`), on the first screen, at the end of the
**Play** list, in the import's list above **Download from Steam (MCC)**, and
in the Guide's **Workshop** as **HALO 2, 3 AND ODST** (**DOWNLOAD**). **Play**'s
"bloodgulch.map needed" message has a **Download** button for that one map.
Outside the game, keep the screen open while it downloads.

Or copy the files from a computer, for example
`adb push <folder>/. /sdcard/Android/data/net.fractumseraph.halo/files/assets_halo/ce/`.
The older `maps/ce` and `md_maps` of earlier versions are moved into
`assets_halo/ce` and `assets_halo/md` when the game starts (unless
`game.move_old_map_folders` is `"no"`).
Refer to "Limits".

## Controls

The game reads controllers through the gamepad functions of SDL3. All the
controllers that Android knows operate. The first controller is player 1.
The other controllers are players 2 to 4 (split screen). The buttons agree
with the positions on the Xbox controller:

| DualSense | Xbox | Function in the game |
| --- | --- | --- |
| left stick, right stick | left stick, right stick | move, look |
| R2 | right trigger | fire |
| L2 | left trigger | throw a grenade |
| Cross | A | jump, accept |
| Circle | B | melee, back |
| Square | X | action, reload |
| Triangle | Y | change the weapon |
| L1 | white | flashlight |
| R1 | black | change the grenade |
| L3, R3 | left and right stick clicks | crouch, zoom |
| D-pad | D-pad | |
| Options | start | pause menu |
| Create | back | |

The controller gets the rumble. The back gesture of Android is the B
button. A Bluetooth or USB keyboard operates as on Linux.

The touchscreen operates the menus: tap an item to select it (on a
setting with values, tap its left or right half), tap a button of the key
at the bottom of a screen (for example "B = Back") to push it, and drag to
scroll a list (down or right steps back, up or left steps forward). A drag
stops at the first and the last item, and it does not change a setting's
value. Touches that start in the edge-gesture zones of Android do not tap
or scroll at the sides, and do not scroll at the top and bottom, because the
first swipe from an edge in full screen only shows the system bars.

During a cinematic that can be skipped, a SKIP button shows at the top
right, in the black bar: tap it to skip the cinematic, as A does. Taps
elsewhere do nothing, so a stray tap does not skip it. In network co-op,
SKIP votes to skip, the line at the bottom counts the votes, and the button
reads VOTED once you have voted; the cinematic is skipped once more than
half the players have voted. The button follows the touch controls
(`input.touch_controls`): while a controller is connected, or with `off`,
there is no button and any tap skips, or votes to skip, as A does
(`port/linux/game/touch_cinematic.c`).

On the game's on-screen keyboard (a player profile's name), tap a key to
press it, "B =BACK" to cancel and "A =ENTER" to accept the name.

While a name is typed, on the game's on-screen keyboard or in a menu's text
field (Server Setup's server name and password, a game's password when
joining it), Android's keyboard comes up as well when the touch controls
would show (see "Touch controls"). Its letters, numbers, symbols (those of
ASCII only) and backspace type into the name, and its Enter accepts it, as a
keyboard's Enter does. A name is typed as a visible password to Android's
keyboard, so that it offers no suggestions and does not learn the names
typed. The back gesture closes Android's keyboard first; it comes back with
the next name begun, and the game's own keyboard takes taps meanwhile. A
Bluetooth or USB keyboard types into the names in the same way, with or
without Android's keyboard (`port/linux/src/sdl_platform.c`, "the system's
on-screen keyboard").

In a network game, the touch controls' Chat button brings up Android's keyboard
to type a text chat line to all the players: Enter sends the line, and back
(or a tap on the game above the keyboard) cancels it. The touch controls
hide while it is up. As for a name, the line is typed as a visible password
(so that Android's keyboard offers no suggestions), and only ASCII letters,
numbers and symbols type into it. A controller's D-pad Up opens the chat's own
on-screen keyboard instead, which the controller drives
(`port/linux/README.md`, "Text chat").

After a multiplayer game, the carnage report shows buttons in place of its
prompt at the bottom: the host's CONTINUE goes on to the next game (PICK
GAME), as A does, and LEAVE leaves the game, as B does (the host's LEAVE
ends it for everyone). A client has LEAVE only. In a network game whose
text chat shows, CHAT, left of them, brings up Android's keyboard for a
chat line to all the players (a tap above the keyboard or back cancels
it, and no button is pressed while you type). The buttons follow the touch
controls (`input.touch_controls`): while a controller is connected, or with
`off`, the report shows the prompt as on the Xbox, and A and B act as before
(`port/linux/game/touch_postgame.c`).

In Online Games, tap a game to select it and tap the selected game to
join it. Drag to scroll the list, tap the left or right half of "PAGE 1 OF
2" to turn the page, and tap a button at the bottom (for example
"Y =CREATE GAME") to push it. Link Profile's buttons take taps too.

### Touch controls

In a game, the app shows touch controls over the picture. They are a
controller for player 1. With the default buttons of the profile:

| Control | Function in the game |
| --- | --- |
| stick (lower left) | move |
| swipe on the screen away from the buttons | look |
| Fire | right trigger |
| Grenade | left trigger |
| A / Jump, B / Melee, X / Reload, Y / Weapon | A, B, X, Y |
| Crouch, Zoom | left and right stick clicks |
| Light, Gren. type | white, black |
| Pause, Back | start, back |
| Chat | D-pad Up: in a network game, brings up Android's keyboard for a text chat line |
| Down, Left, Right | shown for assigned actions (e.g. Left switches grenades with Fishsticks). "D-pad buttons" in General shows all three |

The names on the buttons follow the profile's "Button layout" (Settings >
Gamepads): with "Swap triggers", the right trigger's button says "Grenade".
The stick moves the player with every "Stick layout", southpaw too.
| Guide | opens and closes the Delta Guide, as a controller's Guide button |
| Talk | push to talk while held, as a controller's D-pad right; shown only while voice chat is push to talk (`audio.voice_chat`) |

A finger that holds a button can also swipe to look, so you can fire and
aim with one thumb ("Held buttons don't aim" in General turns this off).
The controls are a finger wide (48 dp) or larger, but
on a small screen of high density they stay apart rather than reach that
size. A short tap reaches the game even when it is shorter than one frame.
Swipes that start in the edge-gesture zones of Android do not turn the
view or place the floating stick, but a control drawn in one still presses
(Android keeps the zones while the system bars are hidden: with 3-button
navigation, all of where the bar was). The swipe aims as the controller's stick does, not as a mouse: the
aim slows over a target and follows a moving one, as with a controller,
and it follows the profile's "invert look" (the gyroscope turns the view
as the phone turns, never inverted). The setting `input.touch_aim_assist`
turns the aim assist off. "Look sensitivity" sets how far a swipe turns;
the mouse settings do not apply.

The touch controls show only while a game is played, from 200 ms after
it starts. While the game starts, at the main menu, between maps, in the
menus, during cinematics and while a movie plays they hide, and the
touchscreen operates the menus as described above. They also show when a
controller is connected: push "Hide" to play with the controller. With
`input.touch_controls = "auto"`, a connected controller (a handheld's
built-in one too, such as the AYN Odin 2 Portal's) starts with them hidden:
the first tap shows them, and moving a stick or pressing a controller
button hides them again. Gyroscope aiming and vibration, when enabled, work
while they are hidden. A device without a touchscreen (a TV) never shows
them. The setting `input.touch_controls` changes this (refer to
"Settings"). The game's log has a line `touch: in a game` or `touch: menus`,
with the setting's value, each time this changes.

The buttons at the top of the screen:

- "Hide" removes the touch buttons, and the "Options" button with them,
  and turns off swipe aiming until you push "Touch". Gyroscope aiming and
  vibration keep working when enabled. The app remembers it.
- "Options" opens these items:
  - "General": the phone's vibration (on by default; it follows the
    vibration setting of the game's profile), aiming with the gyroscope
    (off by default), a floating move stick (off by default: the stick goes
    where your thumb lands in the lower left of the screen), the opacity of
    the controls (5% to 100%), "Held buttons don't aim" (off by default: a finger
    that swipes from a button only holds it), "D-pad buttons" (off by default,
    unused directions stay hidden unless you moved, resized or copied one
    in an older layout),
    "Hide or add buttons" (hide a button, add a copy of a
    button) and "Edit buttons size".
  - "Edit buttons layout": drag the controls, and the "Options" button
    itself, to new positions, then push "Save" in the middle of the
    screen. "Export" and "Import", beside it, write and read a layout
    file with the file picker of the system.
  - "Look sensitivity".
  - "Change game (Halo 2, Halo 3, ODST...)", the first entry: the running
    game ends, and the "Play" list shows the games whose files are here and
    the downloads of the others.
  - "Get Halo 2 (Beta)", "Get Halo 3 (Beta)" and "Get Halo 3: ODST (Alpha)",
    in the 64-bit app only: MCC's files for ChupathingyCE's Halo 2, Halo 3
    and ODST modes, from this fork's site (3.5 GB, 9.5 GB and 3.3 GB, asked
    first), with Halo's `bloodgulch.map` when you have none. You can play on while they
    come, a download that stops goes on the next time, and each file is
    checked. They go into `maps_halo2_mcc`, `maps_halo3_mcc` and `maps_halo3odst` in the app's
    data folder, where your own copy can go too. "Change game" then
    plays it. Refer to
    [docs/halo2.md](../../docs/halo2.md).

"Hide" and "Options" act when the finger lifts on them: a swipe that
starts on them turns the view instead.

The app keeps the layout in its own preferences, not in `config.toml`.
Removing the app's data or the app removes the layout.

A controller's gyroscope aims as on the desktop (`input.gyro_aim`, Controls
Setup's GYRO page). SDL reads a controller's gyroscope through Android's
own sensors for input devices, which Android 12 and later have: a
DualSense or DualShock 4 over Bluetooth or USB, with no extra permission.
On Android 9 to 11, or with a controller Android gives no sensors for, the
log says `gyro aim: <controller> has no gyroscope SDL can read`.

## Settings

Most settings are in the game: the menus' Settings, and the Delta Guide's
SETTINGS, whose ALL page lists every setting its other pages don't have
(text, keys and the `debug` settings aside).

When the app has more than Halo to play (SPV3, Halo CE+ Xbox, another map
pack with its own menus, or Stubbs the Zombie), it asks which one at each
start.

The settings are also in `config.toml` in the data folder of the app. To
change them there:

1. Enter `adb pull /sdcard/Android/data/net.fractumseraph.halo/files/config.toml`.
2. Change the file.
3. Enter `adb push config.toml /sdcard/Android/data/net.fractumseraph.halo/files/`.

At the first start, the game writes the file with the default values. To
get the default values again, delete the file.

The settings are the settings of Linux, without the window, the mouse and
the paths. Refer to [port/linux/README.md](../linux/README.md#settings).
Some video settings also apply on Android, with these notes; the first three
have rows of their own in Video Setup:

- `display.resolution_scaling` (`RESOLUTION SCALING` in Display) is `"original"`
  (the default) for the Xbox's 640x480 scaled up, or `"native"` for the
  display's own resolution: sharper, but more work for the GPU, and the
  display must fit in the GPU's largest render target.
- `display.max_fps` (`FRAME RATE LIMIT` in Display) limits the frame rate while
  `display.vsync` is off: `0` (the default) is twice the display's refresh
  rate, `-1` no limit, or the most frames each second.
- `display.show_fps` (`SHOW FRAMES` in Graphics) draws the frame rate at the bottom right
  of a game, which is the quickest way to see what a device manages; the
  same setting on the other ports (`port/linux/README.md`).

These settings are only for Android:

| Setting | Function |
| --- | --- |
| `input.touch_aim_assist` | `true` (the default): the touch controls' swipe aiming gets the aim assist of a controller (the aim slows over a target and follows a moving one). `false`: none, as with a mouse; the bullets' own autoaim stays. |
| `input.touch_controls` | The touch controls in a game. `"auto"` (the default for a new install): shown when you touch the screen, hidden when you use a controller. `"on"`: shown on a touchscreen, also with a controller connected (a controller's input hides only the toolbar); a config.toml from an older version keeps it. `"off"`: never shown, with no gyroscope aiming or vibration. The TOUCH CONTROLS row of the settings sets it. A device without a touchscreen never shows them. The carnage report's CONTINUE and LEAVE buttons follow the same rule (otherwise it shows its A and B prompt), and so does a cinematic's SKIP button (otherwise any tap skips it): with `"auto"` and a controller connected, or with `"off"`, they use the controller's prompts. The menus take taps with each value. |
| `input.raw_hid` | `false` (the default): controllers come through Android. `true`: the game reads USB controllers itself, through SDL's HIDAPI drivers, at the controller's own rate instead of after Android's input system. Android asks each time a controller is plugged in, and the game holds it while it runs. Bluetooth controllers don't change. Read at start. |
| `display.screen_width` | The number of columns of the 480-line picture. `0` (the default): the shape of the display (1068 on a 20:9 phone). `640`: the 4:3 shape of the Xbox. |
| `display.round_screen` | A round display, a watch's (refer to "Wear OS"). `"auto"` (the default): as the system says (`Configuration.isScreenRound`). `"on"`: the HUD is laid out inside the circle on any display. `"off"`: where the Xbox puts it. |
| `display.resolution_limit` | The lines the game draws at, scaled to the display. `"480"` (the default): the game's own. `"720"`, `"900"`, `"1080"` (or any number from 240): sharper, but more work for the GPU and the battery; fewer: less. `"native"`: the display's own. Never more than the display shows: a watch's 438x438 display shows the 4:3 picture on 328 lines, which the game then draws at. Video Setup's Resolution sets it, and a change applies at once. |
| `display.resolution_scaling` | Also Linux's, with another default on Android. `"original"` (the default): the game draws the 480 lines of the Xbox, which the display scales up. `"native"`: the game draws at the display's resolution (1080 lines on a 1080p phone). `"75%"`, `"50%"` or `"25%"`: that part of the display's resolution each way, scaled up: less for the GPU to draw, for more frames a second and less heat. Video Setup's Resolution Scaling sets it, from the next frame. |
| `display.texture_decode` | Where the compressed (DXT) textures of the maps are unpacked. `"auto"` (the default): by the game on Adreno graphics (Snapdragon), whose driver draws them with dark speckles, and by the driver on other graphics. `"gpu"`: by the driver. `"cpu"`: by the game, as they load (more memory, as on Mali). |
| `display.stats_log` | `false` (the default): `true` writes a line a second to the log with the frame rate, the mode, the map, the renderer and the size of the 3D view, for a bug report or to compare two builds. |
| `debug.sample_seconds` | Refer to "Find problems". |
| `debug.memory_watch` | `true` (the default): the app notices the game's writes to cached textures by page protection. `false`: it compares page contents once a frame instead, which is slower. Geometry uses the streaming path in either mode. Refer to "Limits". |

## Internet play

Internet play operates as on Linux, but without Discord. With
`network.copy_to_clipboard` set to `true`, when the game hosts a system link
game, it puts the invite link on the clipboard and shows a notice.

To join a game, do one of these steps:

- Open the link. The app is the handler of `halo://join/...` links, and of
  a party's `halo://party/...` and a player key's `halo://key/...` links, as
  the desktop builds are. If the game does not operate, the app starts it.
  The app writes the link to `files/join_link.txt`, and the game reads it.
- Copy the link and select PASTE LINK in Join Game's Direct Link (or set
  `network.join_from_clipboard` to `"ask"` and go to the game).

On the local network:

- The game uses the address of the Wi-Fi (or of the hotspot of the
  phone), not the address of the mobile data.
- The app holds a Wi-Fi multicast lock while the game operates. Some
  phones otherwise drop the broadcasts that find system link games.

Keep the game in the front during a network game. When the app goes to the
background, Android stops the game. After 15 seconds the other machines
drop it, and when it hosts, its players leave.

## Updates

The app from GitHub Actions can update itself, as on Linux (refer to
"Updates" in [port/linux/README.md](../linux/README.md#updates)). When you
select "Yes":

1. The app downloads the new version.
2. The package installer of Android opens. At the first update, Android asks
   you to let Chupathingy install apps. Allow it.
3. Select "Update". Android replaces the app.
4. Select "Open" to start the new version.

The fork's apps from 0.9.1-fs.00240 to 0.9.2c-fs.00439 never asked to update
(they could not read the fork's `-fs.<run>` versions). If you have one of
them, install the APK of a release after 0.9.2c-fs.00439 yourself once. Then the app asks again.

Each build updates to the same build of the new version: the guest build
from `chupathingyce-android`, the native 64-bit build from
`chupathingyce-android64`, the native 32-bit ARM build (watches) from
`chupathingyce-android32`.

To install over the previous version, each build must have the same
signature. The release workflows sign each build with ChupathingyCE's key.
If you installed a build that has a different signature (for example a
pull request's build from GitHub Actions), remove that build before you
install a new build. Removing the app deletes its data folder: first make a
copy of `assets_halo` and `save/`.

## App ID, signing and versions

### App ID

ChupathingyCE's app ID is `dev.horrible.chupathingyce` (this fork's:
`net.fractumseraph.halo`, under "Signing"). Release 0.6.2b and the builds
before it were `com.halo.decomp`, the app ID of upstream. Android sees the two as
different apps: the new app does not install over the old app, and it does
not see the data of the old app. To move to the new app:

1. Install the new app, start it one time, and install the game data.
2. Copy the saved games and the settings from the old app:
   `adb pull /sdcard/Android/data/com.halo.decomp/files/save`, then
   `adb push save /sdcard/Android/data/dev.horrible.chupathingyce/files/`
   (and `config.toml` the same way).
3. Uninstall the old app.

The Java package (`com.halo.decomp`, the `namespace` in `app/build.gradle`)
does not change. The JNI functions of the native code have its name
(`Java_com_halo_decomp_*`), and the changes of upstream merge without
changes. Only `applicationId` is ChupathingyCE's. A variant that installs
beside the app adds a suffix, for example
`dev.horrible.chupathingyce.native64`. The update provider of the app
(`UpdateProvider`) has the authority `<app ID>.update`.

### Signing

**This fork (FractumSeraph/OpenCE)** has an app ID of its own,
`net.fractumseraph.halo` ("Fractum Halo"), so that its app installs beside
ChupathingyCE's (`dev.horrible.chupathingyce`), whose key it does not have;
its data folder is `/sdcard/Android/data/net.fractumseraph.halo/files`. Its
releases are signed with its own key: its pushes to `main` write
`keystore.properties` from the repository's secrets
(`ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`,
`ANDROID_KEY_PASSWORD`; `.github/workflows/build.yml`, "Signing key"), so
both apps of a release are signed and each release installs over the one
before. The owner makes the key and the secrets once with
`build\tools\android-signing-setup.ps1` (outside this repository), which
keeps the key in a folder of their own; a lost key means apps that no longer
update. Without the secrets the release app is unsigned, as below.


The build signs the app with the key in `port/android/keystore.properties`,
as Butter and Jelly does. Git ignores this file. Never commit it, or the
key:

```properties
storeFile=/Users/you/ChupathingyCE-keys/android.keystore
storePassword=...
keyAlias=halo
keyPassword=...
```

`storeFile` is an absolute path, or a path relative to `port/android`. Keep
the key outside the repository.

| `keystore.properties` | Debug build (`app-debug.apk`) | Release build |
| --- | --- | --- |
| present | the key of the file | the key of the file (`app-release.apk`) |
| absent | the debug key of the computer | unsigned (`app-release-unsigned.apk`) |

With the file, the debug build and the release build install over each
other and over the builds of the release workflows. A release build is
never signed with a debug key.

Where each build gets its signature:

- Your computer: `ninja android_apk` and `tools/ci_build.py android` use
  `keystore.properties` if it is present.
- Pull requests (`.github/workflows/build.yml` of this repository): there
  is no key, because forks have no secrets. The artifacts are
  `chupathingyce-android-debug-testkey.apk` (the debug key of the runner)
  and `chupathingyce-android-release-unsigned.apk`. A build with the debug
  key of the runner does not install over a build with ChupathingyCE's key.
- Nightly builds and releases (the workflows of ChupathingyCE/command):
  the "Build" workflow of this repository builds the commit with its
  version, as above (no key). The command workflow then signs both APKs
  again with ChupathingyCE's key (`zipalign`, then `apksigner sign`),
  checks the certificate, the app ID and the version, and publishes them.
  The key never leaves the private repository. To get a signed build of a
  pull request, start the "Build" workflow of ChupathingyCE/command with
  the commit of the pull request.

### Versions

`versionCode` is `major * 10000 + minor * 100 + patch` of the version
(`VERSION`, or `HALO_VERSION` from the workflows): 0.6.2b is 602. The text
after the three numbers (the `b` of each version, `-nightly.N`, `-dev`)
does not change the code. A release, its nightly builds and the builds of
developers of one `VERSION` have the same code, and Android installs a build
over a build with the same code. The code increases when `VERSION`
increases, and it never decreases. The minor number and the patch number
must be less than 100: the build stops if they are not. `versionName` is
the full version, for example `0.6.2b-nightly.3`.

### Halo 2 and Halo 3

The app has both modes, early. Their files come in through the same import
(**A folder** takes a copy of MCC's `halo2` or `halo3` folder), into
`maps_halo2_mcc`, `maps_halo2_xbox`, `maps_halo3_mcc` or `maps_halo3_xbox360`
beside `assets_halo`. With one of them there, the app asks what to play
when it starts. They need Halo's own maps first, `bloodgulch.map` among
them. Refer to "On Android" in [docs/halo2.md](../../docs/halo2.md#on-android)
for the steps and the sizes.

## Handhelds

The app runs on Android gaming handhelds as it does on a phone. Nothing in
it is written for one maker's device: it uses what Android gives every
app. [docs/android-handhelds.md](../../docs/android-handhelds.md) is the
page for players, with the devices and what is known of each.

- **The built-in controls** are a game controller to Android, and to the
  game. The touch controls stay hidden while a controller with a stick or
  a D-pad is there (`input.touch_controls = "auto"`,
  `TouchControls.isController`), a built-in one too.
- **The screen's shape.** The picture is 480 lines in the display's shape,
  from 640 columns (4:3) to 1600. A display narrower than 4:3 (a square
  one, or 1240x1080) gets the 4:3 picture with black bars above and below.
  Nothing is stretched. `display.screen_width = 640` keeps 4:3 on a wide
  display.
- **Sharpness.** RESOLUTION in VIDEO SETUP is `480 (XBOX)` by default;
  720, 900, 1080 and NATIVE draw more lines (`display.resolution_limit`).
- **Battery and heat.** FRAME RATE caps the frames (30 is the Xbox's). The
  app asks for the display's fastest refresh rate at the display's own
  resolution (`HaloActivity.applyFrameRate`). When Android says the device
  is about to slow itself down from heat, the 64-bit app draws one step
  fewer lines until it has cooled (`tuning.heat_resolution`, on);
  `tuning.sustained_performance` (off) asks Android for its steady speed.
  It does not touch a maker's fan or performance profiles, which are not
  open to apps.
- **Front ends.** A front end that starts the app by its package name
  (`dev.horrible.chupathingyce`) gets the same start as the icon. The
  import is on the Guide's **SETTINGS > GAME** page, for a controller.
- **A second screen** can show the motion tracker, the scoreboard, the
  map or the chat (`display.second_screen`, off by default; the app asks
  once when it first sees one). The 64-bit app only.
- **A handheld's own buttons.** Its extra buttons are back paddles
  (`input.paddle_1` to `input.paddle_4`), and `input.swap_ab` swaps A with
  B and X with Y on its built-in controls (AYN, Retroid, AYANEO, Anbernic).
- **Vulkan drivers.** On Adreno GPUs `vk_driver = "auto"` uses Turnip
  where the app has one for the GPU ([VULKAN.md](VULKAN.md)); on Mali and
  other GPUs the device's own driver is used, and OpenGL ES 3 is the
  fallback.

Checked on the Android 15 emulator only, at 1920x1080, 1280x960 and
720x720: no handheld has been tested by the project yet.

## Graphics: OpenGL ES and Vulkan

The 64-bit app draws with bgfx, the desktop's renderer, on the phone's
Vulkan driver by default (since 0.9.3). It runs on the same driver as the
Vulkan renderer below (`vk_driver`, Turnip included, with the same check
that the driver asked for is the one that loaded and the same start note),
and falls back to OpenGL ES with a question if it can't start.
`renderer = "gl"` picks OpenGL ES for good. A player who picked a renderer
before 0.9.3 keeps it. `logs/debug.txt` names the renderer asked for and,
in a `renderer=` line, the one that drew (`bgfx-vulkan`, or `gl` after a
fallback).

Android's own Vulkan renderer is there to test: in `config.toml`, in the
`[display]` section, set `renderer = "vulkan"` and start the game again. If
Vulkan cannot start, the game uses OpenGL ES, and the log says why. On a
phone with a Qualcomm Adreno GPU, `vk_driver = "auto"` also uses Turnip,
the open-source Vulkan driver, which the launcher downloads once into the
game's data folder. [VULKAN.md](VULKAN.md) has the settings, what is not
drawn with it yet, and how it is built. The renderer is thelinkin3000's
(PR #152).

## Widescreen

The game shows 480 lines in the shape of the display, not the 640x480 of
the Xbox:

- The 3D view is wider. The camera keeps the vertical field of view.
- The HUD stays at the edges of the screen.
- The menus, the loading bar and the screens after a game have 640
  columns, at the center of the screen.
- Black bars and fades cover all of the screen, and so do the menus' dims
  and backgrounds (the pause menu's dim, dialogs, the menus' gradient).

All the ports draw this way.

## Wear OS (watches, experimental)

The app runs on a Wear OS watch with a 64-bit Android from the same APK:
Wear OS is Android, and the app needs no watch manifest entries to be
installed with adb. It was tried in the Android emulator's Wear OS 6 image,
set up as a Samsung Galaxy Watch 8 Classic (below).

The usual APKs do not install on the Galaxy Watch 8 Classic itself: the
watch's Android is 32-bit only (`ro.product.cpu.abilist` is
`armeabi-v7a,armeabi`, `ro.zygote` is `zygote32`, there is no
`/system/lib64`), though its processor and kernel are 64-bit, and both of
the app's usual builds are arm64 (`arm64-v8a`): adb says
`INSTALL_FAILED_NO_MATCHING_ABIS`. A 32-bit process cannot run the guest
image's AArch64 code. Such a watch takes the native 32-bit ARM build (below),
which plays on it. Most Wear OS watches have a 32-bit Android; the
emulator's image is 64-bit, so it does not show this.

### The native 32-bit ARM build

`ninja android32` (tools/android32_build.py) builds the game as native
32-bit ARM code (`armeabi-v7a`), as the 32-bit Linux build compiles it for
x86: the game is 32-bit code, so the Xbox's addresses are the process's own
and nothing is rewritten. `ninja android32_apk` makes the app with it (the
Gradle module with `-Pnative32`): the same app, ID and key, with the native
64-bit build's entry point (`port/android/native64`). It differs from the
other builds in these ways:

- The Xbox's contiguous memory window moves (`HALO_WINDOW_REBASE`, as the
  Switch's does): on the Galaxy Watch, Android's Java runtime has its JIT
  code cache at 0x81e00000, inside the window's usual 0x80000000. The window
  is the first of a few fixed addresses that is free (0x48000000 on the
  watch; `port/linux/src/xbox_memory.c`), the same each run where it can be,
  since a saved game is tied to it. 128 MB, with the guest build's texture
  cache (44 MB) and limits.
- `-fmax-type-align=1`: the game's packed structures (`#pragma pack(1)`)
  put data at any address, and 32-bit ARM's VLDR, VSTR, LDRD, STRD, LDM and
  STM fault (SIGBUS, `BUS_ADRALN`) on an address that is not a multiple of
  four, which x86 and AArch64 allow. The watch's 64-bit kernel does not fix
  them up for 32-bit processes. Nothing reached through a pointer is
  assumed aligned, so clang loads it with instructions that work at any
  address.
- No movies (no FFmpeg for this target yet: the game skips them).
- Each of this fork's releases has it (the workflow's `android32` job):
  `fractum-halo-android32.apk`, signed as the other apps are, which updates
  itself from the release asset `chupathingyce-android32`
  (`chupathingyce-android32-release.zip`; refer to "Updates"). A build made
  by hand (`ninja android32_apk`) has the computer's debug key and does not
  update itself; remove it before you install the release's.

On the Galaxy Watch 8 Classic (SM-L505U, Wear OS 6) it starts, shows the
menus inside the circle, and plays Blood Gulch at the display's 60 frames a
second (16.6 ms a frame, the slowest 20 to 30 ms, drawn at 437x328), in
about 200 MB of memory (PSS). The battery's temperature rose from 37 to
40 degrees C in about five minutes of play.

The Galaxy Watch 8 Classic, as Samsung publishes it: Exynos W1000 (five
cores, one Cortex-A78 and four Cortex-A55, 3 nm, up to 1.6 GHz), Mali-G68
graphics (OpenGL ES 3.2, Vulkan), 2 GB of memory, 64 GB of storage, a round
1.34 inch 438x438 display (about 327 dpi), a rotating bezel, Wear OS 6 (One
UI 8 Watch, Android 16, API level 36). One watch (SM-L505U) over adb: a
32-bit Android (`armeabi-v7a`, kernel `armv8l`), the GPU driver `mali`,
1.7 GB of memory of which about 500 MB was available, a 438x438 display.

On a watch the app does these things differently, and on other devices
nothing:

- The HUD is inside the circle. The 4:3 picture is letterboxed into the
  round display, which cuts off its corners, where the HUD has the motion
  tracker, the health and the ammunition. On a round display
  (`display.round_screen`, "auto": as `Configuration.isScreenRound` says)
  the title-safe frame the HUD is laid out in is made smaller about its
  centre until its corners are inside the circle: 72,54 to 568,426 of the
  640x480 screen on a 438x438 display, in place of 48,36 to 592,444.
- The game draws at the lines the display shows: the picture is 437x328 on
  a 438x438 display, so the game draws 437x328, not 640x480, which is less
  than half of the work for the GPU (`display.resolution_limit`, which
  takes 240 to 480 lines; a smaller number draws fewer).
- The touch controls are kept inside the circle, and the toolbar's corner
  buttons (Options, and Import and Export while editing) are on its edge.
  Hide the controls you do not use, or move them, with the touch controls'
  Options (refer to "Touch controls").
- The rotating bezel (or a crown) turns the view in a game, 15 degrees a
  click, to the right for clockwise: one turn of the Galaxy Watch's bezel
  (24 clicks) is one turn of the player. With the touch controls' option
  **Bezel switches weapons**, each click switches weapons instead. In the
  menus, each click moves the selection down (clockwise) or up.
- The game data screen scrolls, with smaller text, inside the circle.

To install the app on a watch:

1. On the watch, open Settings, About watch, Software information, and
   tap Software version until the watch says that Developer options are
   on.
2. In Developer options, turn on ADB debugging and Wireless debugging.
   The watch and the computer must be on the same Wi-Fi network.
3. In Wireless debugging, tap Pair new device. Enter
   `adb pair <address>:<port>` with the address and port that the pairing
   dialog shows (not those of the Wireless debugging screen;
   `adb mdns services` lists both), and then the pairing code.
4. Enter `adb connect <address>:<port>` with the address and port of the
   Wireless debugging screen (not the pairing port).
5. Enter `adb install fractum-halo-android.apk` on a watch with a 64-bit
   Android, or `adb install fractum-halo-android32.apk` (the native 32-bit
   ARM build) on one with a 32-bit Android, such as the Galaxy Watch 8
   Classic (`adb shell getprop ro.product.cpu.abilist` says which). Both are
   on each of this fork's releases and update themselves.
6. Start the app one time, then push the maps (refer to "Game data"); the
   multiplayer maps with `ui.map` are about 300 MB. (The app's download
   buttons were not tried on a watch.)

Settings for less heat and battery (`config.toml`, refer to "Settings"):
`display.max_fps = 30` (Video Setup's Frame Rate: 30, the Xbox's),
`display.resolution_limit = "300"`, `display.shadow_resolution = 128`.
`display.anti_aliasing` is already off on Android.

### The Wear OS emulator

The emulator of the Android SDK has Wear OS images with ARM translation, so
the arm64 app runs on a computer:

1. Install the SDK's command-line tools, then enter
   `sdkmanager platform-tools emulator "system-images;android-36;android-wear-signed;x86_64"`.
2. Enter `avdmanager create avd -n watch8classic -k "system-images;android-36;android-wear-signed;x86_64" -d wearos_large_round`.
3. In the AVD's `config.ini`, set `hw.lcd.width=438`, `hw.lcd.height=438`,
   `hw.lcd.circular=true`, `hw.ramSize=2048`, `hw.cpu.ncore=5`,
   `hw.gpu.mode=host` and `hw.rotaryInput=yes`.
4. Enter `emulator -avd watch8classic`, then install the app and push the
   maps with adb as on a watch.

`adb shell input rotaryencoder scroll --axis SCROLL,-1` turns the bezel
one click clockwise (`SCROLL,1` counterclockwise).

What the emulator shows, and what it does not:

- The guest image build installs, starts, shows the menus and plays. The
  game takes 60 to 110 ms a frame there, because the ARM code is
  translated (Berberis) and the write tracking compares page contents
  ("write tracking: page hashes", refer to "Limits"). This says nothing
  about the speed of a watch, whose processor runs the code itself.
- The native 64-bit build runs the game but shows nothing in the
  emulator: SDL cannot load the OpenGL ES library under the translation
  ("SDL_CreateWindow failed: Could not initialize OpenGL / GLES library").
  Use the guest image build in the emulator.
- The game's process uses about 330 to 450 MB in a game (Blood Gulch); the
  emulated watch has about 1 GB available.
- Not tried: Bluetooth controllers (whether the watch's Bluetooth settings
  pair a gamepad), and the battery and heat of long play.

## How the port operates

### ILP32 code

The data of the game contains 32-bit pointers. The cache files have the
layout of the Xbox memory. The saved games are copies of the memory.
Direct3D resources contain 32-bit physical addresses. Current Android
devices cannot execute 32-bit ARM code. 64-bit pointers change the layout of
the structures that the game reads from its files.

Thus the game is ILP32 AArch64 code: 64-bit ARM instructions with 32-bit
`int`, `long` and pointers, in a 64-bit app.

### The guest image

The guest is the game, the platform layer and a small runtime:

1. clang compiles the guest for `arm64_32-apple-watchos`, the only ILP32
   AArch64 target of clang. The options `-U__APPLE__` and
   `-fno-define-target-os-macros` hide the Darwin environment.
2. `tools/android_asm_convert.py` changes the Mach-O assembly to ELF
   assembly. It renames symbols, but keeps string literals (`.ascii`,
   `.asciz`) byte for byte: they hold tables as well as text.
3. The AArch64 assembler makes the objects.
4. `ld.lld` links the objects with `guest/guest.ld` to a static image,
   `build/android/halo_guest.elf`, at a fixed address above the Xbox memory
   (`include/halo_android_abi.h`).

The APK contains the image as an asset.

The C library of the guest is a part of musl for a new `arm64_32`
architecture (`guest/libc/arch/arm64_32`). It has ILP32 types and a 32-bit
`time_t`, as in the MSVC runtime of the game. Its system calls go to the
host (`syscall_arch.h`). `guest/runtime/guest_thread.c` makes the threads
and supplies the thread pointer and TLS.

### The host library

`libmain.so` is an arm64 NDK library. The activity of SDL3 starts it
(`app/.../HaloActivity.java`). The host library:

- Reserves the address space of the guest below 4 GB: the Xbox memory at
  `0x80000000`, the image, and pools for the memory of the guest
  (`host/host_memory.c`). Refer to "The fixed addresses".
- Loads the image and fills its import table (`host/host_loader.c`).
- Starts the `main` of the game and each guest thread on a stack in guest
  memory, because ILP32 code keeps stack addresses in 32-bit registers
  (`host/host_thread.c`).
- Gives the audio callback of SDL to a thread with a guest stack
  (`host/host_sdl.c`).
- Does the calls of the guest: system calls (`host/host_syscall.c`), SDL
  (`host/host_sdl.c`), OpenGL ES (`host/host_gl.c`), and the file, socket,
  UPnP and DTLS functions of `port/linux/src/posix_*.c` (DTLS with Mbed TLS,
  for internet play with browsers: `posix_dtls.c`).

The guest calls the host through stubs (`tools/android_imports.py`). The
two ABIs use the same registers for 32-bit integers, floats and pointers.
`tools/android_gl_stubs.py` makes the OpenGL ES stubs from
`port/linux/src/gl.h`. `tools/android_posix_stubs.py` makes the stubs of the
`posix_*` functions, which copy the `errno` of the host.

### The fixed addresses

The guest needs the Xbox memory at `0x80000000` to `0x88000000` and the
image above it, to `0x8c000000`. The cache files contain pointers to these
addresses. The Java runtime of Android (ART) also reserves its spaces below
4 GB. On some devices, for example handhelds with a large Java heap (the
AYN Thor, the Retroid Pocket), ART's large object space covers
`0x80000000`. ART fills that space from its bottom, so the part at
`0x80000000` is usually empty.

Thus:

1. The game operates in a process of its own (`:game`), with a fresh Java
   heap. The launcher, the import of a disc image and an earlier game do
   not leave objects there.
2. At the start of that process, `HaloApplication` loads `libmain.so`. Its
   `JNI_OnLoad` reserves the fixed addresses before the Java side
   allocates large objects.
3. If ART's large object space is in the way, the host takes back only the
   part that covers the fixed addresses, and only if no page of it is in
   use (`/proc/self/pagemap`, or `mincore` and the swap of that part if
   the device refuses `pagemap`). The host never takes the other spaces of
   ART. Kernels older than 4.17 (for example the Galaxy S10 on Android 12)
   take `MAP_FIXED_NOREPLACE` as a hint, and the host then also tries this
   step. Older ART (Android 9) backs the space with ashmem
   (`/dev/ashmem/dalvik-free list large object space`); then only `mincore`
   decides, because it sees the pages of the ashmem file.

If the addresses are not available, the game shows a message, and writes
the mappings below 4 GB to `memory_map.txt` in the data folder and to the
log. The message itself names the device, its Android version and Java
heap, and why the addresses could not be had (each mapping in the way, and
whether it was in use), so a screenshot of it is enough to tell the cases
apart: newer devices do not let the Files app open `Android/data`. At the next start, while that file is there, the app offers the native
64-bit build of the same version (refer to "The native 64-bit build"), which
needs no fixed address: a release build downloads it from the release and
installs it over this one, and other builds open the release page. "Try
again" starts the game as usual. A start that works removes the file.

The Halo PC maps contain pointers to their own tag cache, at `0x40440000`
to `0x41b40000`. The host also reserves this range at the start, in the
same way, but the game can start without it. It also reserves the 4.75 MB
above it, to `0x42000000`, if that is free, for the converted models and
level of the largest maps (`port/linux/src/platform.h`); without it, those
maps are refused. ART's main space starts at
`0x12c00000` and is as large as the Java heap of the device
(`dalvik.vm.heapsize`). If that heap is larger than about 700 MB, the main
space covers the range, and the host does not take it. Then the game does
not list or load Halo PC maps: it tells the player so once, when it first
lists its maps and there are Halo PC maps in their folders, and when a game
on a Halo PC map is joined (which it leaves, without downloading the map);
the log shows `cannot reserve Custom Edition maps' tag cache`, and the
header of `debug.txt` says `Custom Edition maps' tag cache not mapped` and
why.

To test the reclaim on any device, set a system property before you start
the game. The app then puts a stand-in for ART's large object space over
the fixed addresses:

- `adb shell setprop debug.halo.art_overlap idle`: the stand-in is empty
  at `0x80000000`. The log shows `reclaimed idle ART range`, and the game
  starts.
- `adb shell setprop debug.halo.art_overlap busy`: a page at `0x80100000`
  is in use. The game shows the message and writes `memory_map.txt`.
- Add `-nopagemap` to either value (`idle-nopagemap`) to test as on a
  device that refuses `/proc/self/pagemap`. Add `-swapped`
  (`idle-nopagemap-swapped`) to also move the objects of the stand-in to
  swap; with `busy`, the page in the fixed addresses too.
- `adb shell setprop debug.halo.art_overlap ""`: normal operation.

### OpenGL ES

The renderer (`port/linux/src/d3d8_gl.c`) uses OpenGL ES 3.0, and some
functions of OpenGL ES 3.2 if they are available:

- The vertex shaders flip y and change the depth range from 0..1. The front
  face winding is inverted.
- BGRA textures go to the GPU as RGBA with a swizzle. If the driver has no
  S3TC (Mali GPUs), the CPU decodes the DXT textures.
- The pixel shaders apply the LOD bias of the sampler.
- The upload changes the byte order of `D3DCOLOR` vertex attributes.
- Dynamic vertex and index data goes into a ring of three buffers, one for
  each frame. On Mali, other methods used too much memory.
- On OpenGL ES 3.2, indexed draws use a base vertex. Before 3.2, the CPU
  changes the indices.
- On OpenGL ES 3.1 and later, the visibility tests (lens flares) count
  samples with an atomic counter, as the NV2A did. OpenGL ES 3.0 tells only
  if a sample is visible. The GPU copies the counters at the end of each
  frame, and the CPU reads the copy two frames later, when the frame's fence
  has passed: a result is the latest count the GPU has finished, as with
  the query buffer of desktop OpenGL. A read of the counters themselves
  waits for the GPU, which halved the frame rate on Turnip (Zink).

`host_gl_wait_frame` in [`host/host_gl.c`](host/host_gl.c) releases an upload
ring slot only after GPU completion. A signaled fence takes the normal path;
if the one-second wait times out or fails, `glFinish` completes queued work
before the slot is reused. Failed fence creation uses the same fallback.
This can stall longer than one second under GPU pressure, but cannot safely
be replaced by treating a timeout as completion. The first fallback is logged.
The contract applies to every Android chip policy and map family, including
frames drawn during loading; it neither reads nor deletes saved games or maps.

[`test_android_frame_fences.py`](../../tools/test_android_frame_fences.py)
compiles the production host fence and upload functions with a delayed fake
GPU. Timeout, wait failure and fence creation failure previously let queued
draws read the next upload's bytes. The test covers those failures, successful
waits and repeated slot reuse. This establishes a synchronization defect found
while investigating [issue #80](https://github.com/chestahh/GulchCE/issues/80),
not that it explains the reported save-folder workaround. An affected-device
comparison across consecutive matches with the original saves retained is
still needed to establish whether that issue is resolved.

### Calling conventions

Some files of the game declare a function differently from its definition,
or call a function without a prototype. On 32-bit x86, this has no effect.
The guest ABI passes floating-point arguments in their own registers and
variadic arguments on the stack. Thus such a call gives incorrect values.

`tools/android_abi_check.py` compares each declaration with its definition
in the LLVM IR. The problems are repaired:

- `hs.c` declared the red component of the script fades as `long`.
- Some files call `error`, `console_printf` or `terminal_printf` without a
  prototype. `include/halo_android_variadic_prototypes.h` gives the
  prototypes.

`guest/runtime/guest_misc.c` supplies the Darwin library functions that the
target calls (`__sincos_stret`, `__exp10f`). The guest compiles without
floating-point contraction, as on x86.

### Game source changes

The port's code tells three things apart, each its own macro, which the
Android build defines all of (`tools/android_build.py`):

- `HALO_ARM64_GUEST`: the guest's ABI (ILP32 AArch64 code in a 64-bit
  process);
- `HALO_GLES`: the OpenGL ES renderer;
- `HALO_ANDROID`: the app (its display, input, files and lifecycle).

The x86 inline assembly is replaced by C (refer to
[port/linux/README.md](../linux/README.md#game-source-changes)).
These changes are in `#ifdef HALO_ARM64_GUEST`:

- Seven `#pragma bss_seg(".bss")` lines are removed. The Darwin target does
  not accept them.
- A stack walker follows the AArch64 frame records. Thus the log of an
  assertion (`debug.txt`) shows the call sites.

The musl of the guest uses its C math, not the AArch64 assembly. The only
assembly of the port is necessary:

- The import stubs. A 32-bit guest cannot keep or go to a 64-bit host
  address.
- The symbol aliases in `guest/libc/src_include/features.h`. The Darwin
  target does not accept alias attributes.

## Geometry uploads

Android selects its rendering fixes once at startup from the chip identity:

| Chip | Geometry fixes | Custom Edition texture fixes |
| --- | --- | --- |
| Qualcomm Snapdragon | On | On |
| MediaTek | Off | On |
| Other identified vendors, including Google Tensor and Samsung Exynos | Off | Off |
| Unknown or conflicting identity | On | On |

The host reads `ro.soc.manufacturer` and `ro.soc.model`, falling back to
`ro.hardware` and `ro.board.platform` on older devices. Phone brand is not
used: Samsung phones, for example, can have different chip vendors. Mali
and PowerVR GPU names alone do not identify a chip vendor. Unrecognized
identifiers retain both fixes. The policy is selected before the game
creates resources, stays fixed for the process, and is logged at startup.
No console command, configuration change or device permission is needed.

With geometry fixes enabled, Android bypasses the persistent geometry
mirror and its cached index extents and uses the upload paths below.
Affected players reported that bypassing the cache resolved stretched or
missing geometry, with some also reporting better performance. The exact
cache failure mechanism remains unconfirmed.

With geometry fixes disabled, Android uses the normal persistent mirror
and fixed stream buffers, without registering static-cache entries or
allocating per-draw pooled buffers. Desktop and web retain their existing
geometry cache and upload paths. These geometry
changes preserve shaders, texture caching and CPU write tracking.
Xbox, Custom Edition and MCC maps keep their existing loaders and resource
paths. `tools/test_android_mirror_uploads.py` checks the bypass with large
and reused ranges, frame-counter rollover and desktop/web cache controls;
it does not substitute for device gameplay validation. The chip and policy
matrix is covered by `tools/test_android_render_policy.py`.

Streamed vertices and indices go into pooled buffers, a buffer for each
draw that no queued draw reads, written with `glBufferSubData` and reused
only after the ring's frame fence (`web_chunk_get`, as the web build does):
unsynchronized writes into the frame's one stream buffer drew some
geometry as long spikes on Snapdragon. Geometry the game writes once (the
models and BSPs of Xbox, Custom Edition and mod maps) gets GL buffers of
its own, filled at its first draw and released when it unloads; a range
whose storage GL cannot allocate is streamed instead.
`tools/test_android_static_geometry.py` checks both with fake GL: no upload
writes a buffer a queued draw reads, and the static ranges' reuse, unload
and reload, address reuse and allocation failure.

## Find problems

- Enter `adb logcat -s chupathingyce` to see the log of the port and the errors of
  the game. `files/logs/debug.txt` is the log of the game.
- If the guest code stops, the log shows the registers and the frame chain.
  To find the functions, enter
  `llvm-symbolizer --obj=build/android/halo_guest.elf <address>`.
- Set `sample_seconds = <seconds>` in `[debug]` of `config.toml`. The log
  then shows the program counter and the frame chain of each guest thread
  at this interval. This finds hangs on devices without root access.
- Set `gl_debug = true` in `[debug]` of `config.toml`. The log then shows
  the OpenGL ES errors.
- The log says which write tracking the app uses: "page protection"
  (devices) or "page hashes" (the emulator, or `debug.memory_watch = false`).

## Limits

- Against the desktop builds: no screenshot or clip buttons (Android's own
  are there), stereo sound only, no HDR output or ray tracing, no mouse
  pointer in the menus, and Halo 2's lighting and shadows as in "Halo 2
  and Halo 3". Halo 2 and Halo 3 levels load with smaller limits, for a
  phone's memory.
The limits of memory, fixed addresses and page size are the usual build's.
The native 64-bit build has the desktop's memory and needs no fixed
address (refer to "The native 64-bit build").

- Bink video is decoded with FFmpeg behind the Bink calls the game makes
  (`port/linux/src/bink_ffmpeg.c`, as on Linux and macOS), built for the
  guest (`tools/android_ffmpeg.py`) and for the 64-bit app
  (`tools/ffmpeg_build.py`). A missing or unreadable movie is skipped.
- The Xbox memory is the 128 MB of a development kit, not the 512 MB of the
  computer builds. Thus the texture cache is 44 MB, not 256 MB
  (`port/linux/include/halo_port_capacity.h`). This is sufficient for the
  Xbox maps and for most Halo PC maps (Portent draws 23 MB of textures in
  a frame). Foundation draws up to 66 MB in a frame: some surfaces then
  show incorrect textures. A larger Xbox memory needs a different address
  for the guest image, which more devices could refuse.
- Halo PC maps need the range at `0x40440000` (refer to "The fixed
  addresses"). Devices with a Java heap larger than about 700 MB do not
  play them.
- The device must let the app reserve the fixed guest addresses, from
  `0x80000000` to `0x8c000000`. If ART uses them, the app shows a message
  (refer to "The fixed addresses").
- The size of the touch controls follows the height of the screen. On a
  tablet they are larger than on a phone. They are a finger wide or larger,
  except on a small screen of high density (refer to "Touch controls").
- Kernels with 16 KB pages (a developer option of Android 15) do not
  operate with this build. The Xbox memory uses 4 KB pages. The native
  64-bit build supports them.
- The x86 Android emulator runs the app through its ARM translation. The
  translation cannot deliver the page faults that the renderer uses to
  notice changed textures. On the emulator the app compares
  page contents once a frame instead ("write tracking: page hashes" in the
  log). This is slower, and texture changes may appear one frame later.
  `debug.memory_watch = false` does the same on a device. The translation
  also has no scalar conversion from floating
  point to an integer in a SIMD register (`fcvtzs s0, s1`, an illegal
  instruction there), so `tools/android_asm_convert.py` writes each as the
  vector form, which leaves the register and the exception flags the same.

## Custom Edition texture storage

When the chip policy enables texture fixes, cached Custom Edition textures
on Android use stable individual allocations,
created on demand with a 128 MiB pixel limit and 8,192-entry limit, outside the
fixed Xbox memory window. This avoids exhausting the old arena with textures
needed in the same frame and avoids re-uploading surviving textures after
compaction. Current-frame entries cannot be evicted. Normal GPU caching,
texture conversion and HUD replacements remain. With texture fixes disabled,
Custom Edition uses the established Xbox texture arena and normal GPU cache.
The blanket GL shadow-state refresh before every draw is disabled on all
Android devices; resource deletion and context changes still invalidate state
where necessary. Desktop, web and other map storage paths retain their
established behavior. Fullscreen behavior is unchanged.

Cleanup releases bindings and GPU copies before pixel/header reuse. Map unload,
cache flush and mod reload release the stored pixels. Diagnostics are limited to
an unload summary and the first allocation failure per cache lifetime in the
normal platform log. No test log files, per-frame reports, texture fingerprints
or uniform readbacks run in the permanent build. The cache can still exhaust
its limit or system memory; normal fallback handling remains available.
