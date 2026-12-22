# Custom Edition maps over BitTorrent

A machine joining a network game on a Custom Edition map it does not have
downloads it, from the other players and from seed boxes, through
BitTorrent; and the machine hosting a game seeds the map it is on, at a
rate that leaves the game's own traffic room. There are some 6,000 Custom
Edition maps, over 500 GB: nobody keeps them all, and this way nobody has
to. No server of this project is needed, as for internet play: peers find
each other through the mainline DHT, and anyone can put a map archive on an
ordinary seed box.

The client is the port's own, in C (`port/linux/src/torrent.c` and the
`torrent_*.c` files beside it): a few thousand lines on the platform
layer's sockets and threads, built into every native port as `p2p.c` is,
so the Linux, Windows, macOS and Android builds all download and seed. The
browser build leaves it out (a page has no TCP or UDP sockets:
`WEB_EXCLUDED_PLATFORM_SOURCES` in `tools/browser_build.py`, with
`port/web/src/web_map_torrents.c` in its place); it reads the site's maps
instead. It speaks the peer wire protocol
(BEP 3), the extension protocol (BEP 10) with the metadata exchange (BEP 9)
and peer exchange (BEP 11), the DHT (BEP 5), UDP and HTTP trackers (BEP 15,
BEP 3) and HTTP web seeds (BEP 19). It does not speak the obfuscation
protocol, uTP or HTTPS. `tools/torrent_check.c` runs it outside the game.

## For players

Nothing to set up. Join a game, and if its map is missing Halo's loading
screen covers the menus while it downloads, its light sweeping from left to
right as the map comes, with the map's name and how much has come ("34 MB of
92 MB (1.2 MB/s, 5 peers)"); when it is there, the join goes ahead by itself.
B stops the download. With `maps.download_screen = false` the menus stay up
and the browser's status line shows the download instead ("Downloading
hugeass.map: 34 MB of 92 MB (1.2 MB/s, 5 peers)").

Joined from Online Games, or left for want of the map (a host whose map
is missing here, after map sharing; a dedicated server moving on to a map
this machine lacks), the map is ChupathingyCE's offer over the main menu
("Download <name>.map from other players and the map archives?", as
`network.map_downloads` says: `"ask"`, `"always"` or `"never"`), and its
panel shows how this download goes ("34 MB of 92 MB (1.2 MB/s, 5 peers)");
once it is there the game is joined again. ChupathingyCE's downloader
(`port/linux/src/map_download.c`) asks the map torrents first and its own
community map repositories (maps.halonet.net and its mirrors) only when
they do not bring the map (the index lacks it, or every source failed).
With `"never"`, nothing is downloaded but what the host sends. Halo PC's
own maps are offered like any other in this fork (ChupathingyCE leaves them
to the player's install, and says so only with `"never"` here).

A game whose host does not send its map (map sharing off, or an OpenCE
build's host that cannot) is downloaded the same way, if the index has the
host's version: the player leaves the game, is told the map is being
downloaded, and joins again once it is there (`download_offered`,
`port/linux/game/map_share.c`).

A map that BitTorrent does not give, because its download fails or brings
nothing for 30 seconds (no peer has it, and no web seed answers), is taken
instead out of the zip that the index names for it in the community's
archives: HaloNet's map repository (maps.halonet.net), then HaloMaps
(halomaps.org), in `maps.archives`'s order ("Downloading hugeass.map from
HaloMaps: 12 MB of 40 MB"). The file taken out of the zip is checked
against the index's info hash, as a torrent's pieces are, and one that is
not the index's is thrown away and the next archive tried
(`port/linux/src/map_archives.c`, `map_archives_zip.c`). When no archive
has it either (or `maps.archives` is empty), the download fails after
those 30 seconds, and ChupathingyCE's downloader asks its repositories. The archives are
fetched over HTTPS, with the self-updater's download (`update_request`,
`update.h`): the Linux, Windows and macOS builds; Android and the browser
have none.

Custom Edition's `bitmaps.map`, `sounds.map` and `loc.map`, which every
Custom Edition map needs, are downloaded the same way when missing. The
map goes into `maps_ce`, ChupathingyCE's folder of Custom Edition maps (a
map of the same name already there, another version, is never touched: the
download goes beside it as `<name>_<hash>.map`, the name OpenCE's map sharing
gives a version, and the game finds the one it plays by its checksum), and is
marked downloaded (its scripts held to ChupathingyCE's tighter rules); a
download interrupted goes on from where it was, next time, from
`maps_ce\downloads`. What is missing is what ChupathingyCE's map families
(`halo_map_families.h`) do not find: the map in `maps_ce`, OpenCE's
`custom_maps` or the older folders, and the resource maps beside them.

A game hosted on a Custom Edition map is seeded while it is hosted, at
`maps.upload_limit` KB a second at most (512 by default), whatever the
number of players downloading.

The settings, in `config.toml`:

| Setting | Default | Meaning |
| --- | --- | --- |
| `maps.torrents` | `true` | Download a map that is missing when joining; `false` never downloads (and never seeds). |
| `maps.download_screen` | `true` | Halo's loading screen over the menus while a map downloads (B stops it); `false` leaves the menus up, with the status line. |
| `maps.seed` | `"host"` | Seed the map the game is on: `"host"` while hosting, `"all"` also while joined, `"off"` never. |
| `maps.upload_limit` | `512` | KB a second the seeding sends at most, in all; `0` for no limit. |
| `maps.download_limit` | `0` | KB a second a download takes at most; `0` for no limit. |
| `maps.torrent_port` | `0` | The TCP port peers connect to, and the DHT's UDP port; `0` picks one. Forward a fixed one on the router to be reachable from behind other routers. |
| `maps.dht` | `true` | Find peers through the mainline DHT. |
| `maps.trackers` | the archive's tracker | Comma-separated `udp://` and `http://` trackers to announce to. |
| `maps.web_seeds` | the archive's web seed | Comma-separated `http://` folders holding the maps by file name, downloaded from too. |
| `maps.archives` | `"halonet,halomaps"` | The community's map archives a map is taken from when BitTorrent does not give it (the download fails, or brings nothing for 30 seconds), out of the zip the index names for it, in this order: `halonet` (maps.halonet.net), `halomaps` (halomaps.org). Empty: none. Linux, Windows and macOS. |
| `maps.torrent_index` | `"map_torrents.txt"` | The index of the maps' torrents, beside `config.toml`. |

A machine behind a router that forwards nothing can still download (it
connects out to seeds), and seeds to peers that can be reached; two such
machines cannot reach each other, as with any BitTorrent client. Internet
play's UPnP does not forward the torrent port yet.

## How a map is known: the index

`port/assets/network/map_torrents.txt` lists every map's torrent, one a
line: the file name, the header checksum, the size, the piece length, the
info hash and the BLAKE2b-256 of the whole file (`blake2b:<64 hex digits>`,
for checking a map got elsewhere without remaking its torrent: `b2sum -l 256`
gives it), then, a column each, the archives' zips that hold it:
`halonet:<zip file name>` (https://maps.halonet.net/maps/<zip file name>)
and `halomaps:<file id>` (https://halomaps.org/hce/detail.cfm?fid=<file id>);
5,827 of the archives' 5,829 lines have at least one (maps approved since,
which no archive holds, have none), which `python tools/map_torrents.py
sources --halonet <folder> --halomaps <folder>` notes from copies of the
archives' zips. The builds put it beside the game as `map_torrents.txt`
(`maps.torrent_index`). It was made from the halomaps.org and HaloNet
archives (5,829 maps, with the three resource maps) by
`tools/map_torrents.py`.

A host's game record names its map and carries the map file's header
checksum as the map version (`cache_files_map_version`,
source/cache/cache_files.c), which is what a client checks its own copy
against. So a map is identified here by its file name and that checksum,
and two versions of a map with one name are two entries. The three
resource maps have a checksum of 0 and are found by name.

Each torrent is a single-file v1 torrent whose info dictionary is exactly
`{length, name, piece length, pieces}`, in that order, with the piece
length a power of two from 256 KB to 8 MB. So a machine that has the file
can make the torrent again from the index line alone: that is how the host
seeds the map it plays, with no torrent file on disk, and how the client
checks a torrent's metadata from peers against the index (its hash must be
the info hash, and its length and piece length the index's). The torrents
have no trackers in them: the game adds `maps.trackers` and
`maps.web_seeds` at runtime, which does not change an info hash, and a seed
box's client adds its own.

To make the torrents and the index from a folder of maps:

```
python tools/map_torrents.py make --maps <folder> [--maps <folder>...]
    --resource-maps <Custom Edition maps folder> --torrents <output folder>
```

which writes `<info hash>.torrent` files (for seed boxes) and merges the
entries into the index, remembering the files hashed in
`<output folder>/.map_torrents_cache.json` so that a rerun hashes only new
ones; it notes each file's BLAKE2b-256 as it goes.
`python tools/map_torrents.py blake2b --maps <folder>` notes the BLAKE2b-256
of an index made before (of the folders' files that are its entries), or
`--hashes <file>` takes what `b2sum -l 256` printed of the maps, on a machine
whose Python lacks BLAKE2. The game reads the hash's column as one more of
the archives' (`map_torrents.c`) and no archive takes it for its own
(`archive_source`, `map_archives.c`), so older builds read the index as
before. `python tools/map_torrents.py check` checks an index against its
torrent files. `tools/test_map_torrents.py` tests the tool.

## The approved map list (this fork)

The index is also the fork's approved map list
(`map_torrents_approved*`, `port/linux/src/map_torrents.h`). Each line has a
`share:<64 hex digits>` column after the BLAKE2b-256: the map sharing hash
(BLAKE2b-256 of `OpenCE map 1`, the file's size as 4 bytes little-endian and
the BLAKE2b-256 of each 256 KB piece: `port/linux/game/map_share_files.c`),
which is what a host offers a joining player. A client takes a host's map
only when that hash is in the index (the resource maps by their names), and
the map repositories' download (`map_download.c`) only a map whose name and
host's version (its header checksum, or the map sharing hash's or the
whole-file BLAKE2b's first 32 bits) are; a fork host offers no other. Anything
else is refused before a byte comes, and the player is told the file name
and the hash (the whole hash from a host's offer; the host's version, its
first 8 digits, in Online Games) and to contact `MAP_APPROVAL_CONTACT`
(@FractumSeraph). The games' checks are the approval: since 2026-11-27 the
tracker takes any torrent (no whitelist).

`tools/map_share_hash.c` prints the map sharing hash of map files (built
with Monocypher: `cc -O2 -o map_share_hash tools/map_share_hash.c
port/third_party/monocypher/monocypher.c`), for a machine whose Python has
no BLAKE2 (the seed box's 3.5); `python tools/map_torrents.py share --hashes
<its output>` notes them in the index, `share --maps <folder>` hashes the
files itself.

### Approving a map

1. Get the file (the player who asked can send it) and check its hash against
   the one the player was told: `map_share_hash <file>`.
2. Add it to the index: `python tools/map_torrents.py make --maps <a folder
   with it> --torrents <the torrents folder>`, which writes its torrent and its
   line, every column included.
3. Put the map on the web seed (`halomaps.fractumseraph.net/maps/`) and its
   torrent in `torrents/`, and seed it. (The tracker has no whitelist, so
   nothing needs adding there.)
4. Commit the index and push it to main: `map-index.yml` publishes it, and
   players' games and the dedicated servers take it within the hour (sooner
   for one that was just refused the map: below), with no release. The next
   release carries it too, as its built-in list.

### The list, fetched

A build carries the index as it was when it was made, so on its own a map
approved later would wait for the next release. Instead the index is
published between releases (`port/linux/src/map_index.h`, `map_index.c`):

- Its second line is its serial, `# serial <n>`: the time its entries last
  changed, in unix seconds, which `tools/map_torrents.py` raises (always past
  the one before) whenever it changes them.
- On every change to `port/assets/network/map_torrents.txt` on main,
  `.github/workflows/map-index.yml` signs it with the fork's release key (the
  `UPDATE_SIGNING_KEY` secret the releases are signed with: `map_torrents.py
  sign`, an Ed25519 signature over `fractum-halo-map-index 1\n` and the
  index's exact bytes, so that it cannot stand for a release's signature or
  the other way round), and puts it and its `.sig` on the `map-index` branch,
  one commit replacing the last. A list whose serial is not past the
  published one's is refused. Such a push does not build a release
  (`build.yml`'s `paths-ignore`).
- The games (every native build, the dedicated servers too; not the browser
  build, which reads its maps from the site) look at `maps.index_url`
  (`https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt`,
  a comma-separated list, empty for none) on a thread of their own when they
  start and every hour while internet play is on (`network.online`), and two minutes after a map was refused as not
  approved, in case it was approved since. They ask for `<url>.sig` first: a
  signature they already know costs nothing more. A new one's list is
  downloaded (16 MB at most), checked against the keys of
  `map_index_key.h` (the fork's release key and its recovery key, not
  ChupathingyCE's), and taken only when its serial is newer than the list in
  use; it is cached in the save root (`map_torrents.signed`: the
  signature's digits, a line feed, the list) and read from there at the next
  start, checked again. A list that does not verify is logged and dropped.
- The game's thread puts a taken list in place of the one in use between
  frames, when no map download is under way (a download holds the index's
  entries), and logs it: `map torrents: the approved map list from <url> is
  in use: serial <n>, <count> maps`.
- The build's own list (`maps.torrent_index`) is always the floor: an older
  list, even one signed, is never taken over it, so an old copy cannot bring
  back a map taken off the list since.

So approving a map is steps 1 to 4, and the push. The tracker's whitelist and
the web seed are still done by hand (step 3).

## Seeding the archive

Anyone can seed: put the maps in a folder, add the `.torrent` files to
any BitTorrent client with that folder as the save path, and let it check
them (the names in the torrents are the files' names). The DHT finds the
seed box; a tracker in `maps.trackers`, or a web seed (a plain HTTP server
with the maps in a folder), makes it found at once. The archive's own seed
box, tracker and web seed are these, and the settings' defaults:

- tracker: `udp://halovps.fractumseraph.net:6969/announce` and
  `http://halovps.fractumseraph.net:6969/announce` (opentracker, built from
  Ubuntu's source package without its whitelist: any torrent is tracked;
  `/usr/local/sbin/opentracker-open`, systemd drop-in
  `opentracker.service.d/no-whitelist.conf`, so Ubuntu's updates to the
  package don't replace it: rebuild by hand);
- web seed: `http://halomaps.fractumseraph.net/maps/` (one version of each
  file name in the index; plain HTTP, as the client has no TLS). Another
  version of a name maps/ already has (166 from the CE3 archive, campaign
  mods saved as `a10.map` among them) is in `maps_versions/<CHECKSUM>/`
  instead, which the seeder seeds from; players get those from peers, not
  the web seed;
- seed box: the same machine, seeding all of them with a libtorrent
  seeder (Transmission could not keep up with some 6,000 torrents); the
  `.torrent` files are in `http://halomaps.fractumseraph.net/torrents/`.

A web seed's file names are percent-encoded in its URLs (some 600 maps'
names have spaces, brackets or letters beyond ASCII).

## How it works in the game

- **Joining** (`ui_widget_port_join`, source/interface; the check itself,
  `ui_widget_port_join_map_fetch`, in `port/linux/game/menu_functions.c`):
  before the join starts, the advertised game's map is looked for in its
  family's folders (`map_family_find`) and its version compared with the
  host's; `map_torrents_fetch` then finds what is missing, the map (absent
  or another version) and each resource map. If anything is missing and
  the index has it all, `map_torrents_fetch` starts
  the downloads and the join waits; the download screen
  (`port/linux/game/download_screen.c`) covers the menus with Halo's loading
  screen (`interface/progress_bar.c`) at the download's share, the menus
  going on behind it without taking presses (with `maps.download_screen`
  off, the browser, LAN, Direct Link or the server browser, shows the status
  line), and once every file is in place
  `map_fetch_update` focuses the game's row and posts the join again. The
  map is looked for in the index by its name and the host's version; a host
  whose version is none of the index's (a build that sends another kind of
  checksum) gets the index's map of that name, when this machine has no
  map of that name at all (one it has is that host's other version, which
  a download cannot change). A
  game no longer listed by then is logged. A download that fails shows why
  for a while. B on the download screen stops the download and the join
  that waited for it (`ui_widget_port_map_fetch_cancel`; what came stays for
  next time). With the screen off, leaving the browser leaves the download
  running; it is let go of only when the game quits.
- **A map changed after joining** (the host changes map in the lobby:
  `cache_files_map_present`, as the host's settings arrive): the files are
  downloaded the same way, and the error the player gets says to join again
  when it is done, instead of where to copy the map from.
- **Seeding** (`map_torrents_playing`): the server tells its map as it
  updates its listing (`network_game_server_list`), the client its as the
  host's settings arrive, and both say none as they are disposed of. The
  map seeded is the host's, or with `maps.seed = "all"` the client's too;
  it is checked (hashed) when seeding starts, which takes a second or two
  for a large map, on the client's thread.
- **The client** (`torrent.c`) runs on a thread of its own, waiting on its
  sockets with `posix_socket_select` and ticking every 100 ms; the game's
  thread calls its API under its lock (`torrent_status_get` for the status
  line, once every half second). Pieces are written to the file as their
  blocks come, and a piece is read back and hashed once whole; a bad one is
  asked for again. Rate limits are token buckets over the whole client.
  Peers come from the DHT, the trackers, other peers (PEX) and incoming
  connections on the listening port; web seeds fetch whole pieces by byte
  range (a server must answer 206 with the range asked for), over
  `TORRENT_MAXIMUM_WEB_SEEDS` (8) connections shared out among the web
  seeds given (those past the eighth are left out). When no peer has given
  the metadata within 10 seconds, the whole file is fetched from the web
  seeds and checked against the info hash; three wrong answers in a row on
  a connection stop that.

## Tests

- `tools/test_map_torrents.py`: the tool's torrents and index, from tiny
  caches made in memory; and the committed index's form.
- `tools/test_map_index.py`: the published list's serial and signature, as
  `map_torrents.py` writes and signs them (a test key) and as the game checks
  them (`map_index.c`, built by itself with that key): a changed list,
  another key's signature and the key's signature without the context are
  refused.
- `tools/torrent_check.c`: the client alone, seeding a file on one port
  and downloading it on another (two copies, on the loopback), as
  `tools/test_linux_port.py` does for the lobby. By hand, with a map from
  the index:

  ```
  torrent_check seed bloodgulch.map 384911e8... 262144 6890 --upload-limit 524288
  torrent_check get bloodgulch.map 13936092 384911e8... 262144 127.0.0.1:6890 out.map
  ```

  which was checked to give the file byte for byte, at the limit (512 KB/s).

## Not yet

- The host could tell a joining client its own torrent port, so the
  client downloads from the host at once without the DHT (a peer hint in
  the join; `torrent_add_peer` is there for it). Left for when the join
  handshake is signed.
- UPnP for the torrent port (internet play's `posix_upnp_forward_udp` does
  UDP only).
- HTTPS trackers and web seeds (no TLS on every port), the obfuscation
  protocol, uTP, IPv6.
- Fetching the index from a URL, so new maps need no new build.
