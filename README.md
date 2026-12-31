# Halo in the browser and on every platform (FractumSeraph's fork)

**Play it now in your browser: [halo.fractumseraph.net](https://halo.fractumseraph.net/)**,
[download it](#download) for Windows, Mac, Linux, FreeBSD and Android, or play it on a
**New Nintendo 3DS: [Fractum Halo 3DS](https://github.com/FractumSeraph/Fractum-Halo-3DS)**
or a **smartwatch: [fractum-halo-android32.apk](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android32.apk)**
(Wear OS watches with a 32-bit Android, such as the Galaxy Watch 8 Classic).

This fork combines [OpenCE](https://github.com/OpenCommunityEdition/OpenCE)
and [ChupathingyCE](https://github.com/ChupathingyCE/chupathingyce), the two
ports of the Halo: Combat Evolved decompilation, and keeps up with both.
Below: what only this fork has, then how it differs from the two, then
everything else. Further down are [ChupathingyCE's](#chupathingyce) and
[OpenCE's](#opence) own pages.

## Only in this fork

Neither OpenCE nor ChupathingyCE has these.

- **Halo on the New Nintendo 3DS.** [Fractum Halo 3DS](https://github.com/FractumSeraph/Fractum-Halo-3DS)
  ([download](https://github.com/FractumSeraph/Fractum-Halo-3DS/releases/latest)) is
  Generalkidd's Halo3DS with this fork's multiplayer: System Link with the
  PC, Mac, Linux and Android builds, internet play with their servers, the
  Online Games list, and Custom Edition maps downloaded as a game needs
  them. It follows this fork's releases.
- **Halo on a smartwatch.** `fractum-halo-android32.apk` is a build for
  32-bit Android, which watches such as the Samsung Galaxy Watch 8 Classic
  (Wear OS 6) have: the HUD laid out inside a round display, the touch
  controls kept in the circle, and the rotating bezel to turn the view or
  switch weapons. It plays at 60 frames a second on that watch and updates
  itself (see [port/android/README.md](port/android/README.md), "Wear OS").
- **A browser version that plays with both projects' players.**
  [halo.fractumseraph.net](https://halo.fractumseraph.net/): no install, on
  computers, phones and tablets, with touch controls, and it installs as an
  app. OpenCE's browser version plays with OpenCE players only, and
  ChupathingyCE has none; this one joins and hosts games with OpenCE and
  ChupathingyCE players on Windows, Mac, Linux and Android, from the game's
  own menus or an invite link, with voice chat and ChupathingyCE's stats.
- **Halo 2, Halo 3 and ODST in the browser and on Android, and their files to
  download.** ChupathingyCE's Halo 2 (Beta), Halo 3 (Beta) and Halo 3: ODST
  (Alpha) modes need a 64-bit computer and your own copy. This fork also plays them alone in the
  browser (**Game settings**, **Game**) and has them in the 64-bit Android
  app, and gets MCC's files for you, with permission: the setup screen's
  MAPS on a computer; on Android the first screen, the **Play** list, the
  import, **Options** and the Guide's
  **Workshop** ([docs/halo2.md](docs/halo2.md)). The app icon's **Change
  game** and the Guide's **SWITCH GAME** go from one to another.
- **Watch games live, or again.** Servers can keep a public copy of every
  game (`network.record_public`): each player's moves, aim and kills, with
  no address or hardware id, held back 30 seconds so that no one watching
  can help a player. Anyone watches them at
  [halo.fractumseraph.net/watch](https://halo.fractumseraph.net/watch/),
  live or afterwards, through any player's eyes, behind them or freely, with
  heatmaps, kill lines, frame stepping and a results card to share.
- **Record your own games.** With RECORD MY GAMES on (Network Setup;
  `network.record_my_games`), the network games you play are recorded on
  your device as you saw them, without anyone's address, to watch in the
  same viewer (**Open a recording** on the watch page). The browser version
  keeps them in the browser, never on a server.
- **Tools against cheaters.** ChupathingyCE's hosts log a hit through a
  wall (refusing it is off by default, but for Halo 2 games); this fork's also check each move
  and hit for shots through solid walls, off aim, teleports and flying,
  and refuse or log them (`network.fair_play`;
  `sv_suspects` on a dedicated server); record every game for their admins
  (`network.record_games`), who watch it with the doubted hits marked; let
  moderators **Watch** any player through their eyes, as Halo PC's
  SightJack did; and share ban lists (`network.shared_bans`), which
  FractumSeraph's servers publish without IP addresses.
- **Every Custom Edition map, over BitTorrent.** OpenCE downloads a missing
  map from the players in the game, ChupathingyCE from community map
  repositories; this fork does both, and also gets it over BitTorrent from
  an archive of all 5,829 maps of HaloMaps.org and HaloNet and the newer ones
  approved since, at [halomaps.fractumseraph.net](https://halomaps.fractumseraph.net/maps/),
  seeded around the clock, each with a torrent
  ([docs/map_torrents.md](docs/map_torrents.md)).
- **The game's maps at the first start.** Both projects need your Xbox disc
  image. This fork's builds also offer to download the maps: the
  multiplayer maps alone (about 0.5 GB, with Custom Edition's shared maps)
  or everything (about 2.3 GB), the campaign's later if you like
  ([Game data](#game-data)).
- **MCC's shared files without Steam.** Some Workshop MCC maps keep their
  textures and sounds in MCC's own shared files. Both projects read them
  from a Steam installation of MCC or a copy you install, and their
  Android apps download them with your Steam account. This fork's builds
  download them from its site the first time such a map is chosen (about
  350 MB, [Shared MCC resources](#shared-mcc-resources)).
- **Invite links that last.** A host's `halo://join/` link can stay the
  same from run to run (`network.lasting_invite`), to post on a website.
- **ChupathingyCE's server on OpenCE's master servers.** With an approved
  publisher key, ChupathingyCE's dedicated server is listed on
  master.opencommunityedition.com too, so OpenCE's server browser shows it
  as a dedicated server ([server/docs/settings.md](server/docs/settings.md#opences-master-servers)).
- **Host the browser version yourself, with online play.** A kit for your
  own computer, a VPS or a plain web host, with the lobby and the gateway
  that let its players join the native builds' games ([Download](#download)).

## How it differs from OpenCE and ChupathingyCE

Where the two projects do the same thing two ways, the fork keeps one
working version. Nothing it sends over the network differs from theirs.

| | This fork | OpenCE | ChupathingyCE |
| --- | --- | --- | --- |
| Platforms | Windows, Mac, Linux, FreeBSD, Android, browser, New 3DS, smartwatch | Windows, Linux, Android, browser (Mac in progress) | Windows, Mac, Linux, FreeBSD, Android (consoles in testing) |
| Online play | OpenCE's newest network version, 46 (hosts announce 45 so that players of 45 and 46 all join); OpenCE and ChupathingyCE players join the same game | OpenCE players of its own version | ChupathingyCE players through its Delta network, and OpenCE players of version 39 |
| Missing maps | From the players, ChupathingyCE's repositories, and the fork's BitTorrent archive; only approved maps are passed between players | From the players | From community repositories and maps.chupathingy.org (a signed index, a list of maps that crash games) |
| Game types | SWAT, Infection, Gun Game, Headhunter, Hardcore, Bomb and Grifball, by ChupathingyCE's rules (its game modes, which play with OpenCE's players), on every version, the browser too | SWAT, Infection, Gun Game, Headhunter, Hardcore | SWAT, Infection, Gun Game, Headhunter, Hardcore, Bomb, Grifball |
| Menus | The Xbox's, Chupathingy's and Halo PC's (`display.menus`) | Halo PC's | The Xbox's and Chupathingy's |
| Sound | OpenCE's mixer, with ChupathingyCE's surround and headphone 3D | OpenCE's mixer | Its own mixer, at the Xbox's levels |
| Voice chat | ChupathingyCE's on Windows, Mac, Linux and Android; OpenCE's in the browser | Its own | Its own |
| On-screen ping | OpenCE's latency meter (`display.latency_meter`) | Latency meter | Ping meter |
| Android app | "Fractum Halo" (`net.fractumseraph.halo`), installs beside the others | OpenCE's app | ChupathingyCE's app |
| Releases | Every build of `main` that passes on every platform; the game updates from them | Every build of `main` that passes | Tested releases, and a nightly |
| Public servers | FractumFFA and FractumKing, which update themselves when empty, and an internet-play broker | OpenCE Fleet (Zenith Hosting) | Its own servers around the clock |
| Halo 2, Halo 3 and Halo 3: ODST | ChupathingyCE's modes (Beta; ODST Alpha), on 64-bit Windows, Mac, Linux and Android, and in the browser (alone); your own copy, or downloaded ([docs/halo2.md](docs/halo2.md)) | No | Its modes (Beta), on 64-bit Windows, Mac and Linux |
| Licence | AGPL-3.0 or later as a whole; the fork's own code is GPL-3.0 or later, so ChupathingyCE can use it ([docs/license.md](docs/license.md#this-forks-own-code)) | AGPL-3.0 or later | GPL-3.0 or later |

### How the projects play together

- **Hosting.** This fork plays network version 46, OpenCE 1.1.0's. Its
  games announce 45, as OpenCE's own hosts do, so OpenCE players of 45 and
  46 join them, with UTF-8 chat and enemy vehicle entry, and for 46 the
  roster preview before joining and the lobby status; SWAT, Infection, Gun
  Game, Headhunter and Hardcore included, and chat at the carnage report. ChupathingyCE players join them through Delta, by the
  fork's wire `chupa-43a`, each sent the game settings of its own version.
- **Joining.** This fork's builds join hosts of versions 11 to 46, in either
  project's form, reading an older host's game settings as it sends them
  and a newer one's as ChupathingyCE's signed table lays them out
  ([docs/delta.md](docs/delta.md), "Layouts").
- **Game modes.** A ChupathingyCE host of its own SWAT or Hardcore turns
  this fork's players away with a notice.
- **Chat.** Both projects' text chats are one, by ChupathingyCE's own
  bridge: OpenCE players' lines reach ChupathingyCE players and theirs
  reach them, on a host of either ([docs/delta.md](docs/delta.md), Chat).

## Download

**The game for Windows, Mac, Linux, FreeBSD and Android**, this fork's
builds of the latest `main` (each push that builds on every platform is a
release, `v<version>-fs.<run>`, the run's number in five digits, as
`v0.9.2-fs.00347`). The game updates itself from these releases, lists
what's new on its UPDATES page, tries a download that breaks off again by
itself, and puts the old version back if a new one fails to start three
times; the Mac
version tells you about a new one and opens its download page. At the
first start it offers to download the game's maps (see
[Game data](#game-data)), and it downloads Custom Edition maps as a game
needs them ([docs/map_torrents.md](docs/map_torrents.md)):

| Platform | Release | Debug |
| --- | --- | --- |
| Windows (64-bit) | [fractum-halo-windows64-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-windows64-release.zip) | [fractum-halo-windows64-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-windows64-debug.zip) |
| Windows (32-bit) | [fractum-halo-windows-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-windows-release.zip) | [fractum-halo-windows-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-windows-debug.zip) |
| Linux (64-bit) | [fractum-halo-linux64-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-linux64-release.zip) | [fractum-halo-linux64-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-linux64-debug.zip) |
| Linux (32-bit) | [fractum-halo-linux-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-linux-release.zip) | [fractum-halo-linux-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-linux-debug.zip) |
| FreeBSD (64-bit) | [fractum-halo-freebsd64-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-freebsd64-release.zip) | [fractum-halo-freebsd64-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-freebsd64-debug.zip) |
| Mac (Apple silicon and Intel) | [fractum-halo-macos-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-macos-release.zip) | [fractum-halo-macos-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-macos-debug.zip) |
| Android | [fractum-halo-android.apk](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android.apk) (or [fractum-halo-android-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android-release.zip)) | [fractum-halo-android-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android-debug.zip) |
| Android, 32-bit (watches) | [fractum-halo-android32.apk](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android32.apk) (or [fractum-halo-android32-release.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android32-release.zip)) | [fractum-halo-android32-debug.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-android32-debug.zip) |
| Dedicated server (Linux x64) | [fractum-halo-server-linux-x64.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-server-linux-x64.zip) | |
| Dedicated server (Linux arm64) | [fractum-halo-server-linux-arm64.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-server-linux-arm64.zip) | |
| Dedicated server (Linux x86) | [fractum-halo-server-linux-x86.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-server-linux-x86.zip) | |
| Dedicated server (Windows x64) | [fractum-halo-server-windows-x64.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-server-windows-x64.zip) | |
| Dedicated server (Windows x86) | [fractum-halo-server-windows-x86.zip](https://github.com/FractumSeraph/OpenCE/releases/latest/download/fractum-halo-server-windows-x86.zip) | |

(Before fs.00222 these files were named `chupathingyce-*`; the game's
updater follows the release's list of files, so older installs update to
the new names on their own.)

**The Android app** is "Fractum Halo" (`net.fractumseraph.halo`, beside
ChupathingyCE's app rather than over it), signed with this fork's key, whose
certificate's SHA-256 fingerprint is
`79:2A:A0:CD:51:3B:A0:22:0A:4E:0E:AD:65:08:33:A8:39:74:79:15:69:FA:49:57:9C:92:47:96:48:A8:85:99`;
each release installs over the one before, and the app updates itself. Its
download page, with how to install it, is
https://halo.fractumseraph.net/assets/android/index.html
(`port/web/assets/android/index.html`). Each release has the app bare as
`fractum-halo-android.apk`, and the native 64-bit build (experimental) as
`fractum-halo-android64.apk`, and the 32-bit build for watches with a
32-bit Android (the Galaxy Watch 8 Classic) as `fractum-halo-android32.apk`
(the same app, installed with `adb install`; port/android/README.md, "Wear
OS"). The debug zip's APK is signed with the build
machine's own debug key, which can differ from one build to the next, and
then does not install over an earlier one.

Each release also has `SHA256SUMS`, the SHA-256 of each of its files
(OpenCE's: `sha256sum -c --ignore-missing SHA256SUMS` checks the downloads)
and, when the workflow has a release key (the `RELEASE_SIGNING_KEY`
secret), `SHA256SUMS.sig`, that file's Ed25519 signature, which
`tools/release_sign.sh verify SHA256SUMS` (OpenSSL 3) checks against
[deploy/release-key.pub](deploy/release-key.pub) (OpenCE's key) or the key
`RELEASE_PUBLIC_KEY` names. The game's self-updater does not go by them: it
checks the release's update files with this fork's own update key
(`updates.json.sig` and each zip's `.sig`, `port/linux/src/update_key.h`).

**The browser version, to host it yourself** (no game data included):

| File | What it is |
| --- | --- |
| [halo-server.zip](https://github.com/FractumSeraph/OpenCE/releases/download/web-latest/halo-server.zip) | Everything to host it: the game, its server, the lobby service for online play, the gateway for native `halo://join` links, and Node.js, for Windows and Linux x64 in one folder you can copy between them. Unzip, put the game's Xbox `.map` files in `halo-server/public/assets/maps/`, and double-click `Start Halo (Windows).bat` (or run `./start-halo.sh`). On Windows, `server\windows\update.ps1` later updates the folder in place. |
| [halo-server-windows-x64.zip](https://github.com/FractumSeraph/OpenCE/releases/download/web-latest/halo-server-windows-x64.zip) | The same for Windows only (smaller). |
| [halo-server-linux-x64.zip](https://github.com/FractumSeraph/OpenCE/releases/download/web-latest/halo-server-linux-x64.zip) | The same for Linux x64 only. [HOSTING-VPS.md](services/selfhost/HOSTING-VPS.md) sets it up on a VPS with your own domain and HTTPS; [HOSTING-STATIC.md](services/selfhost/HOSTING-STATIC.md) puts the page on a web host of its own. |
| [halo-web.zip](https://github.com/FractumSeraph/OpenCE/releases/download/web-latest/halo-web.zip) | The game alone, to put on any web server. Without the lobby service there is no online play. |

The kits' instructions: [services/selfhost/README.md](services/selfhost/README.md).

## Game data

At the first start the game offers to download its `maps/` folder from this
fork's site, https://halo.fractumseraph.net/assets/maps/ (the setting
`data.download_url`; empty turns it off), or to extract it from an Xbox disc
image of Halo: Combat Evolved, as ChupathingyCE's builds do (see its
[Set it up](#set-it-up) below). The download is either:

- **Multiplayer only** (about 0.5 GB): the multiplayer maps, the menus'
  `ui.map`, and Halo Custom Edition's shared maps (`bitmaps.map`,
  `sounds.map` and `loc.map`, into `maps_ce`), which every Custom Edition
  map needs. The campaign's ten maps are left out: the first time a campaign
  level is played, the game offers to download them (about 1.6 GB) and
  waits for them. On Android they come from the touch controls' Options,
  or from the app icon's **Download campaign maps** shortcut (hold the
  icon).
- **Everything** (about 2.3 GB): the campaign's maps as well, and Halo
  MCC's shared files ([Shared MCC resources](#shared-mcc-resources)).

A copy of Custom Edition's shared maps already in `maps_ce` is kept as it
is. The site's `maps.txt` names those three as `custom_maps/<name>` (its
folder beside `maps/`), and MCC's shared files as `mcc_shared/<set>/<name>`
with each one's SHA-256; builds from before this skip such lines.

## MCC maps and campaigns

This fork plays Halo 1 MCC maps, Workshop multiplayer maps and campaign
packages, with OpenCE's support, below: Steam discovery on Windows and Linux,
Steam Workshop downloads and package imports on Android, imports in the
browser, and local installation. ChupathingyCE's Workshop in the Delta Guide
is here too ([its section](#new-halo-mcc-maps)). Compatibility is
experimental; some maps or scripted features may not work correctly. You
still need the [Xbox game data](#game-data) to run the game. Obtain required
MCC resources from your own installed copy of Halo 1 in MCC.

### Windows and Linux

1. Install Halo: Combat Evolved through your copy of MCC on Steam.
2. Subscribe to the Halo 1 Workshop maps or campaigns you want and let Steam finish downloading them.
3. Start the game and open the MCC map or campaign selector.

**Steam Discovery and Campaign Missions are enabled by default.** Existing configurations retain your previous choices. Find these settings under **Settings > Online > Map Sharing > MCC Packages** in Modern menus, or **Settings > Network Setup > Map Sharing > MCC Packages** in the other menu styles.

The game reads installed Workshop packages directly. When a map needs MCC's shared base resources, it can also read them directly from your installed MCC copy. **You do not normally need to extract or copy those resources yourself.** Package-supplied resources take priority, and Steam does not need to stay open while you play.

If a newly downloaded package is missing, reopen the map list or restart the game. If your Steam installation is not detected, set its installation or library folder in the existing `[paths]` section of `config.toml`:

```toml
[paths]
steam = 'C:\Steam'
```

### Android

Download MCC's shared files and Halo 1 Workshop maps directly in the game:

1. Open **Settings > Online > Steam Workshop** in Modern menus, or **Settings > Network Setup > Steam Workshop** in the other menu styles.
2. Sign in with a Steam account that owns **Halo: The Master Chief Collection** and **Halo: Combat Evolved Anniversary**, then complete Steam Guard approval if requested.
3. Use **MCC File Status** to download the shared resources, then **Browse Workshop** to find and install Halo 1 maps or campaigns.

When you join an MCC game while signed in, the game can install its Workshop package and missing shared resources directly from Steam. It checks the package against the host's copy; if it differs or the download fails, the existing host-download prompt remains available. See the [Steam Workshop guide](docs/steam_workshop.md).

**Manual installation remains a fallback:**

1. Copy the complete Workshop package folder, or a ZIP of it, to your phone. Find it on your computer under `steamapps/workshop/content/976730/<workshop ID>`.
2. Keep its maps, resources, JSON files and artwork together.
3. Quit the game, long-press its launcher icon and select **Import MCC maps**.
4. Choose **Workshop package**, then **Choose folder** or **Choose ZIP**, and follow the prompts.
5. Import any required base resources using **Singleplayer shared resources** or **Multiplayer shared resources**. Enable **CAMPAIGN MISSIONS** in MCC Packages for campaign ordering and progression.

See the [Android import guide](port/android/README.md#importing-mcc-packages).

### In the browser (this fork's)

1. Open **Game settings** under the game and press **Add** beside *MCC maps on this device*.
2. Choose the package's folder (a Workshop item's `976730/<workshop ID>` folder, or one with its `.map` files). It is checked and copied into the browser's own storage; nothing is uploaded.
3. Reload the page to play its maps.

Maps that need MCC's [shared resources](#shared-mcc-resources) cannot be added in the browser yet; self-contained packages, and those carrying their own resources, can. MCC maps a host shares are downloaded into the same storage.

### Local installation

Copy the complete downloaded Workshop folder from `steamapps/workshop/content/976730/<workshop ID>` into `mcc_maps`, beside `maps` and `custom_maps`. Keep its contents unchanged: the game reads the nested maps, metadata and previews, showing the authored mod and level names instead of the numeric folder name. Steam Discovery is not required for local packages.

The manual method still works: create `mcc_maps/MyCampaign` and place `.map` files directly inside it, with any supplied `bitmaps.map` and `sounds.map`. Metadata and previews are optional; without them, the menu uses folder/map names and its placeholder picture. **Do not mix resources from different packages.** Enable **CAMPAIGN MISSIONS** for campaign ordering and progression.

If Steam Discovery is unavailable or disabled, required base resources can be copied from your MCC installation into these locations:

| File in your MCC installation | Destination in the game's data folder |
| --- | --- |
| `halo1/maps/bitmaps.map` | `mcc_maps/_shared/singleplayer/bitmaps.map` |
| `halo1/maps/custom_edition/bitmaps.map` | `mcc_maps/_shared/multiplayer/bitmaps.map` |
| `halo1/maps/custom_edition/sounds.map` | `mcc_maps/_shared/multiplayer/sounds.map` |

These are MCC's resources, including its own `custom_edition` directory. Self-contained packages do not need shared resources. See the [package layout guide](docs/mcc_maps.md#installation-and-menus) for manual layouts and supported metadata.

### Selecting a map

Choose **MCC Singleplayer** or **MCC Multiplayer** in the Level Select menu, open the package and select a level on the default PC menu. This is unfortunately not possible on the original Xbox menu.

Campaign Missions is on by default and uses the package's metadata for mission order and progression. Supported titles and previews appear automatically.

## Custom Edition maps

Copy your Custom Edition maps into `custom_maps`, together with `bitmaps.map`, `sounds.map` and `loc.map` from either your Custom Edition or MCC (halo1/maps/custom_edition) installation. Select them under **Custom Singleplayer** or **Custom Multiplayer**.

The Gearbox multiplayer maps, such as Ice Fields and Death Island, can also be copied from your Custom Edition installation. They are not bundled with OpenCE. Maps that require OpenSauce are unsupported.

See the [Custom Edition guide](docs/custom_edition_caches.md) for format support and limitations.

## Playing online

- **Supports up to 128 players** on up to 128 machines and up to 4 players on each device in split screen.

- **Every platform plays together:** Windows, Linux, Android and the browser all support cross-play! On a local network, the native builds can play LAN. Browser players can play each other in rooms over WebRTC ([port/web/README.md](port/web/README.md)).

- **Peer-to-peer internet hosting:** join through the server browser or an invite link. A host lists a game as public in the server browser, or keeps it private for players with the invite link. With the Discord integration, the host can also send the invite through Discord.

- **Online co-op campaign:** with settings for friendly fire, player collisions and the number of enemies as a multiplier based on per player or static. 

- **New gametypes:** SWAT, Infection, Gun Game, Headhunter and Hardcore (Slayer, CTF, Oddball and King), in Select Gametype's OPENCE bank; Edit Gametypes' OPENCE OPTIONS gives any gametype their rules ([port/linux/README.md](port/linux/README.md), "OpenCE gametypes").

- **Voice & text chat:** push to talk (V) or an open microphone (can be changed in the menu's audio settings). Press T for text chat.

- **Map sharing:** a player who does not have the game's Custom Edition map downloads it from the other players.

- **Moderation:** the host can kick and ban players from the scoreboard menu or the `kick` and `ban` console commands. Players can vote to kick. 

- **Scrollable Scoreboard:** the mouse wheel or PageUp / PageDown scrolls through list of players in large multiplayer lobbies. 

- **A new netcode:** each machine moves its own player at once, and the host makes the decision for the game. Refer to [port/linux/NETCODE.md](port/linux/NETCODE.md).

- **Official dedicated server hosting:** [Zenith Hosting](https://zenith.hosting/host/opence) is the official host for OpenCE Fleet. Get your own dedicated servers in one click, managed from one dashboard.

[![Deploy with Zenith](https://cdn.zenith.hosting/buttons/deploy-with-zenith.svg)](https://zenith.hosting/host/opence)

This fork's builds also download them from its site, beside the game's maps
(`data.download_url`), when they aren't there. Choosing a map that needs them
offers the download (about 350 MB) and loads the map once they are here. On
Android the touch controls' Options has **Download MCC shared files**. The
first start's **Everything** includes them. They go into `maps_mcc/_shared`
(`mcc_maps/_shared` where only that folder is). Copies already there, or
found in Steam's MCC installation, are kept. MCC's multiplayer set is the
same file as the Custom Edition `bitmaps.map` and `sounds.map` the site
serves, so a matching copy in `maps_ce` is copied instead of downloaded
again (checked by SHA-256). The browser can't use them yet.

### Hosting and sharing

**Share Maps** in **Server Setup > Map Sharing** covers CE maps and eligible
MCC packages automatically. MCC downloads ask for the joining player's consent
and install separately, preserving their existing copy. Actual base resources
are never sent: each player must provide matching local copies when required.
A Workshop link opens Steam on desktop, with an explicit browser fallback.
The game does not update manually installed or host-downloaded packages for you.

- **Custom Edition:** missing maps and required CE resource files can download from the game's players.

- **MCC:** Android players signed in with Steam can download Workshop packages directly from Steam. Otherwise, the joining player is offered a download from the host. Workshop packages can also offer a link to their Steam page, with a browser fallback on desktop.

Mods are folders of Halo PC tag files, as the Halo Editing Kit and Invader
write them, in `mods/` next to `maps/`: texture, sound, text and model packs
that play over the maps' on your machine only, in any game. Each has a
`mod.toml`. Every mod in the folder is on; the main menu's Mods turns them
off and on and sets the order they load in.
A mod can also hold your own medal icons ([docs/mod-assets.md](docs/mod-assets.md)).
Refer to [docs/mods.md](docs/mods.md).

## The browser build

The browser build is the same game and platform layer compiled to
WebAssembly with Emscripten (`tools/browser_build.py`; `HALO_BROWSER`, which also
selects the Android OpenGL ES code paths). It comes from the web-halo port
(github.com/ecumene/web-halo) merged onto this repository, with:

- touch controls for phones and tablets (`port/web/assets/touch`, after Halo
  Mobile's), aiming through the mouse path (`platform_web_touch_look`);
- installing as an app (`port/web/manifest.webmanifest`, `port/web/assets/pwa`);
- online games through a lobby service (`services/signaling`) and WebRTC,
  and joining native hosts' `halo://join` invites through
  `services/native-gateway`, which speaks this port's internet-play protocol.

Build it with Emscripten 6:

```
python configure.py --release --web-cc /path/to/emsdk/upstream/emscripten/emcc
ninja browser
```

The page needs cross-origin isolation (COOP/COEP headers) and the maps
beside it in `assets/maps/` (served with byte ranges), or the player chooses
an Xbox disc image in the browser. Custom Edition maps come from
`assets/custom_maps/` (listed in its `index.json`) and are kept in the
browser once read (Cache Storage). MCC map packages the player adds (Game
settings, [MCC maps](#in-the-browser-this-forks)) and those a host shares are
kept in the browser's own storage (OPFS), the game's `d:\mcc_maps`, as are
the player's own recordings (`network.record_my_games`, `d:\recordings`),
which never leave the player's device: the replay viewer lists them
(`assets/replay/?mine`; Game settings, Watch), and Game settings' Download
and the viewer's Save give them as `.hrec` files.
The first time a map is played, the page
fetches it and `bitmaps.map`, `sounds.map` and `loc.map` whole, a few large
ranges at a time (`port/web/fetch_path_normalization.js`); joining from the
Server Browser waits for that before connecting, the status line showing
it, because a host gives a joining machine only moments to load the map (a
native host, 15 seconds; a browser host waits 120). `tools/browser_serve.py`
serves a checkout for development. The link refuses WebAssembly signature mismatches
(`-Wl,--fatal-warnings`): a C function called through a prototype that does
not match its definition traps in a browser.

### Where the fork's parts are

- **The browser build** (`ninja browser`, `tools/browser_build.py`, `port/web`): the
  game in WebAssembly with WebGL 2, the page and its online play (rooms,
  invites, quick games, joining native hosts through the native gateway),
  touch controls, installing as an app, Custom Edition maps served by the
  site, maps kept in the browser, voice chat, text chat with ChupathingyCE
  hosts, and ChupathingyCE's Delta (Delta List, Delta
  Peer and Delta Stats) through the site's relay. Its
  details are in [The browser build](#the-browser-build) above.
- **Online services** (`services/`): the lobby service for browser games
  (`services/signaling`), the native gateway that lets a browser join a
  native `halo://join` invite (`services/native-gateway`, Rust), and the
  self-hosting server and its kits (`services/selfhost`).
- **Custom Edition maps over BitTorrent** in the native builds
  (`port/linux/src/torrent*.c`, `map_torrents.c`, [docs/map_torrents.md](docs/map_torrents.md)):
  a map missing when joining (`cache_files_map_present`, ChupathingyCE's
  check) is downloaded from other players, this fork's seed box and web
  seed (http://halomaps.fractumseraph.net/maps/) and tracker
  (halovps.fractumseraph.net:6969), or from the web seed alone when no peer
  has it (the whole file, checked against the index), and a hosted map is
  seeded. ChupathingyCE's map download offer (Online Games,
  `network.map_downloads`) downloads through them first, and asks its
  community map repositories only when they fail.
- **The maps downloaded at the first start** (`sdl_platform.c`,
  `LauncherActivity.java`; `data.download_url`).
- **Voice chat**: ChupathingyCE's on the desktop and Android builds, and
  OpenCE's in the browser build, with the Opus codec built into every port.
- **This fork's MQTT broker**, `halovps.fractumseraph.net:1883`, first in
  `brokers.txt`, and the game's broker limit raised from 4 to 5 for it.
- **Releases and updates of its own**: every push to `main` that builds is a
  release of this repository (`.github/workflows/build.yml`'s release job),
  and its builds update from them (`HALO_UPDATE_REPOSITORY`,
  `tools/ci_build.py`). A release whose Mac build couldn't run (GitHub had
  no Mac free) gets it later from `.github/workflows/macos-late.yml`.
- **A workflow for the browser build** (`.github/workflows/web.yml`): it
  builds the page and the self-hosting kits and puts them on the
  `web-latest` release.

Browser-only code is inside `#ifdef HALO_BROWSER` (or in files only the browser
build compiles); nothing sent over the network is changed.

## License

This fork (Fractum Halo, FractumSeraph/OpenCE) is free software: you can
redistribute it and modify it under the terms of the GNU Affero General
Public License as published by the Free Software Foundation, either version
3 of the License or (at your option) any later version
(`AGPL-3.0-or-later`). It comes with no warranty. The full text is in
[LICENSE](LICENSE).

- **Source code.** Its source is this repository,
  <https://github.com/FractumSeraph/OpenCE>, and each release's source is its
  tag. Whoever plays it over a network (the browser build on
  halo.fractumseraph.net, a game this fork's server hosts) is offered it
  there, as the AGPL's section 13 asks.
- **What it is made of.** ChupathingyCE's code (its base) is under the GNU
  General Public License, version 3 or later, from its 0.8.0
  ([LICENSE.GPL-3.0](LICENSE.GPL-3.0)); OpenCE's is under the AGPL 3.0 or
  later from 19 October 2026 (before that, CC0 1.0). The two licences let
  their works be combined (section 13 of each): the files of each keep their
  licence, and this fork as a whole, and its builds, are under the AGPL
  3.0 or later from the merge of OpenCE's change (2026-10-20). Before that
  merge the fork was GPL-3.0-or-later (from 2026-10-16), and before that CC0
  1.0 (its releases up to v0.7.5c-fs.00131); each stays so.
- **This fork's own code is GPL-3.0-or-later**, with the
  [console SDK permission](#console-sdk-permission) below, so that
  ChupathingyCE (and anyone else under the GPL) can take it: the files that
  exist only here, and this fork's changes to files from either project.
  What stays under the AGPL is OpenCE's own code. Which is which, and a tool
  that tells them apart in a file both have worked on:
  [docs/license.md](docs/license.md#this-forks-own-code).
- **What they build on.** The Halo CE decompilation
  ([punpckhdq/halo](https://github.com/punpckhdq/halo), under the AGPL 3.0
  from 17 October 2026 and CC0 1.0 before, and
  [bnunu/halo-1](https://github.com/bnunu/halo-1), CC0 1.0).
- **Delta.** Delta's code is GPL from ChupathingyCE's 0.8.0; earlier versions
  of it stay CC0 for anyone already using them. The protocol itself
  ([docs/delta.md](docs/delta.md)) is a description anyone may implement,
  under any license, without using this code.
- **Third-party code, fonts and art** keep their own licenses, which are
  beside them (`port/third_party`, `port/assets/fonts`,
  `port/linux/ui/fonts`, `port/assets/prompts`, `port/assets/hud`,
  `port/assets/text_filter`, `port/assets/hrtf`), and the release downloads
  and the web site's `licenses.txt` carry their notices.
- **The talking timer's voice** is recorded by Rose on Toast
  (https://www.instagram.com/NyxFinSharkCat/), under CC BY 4.0
  (`port/assets/sound/talking_timer`).
- **Halo itself is not covered.** The license covers the work of the
  authors. It gives no rights in Halo, its maps or anything else Microsoft
  owns.

### Console SDK permission

Chupathingy's code is also built for consoles by
[Warthog](https://github.com/ChupathingyCE/warthog), and anyone may build
Warthog themselves with a console maker's SDK. This permission covers that:

> **Additional permission under GNU GPL version 3 section 7**
>
> If you modify this Program, or any covered work, by linking or combining
> it with the libraries of a Microsoft Xbox or Xbox 360 software development
> kit (such as the Xbox Development Kit and the Xbox 360 SDK, including
> their `xnet.lib` and Direct3D libraries), or a modified version of those
> libraries, containing parts covered by the terms of those kits' licenses,
> the licensors of this Program grant you additional permission to convey
> the resulting work. Corresponding Source for a non-source form of such a
> combination shall include the source code of the covered work, and need
> not include the source code of those libraries.

The permission only lifts the GPL's own objection. It grants no rights in
Microsoft's libraries, whose own terms still apply, and you may remove it
from your copies (section 7). Chupathingy's and Warthog's own published
builds are made only with free tools and libraries.

---

<a id="chupathingyce"></a>

<p align="center"><img src="docs/icon-160.png" width="120" alt=""></p>

<h1 align="center">Chupathingy</h1>

<p align="center"><b>Your Halo content, everywhere.</b></p>

<p align="center">
<img src="docs/badges/windows.svg" alt="Windows">
<img src="docs/badges/macos.svg" alt="Mac">
<img src="docs/badges/linux.svg" alt="Linux">
<img src="docs/badges/steam-deck.svg" alt="SteamOS">
<img src="docs/badges/android.svg" alt="Android">
<img src="docs/badges/freebsd.svg" alt="FreeBSD">
</p>

<p align="center">
<sub>In testing</sub><br>
<img src="docs/badges/xbox.svg" alt="Xbox">
<img src="docs/badges/xbox-360.svg" alt="Xbox 360">
<img src="docs/badges/wii-u.svg" alt="Wii U">
<img src="docs/badges/switch.svg" alt="Switch">
</p>

<p align="center">
<sub>Community ports</sub><br>
<img src="docs/badges/playstation.svg" alt="PSP, Vita, PS3, PS4, PS5">
<img src="docs/badges/xbox-series.svg" alt="Xbox Series">
</p>

<p align="center">
<a href="https://github.com/ChupathingyCE/chupathingyce/releases/latest">Download</a> ·
<a href="https://docs.chupathingy.org">Docs</a> ·
<a href="https://chupathingy.org">chupathingy.org</a> ·
<a href="https://stats.chupathingy.org">Games online now</a> ·
<a href="https://discord.gg/chupathingy">Discord</a>
</p>

<p align="center">
<a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue" alt="License: GPL-3.0-or-later"></a>
<a href="https://github.com/ChupathingyCE/chupathingyce/releases/latest"><img src="https://img.shields.io/github/v/release/ChupathingyCE/chupathingyce?label=release" alt="Latest release"></a>
<a href="https://discord.gg/chupathingy"><img src="https://img.shields.io/discord/1555995995555365045?label=discord&color=5865F2" alt="Discord"></a>
</p>

<p align="center"><img src="docs/screenshots/hero.jpg" width="820" alt="A Halo CE game on Blood Gulch, looking at the red base"></p>

Chupathingy is a port of the Halo: Combat Evolved decompilation, and we want it to be the best place to play Halo content. It runs on your PC, Mac, Steam Deck, phone and a growing list of consoles, all in the same online games.

You need your own copy of each game. Chupathingy never includes or downloads Microsoft's files.

## What you can play

- **Halo 2 (Beta)**, from your Xbox disc or MCC: the full main menu, multiplayer, split screen, online games, matchmaking, and an early campaign with co-op for up to four players.
- **Halo 3 (Beta)**, from your Xbox 360 disc or MCC: multiplayer, matchmaking, dual wielding and an early campaign with co-op for 2 to 4 players.
- **Halo 3: ODST (Alpha)**, Campaign and Firefight, offline, with two players on one screen.
- **Halo: Combat Evolved**, the Xbox game: the campaign, co-op and every multiplayer map from your disc. It plays like the original, and every extra is a setting.
- **Halo PC, Custom Edition and HaloMD maps**, beside the Xbox maps.
- **MCC Workshop** maps and campaigns for Halo CE, and Workshop maps for Halo 2 and Halo 3, from your Halo: The Master Chief Collection on Steam.
- **Halo CE+ Xbox**, VKMT's map pack, with its own menus.
- **SPV3**, the SPV3 team's campaign mod.
- **Stubbs the Zombie (Beta)**, all twelve levels, with two players on one screen if you like.
- **Shadowrun**, FASA's unreleased prototype on Halo's engine. Early.

Halo 2 and Halo 3 run through Project Ark, which started as [Lord BirchWood](https://github.com/BirchWoodGod)'s work.

See [Compatibility](docs/compatibility.md) for every platform, set of files and mod, [What plays where](docs/features.md), [Known issues](docs/known-issues.md) and [What's new](docs/whats-new.md).

<p align="center">
<img src="docs/screenshots/game-halo-xbox.jpg" width="32%" alt="The Silent Cartographer's beach, Marines fighting the Covenant">
<img src="docs/screenshots/game-custom-edition.jpg" width="32%" alt="Death Island, a Halo PC map, by the sea">
<img src="docs/screenshots/game-mcc-workshop.jpg" width="32%" alt="Combat Revolved, a Workshop campaign from MCC, in game">
<br>
<img src="docs/screenshots/game-project-ark-halo-2.jpg" width="32%" alt="Halo 2 in Project Ark">
<img src="docs/screenshots/game-project-ark-halo-3.jpg" width="32%" alt="Halo 3 in Project Ark">
<img src="docs/screenshots/game-spv3.jpg" width="32%" alt="The Silent Cartographer's beach in SPV3, with its own HUD">
<br>
<img src="docs/screenshots/game-ce-plus-xbox.jpg" width="32%" alt="Abyss, a Halo CE+ Xbox map">
<img src="docs/screenshots/game-stubbs.jpg" width="32%" alt="Stubbs the Zombie in a city park at night">
<img src="docs/screenshots/game-shadowrun.jpg" width="32%" alt="The Shadowrun prototype, with its own HUD">
</p>

## Get started

1. Download Chupathingy from the [Releases page](https://github.com/ChupathingyCE/chupathingyce/releases/latest): the zip for Windows or Mac, the AppImage for Linux, or the APK for Android.
2. Start it. The first time, the Welcome screen (**ADD YOUR MAPS**) opens.
3. Pick **COPY FROM MY XBOX DISC IMAGE** and choose your Halo disc image (`.iso` or `.xiso`). It copies about 2 GB of maps.
4. In **PLAY**, pick **Halo**. For online games, pick **MULTIPLAYER**, then **ONLINE GAMES**.

The Welcome screen also takes Halo PC or Custom Edition (**ADD HALO PC OR CUSTOM EDITION TOO**), or a `maps` folder you already have. If Windows warns you the first time, choose **More info**, then **Run anyway**. On Android, open the APK to install it, then start Chupathingy and pick your disc image.

[Getting Started](https://docs.chupathingy.org/getting-started/) goes step by step for each device, and [docs/install.md](docs/install.md) covers which build to pick and where your files go.

## Platforms

| | |
| --- | --- |
| **Computers and phones** | Windows, Mac, Linux (and the Steam Deck), Android and FreeBSD, all 64-bit. ChupathingyCE's last 32-bit build is [0.9.3](https://github.com/ChupathingyCE/chupathingyce/releases/tag/v0.9.3); this fork still releases [32-bit Windows, Linux and Android](#download). |
| **Consoles, in testing** | [Xbox](https://github.com/ChupathingyCE/warthog-xbox#readme), [Xbox 360](https://github.com/ChupathingyCE/warthog-360#readme), [Wii U](https://github.com/ChupathingyCE/warthog-wiiu#readme) and [Switch](https://github.com/ChupathingyCE/warthog-switch#readme), as homebrew. |
| **Community ports** | [Xbox Series](https://github.com/ChupathingyCE/warthog-UWP#readme), [PS3](https://github.com/ChupathingyCE/warthog-ps3), PSP, Vita, PS4 and PS5. |

Halo CE runs on all of them. Halo 2, Halo 3, Halo 3: ODST and Shadowrun need 64-bit Windows, Mac or Linux. Halo 2, Halo 3 and Halo 3: ODST are early on Android and in the browser, and Stubbs the Zombie plays on Android too. Every download is in [docs/install.md](docs/install.md#download), and the consoles have [their own page](https://docs.chupathingy.org/consoles/).

## Compatibility

- Halo CE plays with Legacy players (OpenCE-compatible clients) in both directions. Every pull request runs a wire test, and a game against a real OpenCE build runs every night.
- For Halo 2 and Halo 3, play on the same version as the host, with the same set of files: MCC, Xbox or Xbox 360. On the twelve maps the Xbox shipped with, Halo 2 players on MCC and Xbox files can play together.
- ChupathingyCE's desktop builds are 64-bit. This fork has 32-bit Windows and Linux builds too, for Halo CE.
- Your saves, profiles and settings carry over when you update.

The tables are in [docs/compatibility.md](docs/compatibility.md).

## Online

<p align="center"><img src="docs/screenshots/online-games.jpg" width="70%" alt="ONLINE GAMES, with the Halo 2 and Halo 3 game lists below it"></p>

Computers, phones and consoles play in the same games.

- **ONLINE GAMES** lists the games being played now. Halo 2 and Halo 3 have their own lists.
- **FIND GAME** is matchmaking, in beta. Pick a playlist, alone or with your party, and we put you in a game on one of our servers. Halo 2 and Halo 3 have it in their own menus.
- **Host a game** from the game, or play on your own network with **SYSTEM LINK PLAY**. **DIRECT IP**, at the end of the System Link list, joins a game by its address.
- **Delta** is our network: your profile, friends, parties and stats. Open the Delta Guide with **F3** (the backslash key on a Mac) or the controller's **Guide** button. You can play without a profile.
- Custom Edition players on Halo PC can join servers that allow it. Players on Legacy builds can join too when the network versions match, and their games are in the **LEGACY** list.

More in [Online](https://docs.chupathingy.org/online/). To run a server, see [Hosting and Servers](https://docs.chupathingy.org/hosting-and-servers/) and the [server guide](server/README.md). See who's playing on [stats.chupathingy.org](https://stats.chupathingy.org).

## Mods and maps

- **Custom Edition maps** go in their own folders beside the Xbox maps. Join a game on a map you don't have, and the game can get it from the host once you allow it.
- **MCC Workshop** maps for Halo CE, Halo 2 and Halo 3 come from the Delta Guide's **WORKSHOP** page, if you have MCC on Steam. Halo 2 and Halo 3 Workshop maps play on MCC's files. [How](docs/mcc.md).
- **SPV3 3.3.0** installs from **ADD SPV3** on the setup screen's **MAPS** page. [How](docs/spv3.md).
- **Lua** scripts for Chimera run in the game, and SAPP scripts run on servers.
- **Forge**, the map layout editor, is in the Multiplayer menu on computers.

More in [Maps](https://docs.chupathingy.org/maps/) and [Mods and Lua](https://docs.chupathingy.org/mods-and-lua/), and every map folder is in [docs/maps.md](docs/maps.md).

## Help

- [Troubleshooting and FAQ](https://docs.chupathingy.org/troubleshooting-and-faq/) and [Fixing problems](docs/play/fixing-problems.md)
- [Reporting bugs](https://docs.chupathingy.org/reporting-bugs/): post in #bug-reports on the [Discord](https://discord.gg/chupathingy), with your logs
- [Settings](https://docs.chupathingy.org/settings/) and [Controls](https://docs.chupathingy.org/controls/)
- [Halo 2 and Halo 3](https://docs.chupathingy.org/halo2-and-halo3/), [Stubbs the Zombie](docs/stubbs.md), [SPV3](docs/spv3.md) and [Shadowrun](docs/shadowrun.md)

## Build it

```sh
python3 configure.py && ninja
```

[docs/building.md](docs/building.md) has every platform and option, and [For developers](docs/developers.md) has the rest of the technical docs.

Want to help? Read [CONTRIBUTING](CONTRIBUTING.md) and come say hi on the [Discord](https://discord.gg/chupathingy). Most of our issues are plans, not bugs. [What's coming](docs/roadmap.md) has the plan by milestone, and the [board](https://github.com/orgs/ChupathingyCE/projects/1) has every item.

[Ko-fi](https://ko-fi.com/milenko) and [Patreon](https://www.patreon.com/c/chupathingy) pay for the site and the servers.

## Generative AI

The port Chupathingy began as a fork of was made with heavy use of generative AI, and some of that code is still here. We're replacing it as we rebase onto the decompilation and check it against the original programs. We use AI tools like any other tool: a person decides what to build, reviews every change, tests it, and is responsible for it. Contributors follow the same rule ([CONTRIBUTING](CONTRIBUTING.md#using-ai-tools)).

## License

GPL-3.0-or-later (releases up to 0.7.5d stay CC0); the Steam modules are MIT. Details and the console SDK permission: [docs/license.md](docs/license.md). It gives no rights in Halo or anything else Microsoft owns.

## Credits

Chupathingy was started by [Milenko](https://github.com/MrMilenko).

**Contributors:** [BirchWoodGod](https://github.com/BirchWoodGod), [chestahh](https://github.com/chestahh), [GuvenHuso](https://github.com/GuvenHuso), [xshxdex98](https://github.com/xshxdex98), [JizzyRivers](https://github.com/JizzyRivers), [thelinkin3000](https://github.com/thelinkin3000), [Mayo1970](https://github.com/Mayo1970), [Renkoto](https://github.com/Renkoto), [JoshRob297](https://github.com/JoshRob297), [HiIAmMoot](https://github.com/HiIAmMoot), [Tyberious](https://github.com/Tyberious), ugoboom (Zebouski), [startupfoundry](https://github.com/startupfoundry), [pastudan](https://github.com/pastudan), goatbutt and the OpenH1 team, [hkmodd](https://github.com/hkmodd), mOTA-lEV ([OpenCE-Faber](https://github.com/SutlabSol/OpenCE-Faber)), PeterRichardsonGolf, [NinjaMilez](https://github.com/NinjaMilez), [fate6](https://github.com/fate6), [FulGerNet](https://github.com/FulGerNet), [oatkrs](https://github.com/oatkrs), [lantos1618](https://github.com/lantos1618), [pfista](https://github.com/pfista), [nsafran1217](https://github.com/nsafran1217), [zimm3rmann](https://github.com/zimm3rmann), [saulob](https://github.com/saulob), [bitmoda](https://github.com/bitmoda), natsu-anon and V ([Scarlet-Noble](https://github.com/Scarlet-Noble)). Who did what is in the git history and [docs/permissions.md](docs/permissions.md).

**Special thanks:** [bnunu](https://github.com/bnunu) and MrBruh; [kirklandsig](https://github.com/kirklandsig), whose [Halo 2 decompilation](https://github.com/kirklandsig/halo2-decompiled) many of Halo 2's rules were written from; Lord BirchWood for the Halo 2 and Halo 3 screenshots; Halo Classic Hub (Punny88) for Shadowrun's lobby, arena layouts and the RNA Yard R6 build; Masterz1337 for SPV3 help; Sabriel and ugoboom for the Halo PC map reports; Sabriel, roundzabout and Mega for Grifball playtesting; Guven and hispanorum; nickarcade for a security report; and the teams behind [Chimera](https://github.com/SnowyMouse/chimera) (SnowyMouse, Aerocatia, Cambidd; its Lua scripting by JerryBrick, its Lua HUD and menu functions by JerryBrick and Sledmine), [OpenSauce](https://github.com/HaloMods/OpenSauce) (Kornner Studios), [reclaimer](https://github.com/Sigmmma/reclaimer) (Sigmmma), SPV3, HaloNet, the HAC2 map repository and [MacGamingMods](https://macgamingmods.com).

**Testing:** FASTNOOB, FLTHY, Fujibayashi Kyou, Mega, OpenRift, roundzabout, Sabriel, Shadow Phoenix, snapchipper, TanFlo, ugoboom and Wonka.

**Console testing:** BoganEsky, claire, deeechrome, grizz_85, JanusDuo, LD50 II, LukeShortCloud, magoostus, re4thewin, The Real Napsta, TomiG117, UncookedMoa, X-ISO, xpb4me and Xiyl.

<details>
<summary><b>Notices</b></summary>

- Dynamic Lighting, Dynamic Shadows and shared renderer optimisations by
  [chestahh](https://github.com/chestahh), originally developed for
  [GulchCE](https://github.com/chestahh/GulchCE). [Original OpenCE port](https://github.com/chestahh/GulchCE/tree/035f47bb8fc682675456323dbb3095b506502ec6).
  Used under GPL-3.0-or-later; our changes are in the git history.
- Stencil shadows after V (Scarlet-Noble)'s
  [Halo 2 Enhanced](https://github.com/Scarlet-Noble/halo2-enhanced); shadow
  volume method after id Software's Doom 3 source (GPL).
- The profile cards on SELECT PROFILE are based on work by
  [chestahh](https://github.com/chestahh) (OpenCE), relicensed GPL-3 by him.
- Headhunter and other work by GuvenHuso and chester from OpenCE are used
  under GPL-3.0 with their permission.
- Based on work by goatbutt and the OpenH1 team, used under GPL-3.0 with their permission.
- mOTA-lEV's [OpenCE-Faber](https://github.com/SutlabSol/OpenCE-Faber) work is used under GPL-3.0 with his permission.
- High-res HUD art on the Xbox maps by Aerocatia and Jessie, from
  [Halo PC Restored](https://github.com/Aerocatia/halopc-restored), used with
  Aerocatia's permission (`port/assets/hud/NOTICE.md`).
- HD controller buttons by DKrumpp, used with permission
  (`port/assets/buttons_hd`); not under our license. Controller button icons
  by snapchipper (CC0). The Duke's Dark Gems buttons by saulob and MrBruh,
  from OpenCE before its license change (CC0), by way of OpenH1
  (`port/assets/buttons_dark`). The Xbox 360 and Xbox Slim buttons are
  chester's redraws from OpenCE, used under GPL-3.0 with his permission
  (`port/assets/buttons_360`).
- Grifball: SlappyThePirate's "Grifball Beta" court, used with credit; the
  map isn't included.
- Fonts: Cyborg Interface Gothic by fizzy, Chupathingy Titles (Halo Classic
  Title by Aaron Summers, brought in by OpenRift), Overpass, Noto Sans and
  Hack (SIL OFL, CC0, MIT);
  Kenney's Input Prompts (CC0).
- Platform logos from [Simple Icons](https://simpleicons.org) (CC0) and
  Wikimedia Commons; the names and logos are their holders' trademarks, used
  only to identify platforms. [BSD Daemon used with permission.](http://www.mckusick.com/copyright.html)
- Libraries (SDL3, FFmpeg, bgfx, Lua, Mbed TLS, Opus, Jolt Physics in
  Rukus, our physics module, and others): every download carries their
  notices and full license texts in `THIRD-PARTY-NOTICES.txt`.

</details>

## Where it came from

Chupathingy began as a fork of OpenCE, a port of the Halo: Combat Evolved decompilation, and has been its own project since October 9, 2026. Since then we've rebased a large part of the code onto the decompilation itself, [punpckhdq/halo](https://github.com/punpckhdq/halo), and filled in the rest with our own work on the original programs: the Halo and Stubbs the Zombie Xbox executables, and Halo Custom Edition's game and dedicated server. No Microsoft files are in this repository.

OpenCE fixes from before its license change keep their authors in the history. The icon is MrBruh's helmet, with tusks.

---

<sub>Chupathingy is an unofficial fan project. It isn't affiliated with or endorsed by Microsoft, Xbox Game Studios, Bungie or Halo Studios. Halo is a trademark of Microsoft. No game files are included: you bring your own copy. The code is released under the GNU GPL, version 3 or later (see [License](#license)).</sub>

---

<a id="opence"></a>
## OpenCE

[OpenCE](https://github.com/OpenCommunityEdition/OpenCE) is the port of the
Halo: Combat Evolved decompilation (the Xbox build 2342, from
[bnunu/halo-1](https://github.com/bnunu/halo-1), a fork of
[punpckhdq/halo](https://github.com/punpckhdq/halo)) to Linux, Windows and
Android, which ChupathingyCE and this fork build on. Everything here comes
from it first:

- **The game, running natively** (no emulator): the decompiled game's C
  sources, compiled as they are, on a platform layer that stands in for the
  Xbox (Direct3D 8 on OpenGL, DirectSound and XInput on SDL3, files,
  threads, sockets), on Linux, Windows and Android (an ILP32 AArch64 guest
  in a 64-bit app).
- **Multiplayer**: system link games of up to 128 players on up to 128
  machines, Linux, Windows and Android together; internet play by invite
  link with no server of the project's; a new netcode in which each machine
  moves its own player at once and the host decides
  ([port/linux/NETCODE.md](port/linux/NETCODE.md)); voice chat; votes to
  kick; network co-op.
- **The PC version's menus**, the Server Browser, high-resolution HUD, text
  and controller buttons, widescreen, frame interpolation, field of view
  and viewmodel settings, and every setting in `config.toml`
  ([port/linux/README.md](port/linux/README.md#settings)).
- **Halo PC Custom Edition maps**, refused with a clear reason when they
  need OpenSauce, and **Halo MCC maps** from Steam's Workshop or a package
  ([docs/mcc_maps.md](docs/mcc_maps.md)).
- **New game types**: SWAT, Infection, Gun Game and Hardcore.
- **Touch controls** on Android, and the menus by touch.
- **Its own browser build** (`ninja web`, `tools/web_build.py`,
  [port/web/README.md](port/web/README.md)), played at
  [halocombatevolved.com](https://halocombatevolved.com/): browsers play
  each other in rooms over WebRTC, and the native builds take a browser's
  WebRTC on their internet play's socket. It is in this repository beside
  this fork's browser build (`ninja browser`), which is the one this fork's
  site plays.
- **A dedicated server** in the game itself (`halo --server`,
  [docs/dedicated_server.md](docs/dedicated_server.md)): a rotation of
  games, a web admin page, RCON, and master servers that list it under the
  server browser's DEDICATED
  ([docs/master_protocol.md](docs/master_protocol.md)).
  [Zenith Hosting](https://zenith.hosting/host/opence) is OpenCE's official
  host for its dedicated servers (OpenCE Fleet): a server in one click,
  managed from one dashboard.
- **Updates itself** from its releases.

Its own documents: [port/linux/README.md](port/linux/README.md) (controls,
menus, settings, internet play, how the port operates),
[port/windows/README.md](port/windows/README.md),
[port/android/README.md](port/android/README.md) and
[AGENTS.md](AGENTS.md) (the project's layout and rules). Its Discord:
[discord.gg/9gqcHyr5km](https://discord.gg/9gqcHyr5km).

### Profiling builds (OpenCE)

A profiling build records where the game spends its time, for
[Perfetto](https://ui.perfetto.dev/) and `tools/net_report.py`. The 32-bit
Linux and Windows builds and the Android app have one; the 64-bit builds,
the dedicated server and the browser build are built as without the option.

1. Enter `python configure.py --profile`, then build as usual (not with
   `--pgo=train`).
2. Start a recording: enter `profile_record` in the console (or the telnet
   console), or set `debug.profile_record = true` in `config.toml`. To
   record each game of a session, also set
   `debug.profile_record_when = "game"`.
3. Stop it: enter `profile_stop`, load another map, or quit.

| Command | Result |
| --- | --- |
| `profile_record [seconds]` | Starts a recording. With a number of seconds, it stops after that time. |
| `profile_stop` | Stops the recording. |

The game writes numbered `.part<n>.json` files under `profiles/` in its data
folder and logs their paths; they stay after the recording stops. Logs go to
standard error; a Windows release build without standard error writes them
to `halo.log` next to `halo.exe`. `python tools/net_report.py
<recording.part1.json>` reads a recording as tables, and writes
`<recording>.summary.txt`, a short text file.

`debug.profile_memory` sets a recording's memory in MB (default 256, from 4
to 1024). A recording has no length limit: the game writes a part each time
the memory is full. See the settings in
[port/linux/README.md](port/linux/README.md). On Android, the files are in
`/sdcard/Android/data/net.fractumseraph.halo/files/profiles/` (copy them with
`adb pull`). A profiling build plays with normal builds.

`python tools/ci_build.py linux profile` builds it as the GitHub workflow
does; the workflow builds it only in a run started by hand with its
`profile` box ticked.

## Testing

The tests are listed in [AGENTS.md](AGENTS.md) ("Testing"). Most run
without the game data, in GitHub Actions too.

One check needs the retail maps, so it runs on your own computer (or on a
self-hosted runner), not in GitHub Actions: `tools/net_compare.py` plays
two builds together in a network game on one computer and checks that they
stay in step. Run it when a change can alter how a build calculates the
game, as a change to the simulation, the compiler or the maths does,
before it is merged. For example, to check a build with such a change
against a build without it:

```sh
python configure.py --release
ninja windows
```

Each game prints PASS or FAIL. A FAIL names the first player, tick and
value that differ. Refer to "Comparing two builds" in
[port/linux/NETCODE.md](port/linux/NETCODE.md).
