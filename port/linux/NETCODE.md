# Distributed netcode

The Xbox game plays system link in lockstep: clients send their input to
the host, the host sends every machine every player's input for each 30 Hz
tick, and every machine simulates the whole game from them, waiting for
each tick's update. A client therefore sees its own movement and shots a
full round trip late, and any machine whose simulation differs in the last
bit goes out of sync.

The native builds replace that (they no longer have the lockstep netcode)
with a "distributed" model of the kind public talks and articles describe,
keeping the 30 Hz tick: a client predicts its own player and the host is
the authority on everything else, sending each client what it needs most
often (Bungie's GDC 2011 talk on Halo: Reach's networking, "I Shot You
First"; Riot's articles on VALORANT's netcode; Quake III's and Source's
client prediction; Glenn Fiedler's articles on networked physics). How
often, how far an error glides and how far the host takes a client's word
are our own numbers, measured on our own rig ("Where the numbers come
from", below):

- **Every machine ticks on its own clock.** Nobody waits for anybody: a
  client no longer runs only the ticks the host has sent. A client's clock
  starts with the host's first game update and takes the host's time from
  it (at a game's start as at a late join), so every machine reads the
  game's timers alike.
- **Own player predicted.** A client drives its own player (and the
  vehicle it drives) from its local input at once. Remote players are
  driven by the inputs the host relays every tick, the latest one held
  until a newer arrives.
- **Actors driven.** Only the host runs the AI. Each tick it sends its
  clients the control its actors gave their units (how they move, where
  they face, aim and look, their trigger and buttons, their animation
  impulses) with the units' state, those near a client's players every
  tick and others less often; a client drives each unit with the latest
  it has, as it drives a remote player's, until it hears nothing of it for
  two seconds (`port/linux/game/network_actors.c`). A recording's control
  goes the same way, a vehicle's too (a cutscene's dropships, and the
  Falcons that fly their recordings): possessed and kept active as on the
  host, it keeps that control rather than take its driver's, and updates
  where a cutscene's camera watches it, far from the players. The host's
  path still places a vehicle no player drives, but its speed, its wheels'
  turn and its seat's power, which its rotors, wheels and engine animate
  by, are what the control makes of them.
- **Co-op.** A network game on a campaign level with no game engine
  (Create Game's Map screen, its SINGLEPLAYER maps, over LAN and the
  internet) is co-op. Only the host runs the
  level's scripts and spawns players. `network_coop.c` sends the clients
  everything the scripts do that they would otherwise miss:
  - every tick: the cinematic, camera, screen fade, the HUD settings the
    scripts control (what is shown, the mission timer), the skip vote, and
    which teams are allies and friends (the scripts' allegiances, so the
    marines are the players' allies on every machine);
  - once each, numbered so nothing is applied twice: script sounds,
    chapter titles, help and objective text, "Checkpoint" messages, screen
    shake, nav points, custom animations on units and scenery, and units
    opening and closing (dropships' doors);
  - device groups (doors, elevators, switches; a client sets none itself,
    and its player's use of one is relayed to the host), and each device's
    position and power as it changes: a client puts its device where the
    host's is once that stops, or if they drift apart while it moves;
  - which named objects exist, so scripted creates and deletes match.

  The host resends script nav points when a machine joins and every two
  seconds, up to eight markers a tick. A team shares a list until a script
  addresses an individual unit. Each player on that team then gets up to
  64 markers for their unit. The last script call for a flag or object
  wins, whether it addressed the team or the unit. A new unit starts with
  its team's markers. A resend already in progress finishes before the
  next begins. The event format and network version are unchanged.

  The camera sent is the host's first local player's. A dedicated server
  has no local player, so while the scripts have the camera
  (`camera_control`) its first observer films their camera as a player's
  would (`director_unattended_scripted_camera`, director.c); before, it
  never ran, and every client watched a cutscene from the world's origin.
  Only the camera's values changed: no network version. A dedicated server
  of an earlier build still sends that camera, which stays as a map's start
  leaves an observer (at the world's origin, looking down x), where no shot
  is. A client that gets it keeps the cutscene's view but watches the
  cutscene's actors instead (`client_watch_cutscene`, network_coop.c): the
  unit the host's scripts last started a custom animation on, which every
  build sends, else its own player, framed as spectating frames a teammate
  the scripts hold.

  The scripts' looping sounds (music, ambience, a cutscene's music and
  dialogue) are resent every two seconds, so a machine that joins hears
  them. The resends of one that plays once (a fake impulse looping sound)
  say how many milliseconds ago the host started it (the event's `target`),
  and a machine that starts it from a resend starts it there
  (`coop_sound_sync.c`): a start sound that has played out is skipped, the
  part playing starts at the permutation and block that time falls in, and a
  sound that has played out does not start. Each machine still picks its own
  pitches and permutations. A start with no time (`NONE`: the scripts' own
  start, and every start from a host built before this) plays from the
  beginning, and a client built before this ignores the time, so neither
  needs a new network version.

  A client that misses a looping sound's stop can hear it over the next
  one. The host can retry up to 32 stops at once, three times each, half a
  second apart. Fresh event numbers let clients that heard later events
  still apply the stop. Starting the same sound again cancels its retries.
  A full retry list still allows an immediate stop. If the event queue is
  full too, the host keeps the sound on its list until it can send or
  queue the stop. Older clients already understand these events. Older
  hosts send no extra retries.

  Script actions naming player0 also reach the players beyond player1.
  They use the same reverse datum order as the script's `(players)` list,
  skipping players without units, so a scripted BSP transition does not
  leave the extra players in the unloaded part of the level.

  A multiplayer game sends the device groups and positions the same way,
  to each client that agreed to Delta's `mp_devices` (a slower rotation of
  the unchanged groups, the moved devices' positions every two seconds,
  and everything that has moved when a client first agrees, so a late
  joiner sees the host's doors and platforms), and the objects' looks (a
  region's permutation changed after the object was made: a part shot off)
  to each that agreed to `mp_looks` (docs/delta/peer.md, Multiplayer
  devices). A Legacy machine gets neither and has its own, as before.
  Over `unit_extras` (UNIT_EXTRAS, peer.md, Unit extras) a client also gets
  each player's flashlight and the heat of the weapon in their hand, and
  corrects its copies of other players' where they stay apart.

  Every machine follows the host's structure BSP: a switch is sent at once
  and reliably, and each client's input says which BSP it has loaded.
  Until a client has the host's, the host takes none of its players'
  movement and none of its loading zones, and after any switch no loading
  zone switches again until every machine has the new BSP (ten seconds at
  most). Only the host's crossing of a loading zone switches the BSP, and
  it brings every player to the host, however far behind, so no one
  running ahead or doubling back drags the team through the level (while
  none of the host's players are alive, anyone's crossing does); a client
  standing on a loading zone is told it waits for the host. A player
  outside the loaded BSP for two seconds, falling or standing on nothing
  at all (not on an object, such as an elevator in its shaft), is brought back beside
  the host, else a teammate. A level's scripts switch the BSP too
  (`switch_bsp`), for whoever stands in one of their volumes, and move no
  one else (Operation Purgepoint's x05): in the two seconds after any
  switch, a player it left outside the new BSP, falling or standing in the
  void, is brought at once beside a teammate in it. And with players in two
  volumes whose scripts switch to different BSPs, a continuous script's
  switch back waits while anyone still stands in the volume a script
  switched it for. The switch must run in the true arm of the player-volume
  test or the expression following its sleep_until, in the same tick. A later
  loading-zone transition clears the hold. A dead
  player watches their body for four seconds, as the campaign's dead camera
  does, then a living teammate (`coop_spectate.c`), and comes back beside
  one once it is safe: the host respawns no one sooner than about three
  seconds after a death, so a safe respawn comes straight from the body.
  With everyone dead, TEAM WIPE in Co-op Options
  (`network.coop_team_wipe`) defaults to AUTO: private games revert
  the checkpoint; public games respawn at checkpoint positions without
  reverting the world. REVERT CHECKPOINT and RESPAWN ONLY override the
  visibility choice, including public games with passwords. Reverting
  requires a saved checkpoint with the same players and machine
  assignments; otherwise the host logs the fallback and respawns them.
  A mission the scripts fail
  with players still alive reverts to the last checkpoint on the host, as a
  skipped cutscene does (below); a client never reverts on its own. A level
  won ends the round as in multiplayer, and the next round is the
  campaign's next level.

  Cutscenes are skipped by vote: more than half the players must press
  skip. A client's vote says which of its players voted and how many it
  has, in what was the message's padding; an older client sends 0 there and
  counts as one vote, so the change takes no version. The host then reverts as single player does, but keeps its clock
  moving forward (the netcode depends on that) and moves the script
  threads' wake times along with it. The object, device and name syncs
  bring the clients up to date.

  The host's EXTRA ENEMIES (`coop_enemies.c`, `network.coop_enemies_mode`)
  give each squad of enemies a level places more of itself: PER PLAYER, a
  percentage of itself for each player past the first, to 8 times its size
  at most (more filled the clients' objects); STATIC MULTIPLIER,
  that many times itself for any number of players. They stand around its
  starting locations on free ground (the same floor, clear of crates and
  other actors, with room to stand), or where none is left on rings about
  them as before, and never take the actors a level needs for its own (the
  actor pool, `halo_port_capacity.h`, holds 1024). Riders a dropship has no
  seats for are kept, and placed beside its riders once they get out. Only
  the host runs the AI, so the clients see them as the host's other actors.

  Each player chooses whether to play with friendly fire between players
  (`network.coop_own_friendly_fire`, FRIENDLY FIRE in the pause menu): two
  players hurt each other only if both do. A client's input tells the host
  its choice. A player with no input for over 70 seconds (no button pressed
  or let go, no stick or trigger held) is hurt by every player, whatever
  either chose, until their next input.
- **Host authoritative.** The host alone decides damage, deaths, spawns,
  pickups, scores and the game's objects; clients do not decide them but
  apply what the host sends.
- **Corrections.** The host sends each client the authoritative state of
  the players' units and the game's moving objects; a client moves its
  copies toward it, a small error half of the way each tick, a larger one
  at once, drawn gliding from where they were (a player's moved at once
  is on the teleporter it lands on, as a teleporter leaves one it sends,
  so the client's does not send it back). A client's own unit and
  vehicle are only corrected past a tolerance, so prediction does not
  rubber-band: the host tells the client which of the client's ticks it
  has its player at (its prediction come back), and the client compares
  that with where it had the player at that tick, not now, and moves the
  player by the difference, keeping what they did since. The host takes a
  client's player where the client says within a tolerance of its own,
  and no further from an anchor (one it took, a newer once a second) than
  a player moves in the client's ticks since, those no more than its own
  since and a little jitter (so the tolerance and the jitter are not gained
  again each tick); a player on foot moves across and up (and the host
  takes their velocity) no faster than twice as fast as they run and jump,
  or as fast as the host's own ticks sent its copy of them in the last few
  seconds or the flight they began then (an explosion's throw, which the
  client learns of a round trip late), whichever is more; down no faster
  than that and a fall from the highest the host has had them since they
  were on the ground; no more than 2 world units a tick, with a twentieth
  of a world unit a tick more for where they are; and no higher above
  where the host last had them on the ground than a jump takes them (as
  fast up as a jump or a run, the legs drawn up, and a world unit more)
  and a throw its ticks gave them, and in the air no higher than a thing
  thrown up at that speed falls to since (the ticks since the host's copy
  left the ground, less the client's round trip, half a second at most,
  and jitter): past it, the
  host's copy falls as its own ticks have it, so no one hovers, walks on
  air or comes down slowly. What the host's ticks sent its copy is
  its speed less as much as the velocity it took of the client was faster
  than the player goes of their own (and up, what its tick added but a
  jump's), so a client that says it goes faster (a copy said to hover and
  fall, gaining the host's gravity each tick) gains nothing by it. A
  teleporter, which moves the host's own copy too, starts afresh. Riding an
  elevator (moving, or at rest with the player on its floor) the host takes
  only where a client's player is across,
  not how high: the client's elevator follows the host's (co-op's device
  sync), so its player's height reaches the host a round trip behind the
  host's elevator, under its floor going up, where the host's copy would
  fall through it. Each machine's elevator carries its own copy up and
  down, and they meet where it stops. Floor contact keeps that protection
  through a stop or reversal; the remembered attachment alone after leaving
  a stopped platform does not. A client echoing a prediction while still on
  the same elevator keeps its local floor height, rather than applying the
  difference between the platforms' phases to its current height, when that
  difference is within 4 world units (the platform's travel over a round
  trip); a greater one, jumps, leaving the platform and authoritative
  teleports correct normally. Rider carry uses the platform's current
  collision displacement, including phase corrections, rather than its
  previous tick's displacement (network version 30).
- **Shooter's hits.** A client reports what its own players hit; the host
  checks the report (the player's, a weapon they carry, fired from within
  its reach, the target where the host had it when the shooter saw it, a
  clear line to it, no faster than weapons fire) and deals the damage.
  What the shooter saw hit, hits.

A host's game advertisement says that it plays this netcode. A client does
not join a host that does not (one of network version 4 built before the
lockstep netcode was removed, set to play it): it tells the player why.

## OpenCE network agreement

OpenCE network version 46 covers Xbox, Custom Edition and MCC sessions.
Advertisements and ordinary join requests carry a version; one this build
does not play with is rejected before admission ("Versions": version 43
plays with 44, but not on an MCC map). There is no separate MCC capability
envelope or optional shoulder-camera protocol. Retired fork message IDs 101 and
102 remain unused. The historical version-41 record is retained as a test fixture,
not a crossplay promise.

Every settings transfer sends the complete shared `network_game` record, including
the two 32-byte MCC digests (zero for Xbox/CE). The reassembler pins its total size,
checks offsets and the terminated map name, and clears interrupted staging before
accepting another record. MCC identity resolution and content validation remain
MCC-owned and run only for MCC map names.

The distributed header adds a checkpoint epoch. The host controls checkpoint
recovery; stale updates from an earlier epoch cannot mutate the restored world.
Shared co-op recovery restores the current roster and resets replica state.
Small client-clock deficits recover through bounded actual simulation ticks.

Scripted player poses carry five signed-16-bit direction vectors (30 bytes) for
desired facing/aim/look and current aim/look, plus suspension in the unit flags.
The host sends this extension when input is inhibited or a unit is suspended.
Clients validate the entire extension (a pose that is not unit vectors is
left out, the unit's other state and the message's other units kept); normal
input keeps local prediction and omits the vectors. Matching position does
not suppress orientation correction.

Version 42 also requires initialized three-point boat controls and the corrected
shared console-syntax/checkpoint lifetime. MCC snapshots include extra grenades,
campaign state, named objects and game speed (messages 97-100). Package sharing,
installed-content validation and conversion progress use messages 103-106, with
their own bounds, host authority and map-family checks described below.

The version increase is necessary for both changed wire layouts and simulation
behavior peers must agree on. Tests cover ordinary join admission, exact settings
round trips, message direction, checkpoint epochs, recovery and scripted poses.
Runtime validation and its limits are recorded in the MCC upstream validation log;
passing unit checks alone does not establish every-map compatibility.

## Versions

The native builds' network code has a version, an unsigned 16-bit number
(`HALO_PORT_NETWORK_VERSION` in `port/linux/include/halo_port_limits.h`),
raised with any change to what the machines send each other. A host puts a
version in its game's advertisement (reserved bytes that hosts built before
there was a version send as zeros, so they are version 0). A build plays
with a range of versions, from `HALO_PORT_NETWORK_VERSION_OLDEST` to its own
(`HALO_PORT_NETWORK_VERSION_PLAYS`). For MCC maps the host's minimum is
`HALO_PORT_NETWORK_VERSION_OLDEST_MCC`.
A client does not join a host of a version outside it: it shows a message
box that says which of the two is newer, with both versions ("update the
game" or "ask the host to update"), and stays in the list of games.

Version 46 hosts advertise 44 by default in system link and signed
internet listings. This lets a 44 client find the game and join with a
plain 44. After opening an internet tunnel the client reads the same
game advertisement as on system link. Two bits of its flags distinguish
hosts that can list the same version. They are separate from the signed
listing's flags.

Port, this fork: its hosts play 46 but announce 45
(`HALO_PORT_NETWORK_VERSION_ADVERTISED`, Delta's `DELTA_BUILT_IN_HOSTING`),
with bits 3 and 4 set, so clients of 43 to 46 (OpenCE's and ChupathingyCE's)
all join, a 46 client with 46's word. Lobby status is ChupathingyCE's
`opence_wire_lobby.c`; OpenCE's `network_lobby.c` status messages are not
sent, and its lobby, ballot and server browser screens are left out for
ChupathingyCE's menus.

Version 46 hosts report the map format in a previously reserved byte of
the signed listing's stamp, regardless of the advertised version. Older
clients skip that byte. It has no effect on joining or loading the map.

| Host advertisement | Version 46 client's join word |
| --- | --- |
| Bit 3 clear | Advertised version with no feature bits |
| Bit 3 (capabilities) alone, listing 43 to 45 | 45 with bit 14 for UTF-8 chat and bit 15 for enemy vehicle entry |
| Bit 3 and either bit 4 (preview) or an explicit 46 | 46 with the same features and bit 13 for lobby status |

A 45 client ignores bit 4 and still joins with its 45 features. The host
checks the version before recording each connection's features. A plain
join offers none. The pre-join preview is separate. A 46 client asks for
the roster of an in-progress game only when the host advertises both
bits. Otherwise the client uses the older preview.

Enemy vehicle entry requires bit 15. While enabled, the host advertises
at least 45 and refuses machines without the bit. Each round starts by applying
the dedicated server override and removing incompatible machines before
sending settings. Late joiners are checked against those same settings.
Disabling the rule restores the configured advertisement for the next game.

A version raised for a change compatible with the previous version
(the messages exchanged with it stay the same and neither side changes
anything the other's game needs to know) keeps
`HALO_PORT_NETWORK_VERSION_OLDEST`; a change it cannot play with raises
`HALO_PORT_NETWORK_VERSION_OLDEST` to the new version. A host advertises
`HALO_PORT_NETWORK_VERSION_ADVERTISED`, or `network.advertise_version` when
this build plays with it (an MCC map's game at least
`HALO_PORT_NETWORK_VERSION_OLDEST_MCC`), in its advertisement and its server
browser listing: builds released before the range join only a host that
advertises their own version, so it is kept at the version players have
while a newer one plays with it. Version 43, as released (Build 344 on,
with vehicle riding), sends what 44 sends; 44 changed MCC package sharing
alone, so 43 plays with 44 but not on an MCC map, where a host of 44 leaves
out the base resources a machine of 43 cannot find on its own. A host of
44 that changes to an MCC map with a machine of 43 in its lobby goes on:
that machine's package check fails, as it does for any machine without the
map, and the start leaves it out. Version 1 was the first of this
netcode; version 2 lets a machine join a game in progress; version 3 puts
each player in its slot of the host's player list on every machine;
version 4 plays the European (PAL) maps as the North American ones
(`port/common/content/game/pal_tags.c`); version 5 corrects a client's own player
against where it had them at the tick the host has them at, and checks
what the machines send each other more closely; version 6 sends a unit's
state and a player's input without the parts that are their defaults, fills
each datagram, sends damage and pickups only to the machines they concern,
stamps a hit with the host's tick the client had heard of, and checks hits
and a client's own player's moves more closely; version 7 sends with a
killing blow its killer's score after it, and with a body's state that it
is dead; version 8 is the first whose clients play by the host's rules
(below), so a build without them joins no host of it; version 9 tells
every machine of a player the host dropped for cheating, each client
tells the host its Discord user, and a machine's join request carries its
hardware id; version 10 sends every player's ping for the scoreboard;
version 11 sends with the game's settings its gametype's PC options;
version 12 plays the campaign together (co-op, above), drives the host's
actors on its clients and sends the flinches and deaths the host picked;
version 13 drives up to 1056 of the host's AI units on its clients (co-op's
extra enemies), where 12 drove 288; version 14 sends co-op's device positions
and its units opening and closing; version 15 sends co-op's allegiances with
its presentation, a message of another size; version 16 has a client's input
say which structure BSP it has loaded (co-op); version 17 breaks the host's
glass and destructible scenery on every machine (and takes a client's hits on
scenery), sends the cluster a co-op cutscene keeps active, and leaves a
failed co-op mission's revert to the host; version 18 sends with an object
the bitmap of its shaders it draws with when its actor variant set one (co-op:
the Elite major's and commander's armor); version 19 sends with the game's
settings whether co-op's players collide with each other (Server Setup's PLAYER
COLLISIONS: each machine's players then pass through the others'); version 20
lists a public game with a password with its invite's token sealed with the
password's key (`p2p_lobby.c`), a listing of another layout; version 21
sends each killing blow again reliably and an object come to rest three
times (a client waits for a player's blow before its body dies without one),
and switches co-op's BSP on the host's crossing alone; version 22 names a
Custom Edition map `custom_maps\<name>`, which older clients cannot load or
explain; version 23 keeps the blocks of a Custom Edition map that 22 cut to
the Xbox tools' limits, so both place the same objects; version 24 sends the
gametype's PC vehicle set; version 25 sends a unit's integrated light with
its object state; version 26 has each machine say its WebRTC in internet
play's signalling (a native build's certificate, a browser's ICE credentials
too), so that browsers play (port/linux/README.md, "Browsers"); version 27
shares Custom Edition maps (below, "Map sharing"): a client asks the host for
a map it lacks, and the game's players reach each other to send it; version
28 holds the players of a machine still downloading the map out of the game
until it has the map, keeps a multiplayer map's first scripted BSP, leaves
dynamic lights and the flashlight on past the Xbox game's player and vehicle
limits, and readies a second weapon picked up while firing; version 29 names
a Custom Edition map by its own name (`custom_maps\hugeass`, which every
screen shows) and says which version it is by the map version of the game
record, its hash's first 32 bits (the header checksum before), which a
client finds its file by (below, "Map sharing"); version 30 carries an
elevator's riders by its movement of the same tick, which the Xbox game did
a tick late, so that every machine moves them alike; version 31 puts the
Xbox game's begin game, graceful exit and pregame keep-alive field lists
under their own messages (its table had each on its neighbour's) and makes
the keep-alive a long, as it was sent: not a byte on the wire moves but the
keep-alive's last two, the sender's stack before and zero now, and the
table's record changed with it; and with it, every machine drops a datagram
of the netcode stamped more than 15 seconds from its sender's latest, the
host takes a client's hits, Discord user and readiness only over its
connection, and the host answers each machine's datagrams where they come
from, so that a second copy of the game on one computer, on a port of its
own, plays too; version 32 sends the host's mouse aim assist policy
(distributed message 90, `network_host_policy.c`), which a client must not
ignore, and has a client's input say whether its player plays co-op with
friendly fire; version 33 sends with the game's settings whether co-op's
players hurt their AI allies (Server Setup's ALLY FRIENDLY FIRE: the host
then deals the players' hits of them no damage); version 34 takes clients'
hits on, and sends the host's damage to, the map's scenery and devices
whose shield is all damage can break (Rat Race's energy shields, a Custom
Edition map's tripmines), which version 17 left out as having no body to
destroy, and has every machine run those shields' stun and recharge itself;
and the host deals what such an object deals itself (its shield or body
breaking: a tripmine a client's player threw going off under the host's
vehicle), which a client no longer reports and the host took from no one.
One made in the game, a tripmine, is at an index of its own on each machine:
the host takes a client's hit on its copy as one on the host's nearest where
the client had it, and a client the host's damage to one as damage to its own
copy nearest the damage. Then version 35 sends with the game's settings the
options of OpenCE's gametypes (SWAT, Infection, Gun Game and Hardcore:
`port/linux/game/game_modes.c`), which make the gametype's PC options 0x2C
bytes where they were 0x1C, and the game settings record 16 bytes longer; and
in an Infection game the host sends its round in the game type's state
(`network_rules_infection_write`: each player's role and score, the
round's phase and winner) in place of Slayer's, which each client checks whole
before taking it. Then version 36 sends the host's shield effects (distributed
message 91, `network_host_policy.c`: the shield glow, its Light Show reach
and the overshield effect, Server Setup's SHIELD EFFECTS), which every client
draws in place of its player's own, so that a build that would draw its own
cannot join. Then version 37 sends with a game's LAN advertisement (the fourth
of its reserved bytes) and internet listing (the first byte of its stamp) the
game's kind: an OpenCE gametype's mode and Hardcore
(`port/linux/game/game_modes.h`'s `game_modes_kind`), which the server
browser names in its gametype column ("SWAT", "HC CTF"); a browser takes a
mode for a Slayer game only, and one it does not know as none. Then version 38
lets the host's shield effects be `players` (SHIELD EFFECTS' PLAYERS' OWN), a
value of distributed message 91 that tells each client to draw its own
settings', not synced. Then version 39 marks a dedicated server's game (a
host with no player of its own, `halo --server`: "Dedicated servers"
below) with a flag of its LAN advertisement (`HALO_PORT_ADVERTISED_DEDICATED_FLAG`,
0x04 of the third reserved byte) and of its internet listing (32), which
the server browser shows. With no new version, each client then tells the
host its build (distributed message 92, `_distributed_message_client_build`,
reliably once a game after its ready, over its connection alone): its
number, configuration, the label it shows ("OpenCE Linux | build 282
(release)"), the GitHub repository it is made from (owner/name, which the
build scripts take from CI's `GITHUB_REPOSITORY` or the checkout's origin
remote) and the mods it plays, a line each ("folder version", in the load
order); the host keeps it printable and logs it once, and a dedicated
server shows it in `/api/players` (`client`). A host without the message
drops it as a kind it does not know.
Distributed message 93 (`network_damage.c`) needs no new version either,
as a host that does not know it drops it: a client whose players' shots
leave from elsewhere than their units' cameras (a VR build, whose weapon
fires from the player's hand) sends the host where from, unreliably when it
changes and every eighth tick: an offset from the camera of no more than 0.4
world units (a player leaning out and an arm). The host keeps it a second,
for that machine's own players only. When none of the shooter's eyes (nor a
vehicle's gun) had a line to a reported hit's target, the host's line of
sight check then also looks from the hand, with the line from the eye to it
clear (a hand through a wall does not hit) and the hand where one firing at
the target can be: no more than 0.05 world units behind the eye along the
line to the target, 0.2 to its side and 0.1 above it (a client cannot claim
a hand far past a corner). Such hits are counted in the host's log, and the
host's `network.fire_origins` (true by default) turns the hand off.
Then version 40 adds to the join request (`message_client_join_game_request`,
0x70 bytes before) a Discord account's pass, 170 bytes, and its proof, 64
(`port/linux/src/player_link.c`; `docs/master_protocol.md`, "Player keys,
links and passes"), all zero for none: a dedicated server refuses a machine
from a VPN's, Tor exit's or datacenter's address with one of five new
rejection codes (`_rejection_code_vpn_link_required` and the four after it,
`port/linux/game/network_link.c`), and a client refused with the first joins
again at once with its pass, bound to the tunnel's session. A build before
them shows the codes as the game being closed.

Then version 41 changes both vote messages' entries (`network_votekick.c`:
the request's first byte, once the player's index, is the vote's kind; the
status's first byte, once the player's index, is the kind, and it carries
the no votes), adds `_rejection_code_address_full` (a host's
`server.max_machines_per_address`), and a dedicated server's map vote
(`network_map_vote.c`), in the lobby too, over the machines' streams as map
sharing's: the host's choices (map and gametype, 8 at most), their votes,
the time left and the winner (`_distributed_message_map_vote`, 94, to each
client reliably every second and as it changes), and a client's choice
(`_distributed_message_map_vote_choice`, 95), taken only from the machine's
own stream, at most four a second, one counted per machine. A co-op
game's flags also tell its clients whether the host is a dedicated server
(`_network_game_cooperative_dedicated_bit`: its loading zones then ask for
most of the living players).

OpenCE network version 42 adds MCC package identity, admission and host-only
sharing to the shared agreement. Join requests carry this version explicitly;
settings carry a zero MCC identity for Xbox/CE. Checkpoint epochs, recovery,
scripted poses and shared boat/console fixes require matching peers.

Then version 43 changes what the machines simulate and send: on an MCC map a
vector damage impulse follows the damage's direction (`mcc_damage.c`), and on
every map a vehicle on its side (`vehicle_is_flipped`: its up below 0.2)
throws its riders, as the retail game does, not only one upside down. Chat
lines carry `_chat_line_host_bit`, and the chat settings the host's machine
(`_chat_config_host_machine_bit`, `network_chat.c`), so every machine draws
the host's name white; a co-op cutscene's sound event carries in `target` the
milliseconds the host has played of it, so a machine that joins during it
starts it there (`coop_sound_sync.c`). A host now waits for a machine's MCC
conversion (message 106) out of that machine's allowance: holding a round's
start beyond the ordinary wait spends it, time not holding earns it back at a
third of the rate, up to the round's limit (`mcc_load_network.h`), so a
machine that pulses without converting cannot hold every round's start. A
version 42 build computes MCC impulses the other way, and its scripted poses'
validation drops the message's other units with a bad pose.

Version 43 also carries a rider standing on a vehicle: the deck part of a unit's
state and the host's riding decision for the game, made at its start and
kept until the map ends, a co-op flag of the game's settings
(`_network_game_cooperative_vehicle_riding_bit`, bit 3;
`port/linux/game/vehicle_riding.c`).
It also carries a rider's cabin: its enclosure verdict while it stands as
well as in the air. It ships with the rest of version 43, which no released
build has.
The deck part's verdict bits (1 open, 2 enclosed, 0 unknown) are sent in
every window tick, riding included. Riding, they carry the standing cabin
verdict (its grace counted by the sender: the host for its broadcast, a
client for its own riders' predictions); in a protected jump,
its raw sample; in a shallow jump, the air verdict as before. Bit 3 of the
flags (the part stays 28 bytes) says that a verdict in the air is cabin
evidence, a protected jump's sample or the host's word for it, rather than
that legacy one. A client takes the host's verdict for the cabin of its own
player and of every other rider, whatever its own samples say.

The host takes a rider's word in its vehicle's frame and checks it there; a
client places riders on its own copy of the deck. The host takes the words of
the players riding in a second pass, after the vehicles of the tick have moved
(the first takes those on foot), so a word naming a place on the deck is
checked against the deck where it now is.
For a round trip and a jitter after the host's copy or the client's changed
between riding and not (a take-off or a landing the two disagree about), a
word within `debug.riding_transition_leash` (0.25 world units, host only) of
where the host's copy stands is taken as the place it names in the world
rather than as a deck place: a position allowance during the disagreement,
never a speed. A vehicle's netcode writes (the host's snaps, a client's corrections)
carry its riders along but are recorded apart from its motion, in a
correction each vehicle keeps, so they never count as the deck's speed. A
vehicle a client follows (the host's word is its place, not its updates) is
measured by the time elapsed since the rider's last tick, and a change of the
vehicle's role (simulated or followed) takes no correction across it.
None of this adds a byte: the cabin bit (bit 3 of the flags) is the only change to the deck part,
which stays 28 bytes, and the version stays 43.

Message 107 carries the host's riding rules: the map's choice (its boolean
`vehicle_riding` global or startup call; none when the map makes none) and
the host's latched `debug.riding_` values (damage speed, teleport step, moved
alone, air grip, look carry, enclosure grace ticks; not the transition
leash, which only the host uses). The host sends it reliably to every client
at each map start, again when either changes, and to a late joiner at its
ready. A client prefers the choice to the cooperative bit and takes the
values over its own config (clamped as its own latch clamps them) until the
next game; before the message it keeps its own. The values are the latched
ones, so a config change on the host waits for the next map; a co-op host's
revert or saved-game load reads the config again, and the new values are
sent again then. It ships with
the rest of version 43, which stays 43.

(Port, this fork: a client without the Custom Edition map a host names is
told which map it misses and where to put it. Its machines read and write
the signalling of 26 and of the versions before it (p2p_signal.c,
MESSAGE_VERSION_OLD), so they join both, and take a map file whose header
checksum or hash is the host's version (map_family_version_matches), so
they play the Custom Edition maps of hosts of 29 and of the versions before
it. It announces 44, OpenCE's newest, and speaks the wire `chupa-43a`
(its own, ahead of ChupathingyCE's `chupa-41a`; 44 changed no message from
43, so it keeps 43's wire), with rows 42 and 43
(`port/linux/include/delta.h`). Its hosts play 44 alone: a join request
without 42's version word (0x70 bytes, or 40's 0x70 + 234) is answered
"version too old", as is a Delta machine whose record is older than 42's
(`network_server_message_handler.c`). As a client it still joins hosts of
41 and before: its connection gives their messages an epoch of 0 and takes
it out of its own (`network_rules_header_widen` and `_narrow`), it takes
their record without the MCC digests, waits for no checkpoint boundary,
sends them 40's join request (234 extra bytes) or the first 0x70, and
throws riders as they do (`network_distributed_rules_at_least`). Version 39's
dedicated flag, 0x04 of the advertisement's flags, was also Delta's flag:
a Delta host now says itself in the Delta tag at the reserved bytes' tail
instead, and sets 0x04 only as a dedicated server (with Delta's old layout
for released clients outside Slayer); this fork's client takes the bit for
the dedicated flag from a host of 39 or later with that tag or without the
old layout's wire (`network_client_manager.c`). Its dedicated hosts,
ChupathingyCE's (`server/src/dedicated.c`) and `halo --server`, set both
listing flags, OpenCE's 32 and ChupathingyCE's 128.)

Version 44 unifies MCC offers under Map Sharing and lets a receiver satisfy
omitted base resources with its own validated local files. Message layouts
are unchanged; the changed sharing agreement requires matching peers.

Chat lines use UTF-8 in their existing 64-byte field starting with version 45.
The host sets bit 3 in its chat settings when it accepts UTF-8. Until
then a client sends ASCII. A host sends UTF-8 only to machines that
offered it on joining. Others receive ASCII for the same channels.

Version 46 adds two messages on reliable streams during pregame. Once
a second the host sends `_distributed_message_lobby_status` (111) to
machines that asked for it. It carries the host's clock sample, round
trips in milliseconds indexed by machine (including NONE for unknown),
and the co-op extra enemies setting for display. The client echoes the
sample in `_distributed_message_lobby_reply` (112). The host accepts
one reply to the current sample on the joined machine's connection.
Clients discard stale readings after three seconds. Earlier versions
can still play, without this exchange.

Before joining a game in progress, a 46 client can ask the selected
host for a page of up to eight players. Both the request
(`OPENCE_WIRE_PREVIEW_REQUEST`, 126) and response (`OPENCE_WIRE_PREVIEW_REPLY`,
127) are 254-byte datagrams including their headers. The request carries
the host's advertised nonce, a random challenge and the page's first row.
The client checks the source, nonce, challenge and requested page before
using the reply. Looking at a page takes no player slot.

The host lists Red before Blue. The client pages each column separately,
so the visible Blue players can span two replies. The client asks for
missing pages first, then refreshes the oldest visible page. A change
of host, total player count or Red count invalidates the cached rows.

The server offers up to six choices. Every ballot starts with the
original eight-slot status, including the short scenario names. For a
ballot with Custom Edition or MCC maps, the host appends six 128-byte
level names only for machines that requested version 46 lobby data.
The paths let the menu find the right local thumbnail when maps share
a scenario name. Older clients still receive only the original status.

A version 46 client can vote on all seven or eight choices from an older
server. It sends back the original choice index. These ballots carry
only short scenario names.

Shield Look uses an optional reliable host policy (distributed message 113).
The host sends it on ready and on change. Its value is 0 for Classic only
or 1 to allow each player's choice. A client starts with 0 and keeps it
with a host that sends no policy. Earlier builds discard the unknown
message. Message 91 still controls glow and overshield independently.
Co-op uses each player's settings. No arc, shader or simulation state
crosses the connection.

The kill feed (`display.kill_feed`) has an optional host policy too
(distributed message 114, `network.kill_feed`), sent as Shield Look's is: 1
lets each player's own setting decide, 0 turns the feed off for everyone. A
client starts with 1, so with a host that sends none it goes by its own
setting. Earlier builds discard the message; they have no kill feed to turn
off. The network version stays 46.

A player killed by a biped that is no player's (an AI enemy) is told to the
clients as one killed by an empty vehicle is: a bit of the dead player's state
(4, a living player's shield bit) and one of the killing blow's flags (3).
Only the extra line for bystanders uses this hint. The victim keeps the
ordinary death message. Earlier builds ignore both bits, and older hosts
leave them clear. The network version stays 46.

`port/linux/network_format.txt` records the wire format of the current
version (`tools/network_format.py`): `test_linux_port.py` fails when the
sources' messages, kinds, bits, structs sent whole or the sizes of their
arrays differ from it.

Version 30 carries the riders of an elevator by its node's movement of the
same tick (sampled before the machine updates, applied after its node
matrices are made: they were carried by the tick before, and went the wrong
way on the tick an elevator reversed), takes a stopped elevator the unit
stands on as riding it (the host takes only where the client's player is
across, not how high), and has a client discard the height of the host's
correction on the elevator it was recorded on up to 4.0 world units; version
31 sends the pregame keep-alive as the 4 bytes its field list always had (the
last two 0, not the sender's stack), drops a datagram stamped more than 450
ticks (15 seconds) from the latest taken from its sender (over a sender's
stream any stamp is taken, and a far one moves the latest), takes
client_ready, client_identity and hit reports from a client's stream alone,
and lets a second game on one computer play (a client takes another port if
the client port is in use; the host answers a machine at the port its
datagrams came from); version 32 adds the host's policy on aiming assist for
the mouse and keyboard: message 90 (12 bytes: the header, a 16-bit 0 or 1,
16 bits of 0) to a client when it has loaded and to every client when the
host's `network.block_mouse_aim_assist` changes, which a client honors by
turning the view's magnetism off for a player aiming with the mouse; a
client is blocked until a host of 32 or later speaks, and a host never takes
the message. A client's input entry says in its third byte (padding before)
whether its player plays co-op without friendly fire; the host keeps it for
the player and gives it to co-op's friendly fire rule (network_coop.c).
OpenCE's `network_aim_assist.c` reads the same message 90 on a client
(network_distributed.c hands it on): one policy, sent once. Messages 87 to
89 are OpenCE's text chat (`network_chat.c`: a line up, a line down, the
host's chat settings), which Delta chat bridges (`docs/delta/peer.md`, Chat): a
build without them drops them as unknown, so they take no version of their
own.

Version 33 sends with the game's settings whether co-op's players hurt their
AI allies (Server Setup's ALLY FRIENDLY FIRE, bit 1 of the record's
`cooperative_flags`: the host then deals the players' hits of them no
damage); version 34 takes clients' hits on, and sends the host's damage to,
the map's scenery and devices whose shield is all damage can break (Rat
Race's energy shields, a Custom Edition map's tripmines), which version 17
left out as having no body to destroy, and has every machine run those
shields' stun and recharge itself; and the host deals what such an object
deals itself (its shield or body breaking: a tripmine a client's player
threw going off under the host's vehicle), which a client no longer reports
and the host took from no one. One made in the game, a tripmine, is at an
index of its own on each machine: the host takes a client's hit on its copy
as one on the host's nearest where the client had it, and a client the
host's damage to one as damage to its own copy nearest the damage. Version
35 sends with the game's settings the options of OpenCE's gametypes (SWAT,
Infection, Gun Game and Hardcore: `port/linux/game/game_modes.c`), which make
the gametype's PC options 0x2C bytes where they were 0x1C, and the game
settings record 16 bytes longer (13,136 bytes at the network's slots); and in
an Infection game the host sends its round in the game type's state (`network_rules_infection_write`: each player's role and score, the round's
phase and winner) in place of Slayer's, which each client checks whole
before taking it; and version 36 sends the host's shield effects (distributed
message 91, `network_shield_effects.c`: the shield glow, its Light Show reach
and the overshield effect, Server Setup's SHIELD EFFECTS), which every client
draws in place of its player's own, so that an OpenCE build that would draw
its own cannot join.

A client plays 33 to 38 by its host's version (`network_rules_of_version`,
by the version the host advertised, `network_game_client_host_network_version`;
a host joined without one, by an invitation, plays by the older rules until
its game settings record shows it is of 35 or later). A client of a host
before 33 clears the ALLY FRIENDLY FIRE bit (on, as the campaign has it). A
client of a host before 34 keeps that version's static targets, the scenery
and devices damage can destroy alone (`network_damage.c`'s `static_target`),
so it neither reports hits on shield-only scenery nor expects the host's
damage to it, runs no shields of its own and reports its hits on a tripmine
as before; from 34 it runs static targets' shields itself, reports no damage
whose owner object is a static target, and applies a host's event naming an
index that is no object on it (the host's copy of one made during play) to
its nearest static target to the damage's origin, within its bounding sphere
and 2.0 world units (and an area effect's cutoff radius). The game settings
record's size is taken by the host's version (13,120 bytes to 34, 13,136 from
35; either from a host not known): this build's own record is 35's layout
(this fork plays OpenCE's game types), so a record of 35's is taken as it
is, and an older host's is widened as it arrives
(`network_game_layout_from_version`, `network_client_message_handler.c`: the
old 0x1C bytes of PC options kept, OpenCE's options zeroed, so no OpenCE
game type). A host before 36 sends no message 91, so its clients draw the
stock shield effects. (ChupathingyCE's own builds play the same rules by the
host's version, but keep the older record: they fold a record of 35's and
leave a game of one of OpenCE's game types, telling the player which.)

ChupathingyCE's builds, whose game is 41's, play 42 and 43 by layout facts
of wire `chupa-43a` (`docs/delta.md`, "Layouts"; `network_rules.h`, "chupa-43a's
facts"): a version word in the join request, more bytes in every distributed
header (a checkpoint epoch, with the host's boundary message before its
objects and at each co-op revert), unit state parts a reader passes over,
and the height of a vehicle's up that throws its riders. This fork plays 42
on natively, OpenCE's way (its 12-byte header carries the epoch), so none of
its layouts of them have those facts: not its built-in 42 and 43
(`network_rules_layout_built_in`), nor a later version a signed table
describes (`network_rules_layout_native`). A table's record and join request
sizes and dropped kinds still apply past 43. Until 2026-11-26 the fork took
the table's facts for 44 (43's under a new number) on top of its own header,
so its clients read an OpenCE host of 44 4 bytes off and their players never
spawned ("Waiting for space to clear"), and OpenCE clients its hosts.

Version 45 (OpenCE 1.0.9) changes no message, record or size: it is 44's
layout and rules. Its hosts set the advertisement's flag 0x08 (also when
they advertise 43 or 44), and only to such a host does an OpenCE client of
45 set feature bits in its join request's version word: bit 14 for UTF-8
chat, bit 15 for enemy vehicle entry. A host of 45 reads the number with
those bits masked off (`HALO_PORT_JOIN_VERSION`) and records the features
for that connection. A plain 43, 44 or 45 offers neither. From wire
`chupa-45a` this build plays enemy vehicle entry, not UTF-8 chat, through the
OpenCE compatibility wire (`source/networking/opence_wire.h`,
`docs/opence-compat.md`): to a host whose advertisement has 0x08 its clients
send `45 | 0x8000`, and to any other host its number alone. When the host
turns the rule on for a round (the network game's `cooperative_flags` bit 4),
a player may take an empty seat of a vehicle an opponent rides in. Its hosts
always set 0x08 and take a word of 45 with feature bits while they announce
43 to 45, so OpenCE's clients of 45 offer their features; UTF-8 chat is
masked off (read as not offered). Only a dedicated server turns the rule on,
and only then does a host advertise 45 and refuse a join without bit 15
(`tools/test_opence_join_features.py`, `tools/test_opence_wire.py`).

A host plays by the number it announces (`delta_legacy_announce()`: the
built-in one, 39 in this fork, or a legacy table's, which only raises it
but for a local one), which is the number of every OpenCE machine in its
game, as they join only their own; ChupathingyCE's hosts announce 32. From
34 a host takes scenery and devices that are a shield alone as static
targets (their hits reported, their damage sent to every machine), finds
the nearest of its own static targets (within its bounding sphere and 1.0
more) for a client's hit report on an index that names none of its units,
weapons, equipment or static targets (a tripmine each machine made at an
index of its own), and deals a static target's own damage (a tripmine's
going off) itself for the machines whose players no longer report it:
OpenCE's of 34 on, and Delta machines that take 35's record from it; an
older build's report is still taken (ChupathingyCE 0.8.0e's), so it is
never dealt twice (`network_game_server_machine_reports_static_damage`).
From 35 the game settings record is 16 bytes longer (13,136: the gametype's
options 0x2C bytes), and a machine takes only the size of its version. An
OpenCE machine takes the announced number's; a Delta machine the record of
the older of its HELLO's number (the newest it plays, `DELTA_LEGACY_NEWEST`;
ChupathingyCE's builds before 0.8.0f said 32 there) and the host's. This
build's own record being 35's layout, a machine of 35 to 38 (an OpenCE
machine of 36 to 38, ChupathingyCE 0.8.0f to 0.8.0h, this fork's) is sent it whole, OpenCE's game
types' options with it, and an older one (ChupathingyCE 0.8.0e) the older
record narrowed from it (`network_rules_settings_legacy_copy`), those
options left out. A machine of the older record cannot play a game of one
of OpenCE's game types (a mode or Hardcore: its state and rules are not the
plain game type's): it is sent no record of one, but dropped
(`network_game_server_refuse_game_type`, the rejection's code "version too
old"), the host told who and why, as a machine without Bomb is from a Bomb
game; it may join again for another game. The host's own machine takes the
whole record. A Delta host that announces 35 or later holds a joining
machine's record until its HELLO comes, or the handshake's 4 seconds are
over (an OpenCE machine); the size is then that machine's while it is
connected; the game does not start while a machine waits for its record (or
to be dropped), and a machine joining it in progress is started once its
record has gone. Under 35 every other machine gets the older record at once.
This fork's host sends co-op's second bit as its Server Setup's ALLY
FRIENDLY FIRE (ChupathingyCE's send 0), and message 91, its SHIELD EFFECTS
(`network_shield_effects.c`), which a client before 36 drops. This fork
follows OpenCE's versions 37, 38 and 39 too, announcing 39: 37's game kind is
the LAN advertisement's fourth reserved byte, which every host of this fork
writes, a Delta host saying itself in the Delta tag at the reserved bytes'
tail (ChupathingyCE 0.8.1b, `docs/delta.md`, "The advertisement"); only a
dedicated server that hosts with Delta writes the old layout's major and
slot there too, for released clients, in a game that is not Slayer (where
OpenCE names no kind), and this fork's client reads no kind from a host with
a Delta wire after that byte. The internet listing's kind (its stamp's first
byte) is sent by every host. From 39 a dedicated server (`halo --server`, and
ChupathingyCE's `server/src/dedicated.c`) sets the advertisement's flag 0x04
and the internet listing's flags 32 and 128; a host with a player at it sets
neither (the old layout's Delta flag 0x04 moved into the tag).
38's "players" shield effects reach a client of 36 or 37 as a value it does
not know, and it draws the stock ones. ChupathingyCE follows 37 and 38 in
0.8.0g (its hosts still announcing 32) with a wire of its own, `chupa-38a`,
and 39 in 0.8.1b with `chupa-39a` (row 39, the tag), which this fork speaks: its clients of 0.8.0e and 0.8.0f (`chupa-32a`)
join this fork's hosts by the range the advertisement carries
(`delta_compat.c`), and a 0.8.1b or later client's HELLO says 39. A version
past 39 has the layout a signed legacy table's facts give it
(`docs/delta.md`, "Layouts": longer gametype options, bytes after the
record's local data, a larger shield effects value, message kinds a machine
drops): this fork's client folds such a record into its own
(`network_rules_settings_fold_extended`), its host makes one from its own
(`network_rules_settings_record_copy`), and its HELLO says the newest
version whose layout it reads (`network_rules_layout_newest`).

A host never checks a joining client's version: the client reads the
host's from its advertisement and joins only a version it plays with. That
is its own, or one of a range (HALO_PORT_NETWORK_VERSION_MINIMUM to
HALO_PORT_NETWORK_VERSION_MAXIMUM, halo_port_limits.h) of versions that
differ from it only in messages the other machine drops, not knowing them,
or whose rules it plays by the host's version (above). This build has
version 32 built in and joins hosts of 11 to 45: back to version 11, the
newest breaking one, and one past the newest it knows (44), which it
presumes additive. A signed legacy table widens the range without a
release (docs/delta/versioning.md, "The legacy number"). The game browser lists the
range's games.

For a vehicle pushed by its own looping effect, the host marks bit 4 of
`kill_flags` on the damage aftermath event. Earlier clients read those flags
only on killing blows. Earlier hosts clear the flags on aftermath events.
Until a client receives a marked push it replays the host's pushes without
predicting them. The network version stays 46.

`port/linux/network_format.txt` records the wire format of the current
version (`tools/network_format.py`): `test_linux_port.py` fails when the
sources' messages, kinds, bits, structs sent whole or the sizes of their
arrays differ from it.

Before matching a new OpenCE build's network version, compare its wire
format with ours: extract that build's source (for example `git archive
<its tag> source port/linux | tar -x -C /tmp/opence`) and run
`python3 tools/network_format.py --compare /tmp/opence`. Their own message
kinds (votes to kick, voice, map sharing) are expected there, as is our
`server_pregame_keep_alive` field list (the same bytes on the wire); match
anything else before taking the number. The tool is OpenCE's (addisonbair,
MrBruh), CC0.

A client plays by its host's rules: in another's game (searching for it,
in its lobby, or playing it) the developer console, the telnet console
and the cheat buttons run only commands that change nothing of the game
(what the machine shows and how its controls feel: `hs_compile_and_evaluate`),
and each frame and tick the game's cheats, speed, autoaim, magnetism and
rider ejection are put back to the host's, and what it draws of the world
to what everyone's draws (no wireframe, debug drawing mode, environment
left out, fog, grass or water off), as set before joining too
(`cheats_network_client_enforce`); its camera stays the player's own
(no flying or following camera). The host keeps its own in a LAN game, a
private or password game, or a game with no one else in it. The host of a
public internet game with other players in it plays by the same rules as
its clients unless `network.host_cheats` is on: its console runs only
commands that change nothing of the game (kick and ban stay), and its
cheats, game speed and drawing are put back each tick
(`network_game_host_cheats_refused`). With it on, the host's listing says
so and Online Games shows "Host cheats on". In any network game, the
objects a host makes from its console are capped per game
(`network.host_console_objects`, 32 unless set, 8 while an original Xbox
plays); a map's own scripts are not counted.

The host also finds a client whose game runs faster than time (a speed
hack, which speeds up the machine's own clock, so that nothing on it can
tell): every two seconds it measures how fast the ticks the client's
messages are stamped with go by against its own clock's time, and how far
ahead of its own time they are. A client's clock starts at the host's and
only ever jumps forward to it when behind, so an honest one is never ahead
while going faster (one that caught up, or a host that stalled, is one or
the other, not both). One more than a tenth faster and half a second ahead
has its players' predictions refused at once (the host's copies go as its
own ticks have them). After ten seconds of it, if a message that came over
its connection's stream was that far ahead too, it is dropped, every
machine is told who, in red on its console and in its `debug.txt`, and its
address is kept out of the host's games while the host runs. A datagram is
known to be the machine's only by the address it came from, which another
machine can send one as, so on its datagrams alone it is not dropped: its
players' predictions stay refused while it goes on, and it is logged once,
as unverified (dropped as above if its stream says so later)
(`distributed_note_client_clock`, `network_game_server_kick_machine`,
`_distributed_message_notice`). The host also adds a line to
`cheaters.txt` beside its `debug.txt`: when, the player's address (an
internet play peer's real one), their Discord user and their players'
names, and why (an unverified one says so). The Discord user is marked
`(self-reported)` there and in `bans.txt`. A client tells the host its Discord user as the Discord
client signed in on its machine says (its id and name, none without one:
not running, or internet play off), once it is in the game and again
when it changes; it says what it likes, so the host keeps of it only digits
in the id and letters, digits, "_", "." and "-" in the name, 23 and 39 of
them at most (`p2p_discord_sanitize`), and names it as the player said.
A joining machine tells the host its hardware id: a keyed hash (HMAC-SHA-256,
16 bytes as hex) of what its machine is known by (Windows' SMBIOS UUID, else
its MachineGuid; Linux's `/etc/machine-id`; Android's `ANDROID_ID`, which the
launcher writes to `hardware_id.txt`: `p2p_hardware_id`), kept by the host
as hex only. A player dropped for cheating (on its stream's word, as
above), and one the host bans with the
console's `ban <player name>` (Tab completes the name; the host's alone), is
added to `bans.txt` beside `debug.txt` (a line each, as in `cheaters.txt`,
with `ip=`, the address as a keyed hash on a computer, and `hwid=`): the
host refuses a machine joining whose address or
hardware id is in it (a line taken out unbans). Both are as the player's
machine tells them: anyone with administrator or root access can change
them, and players behind one address share it. An internet play peer the
tunnel reaches over IPv6 is known by its /64, the network its router hands
out, in which it picks its addresses at will: `ip=2001:db8:1:2::/64`
(`p2p_peer_endpoint_text`, as RFC 5952 writes it; a line's IPv6 address or
/64 matches however it is written, `2001:DB8:1:2:0::/64` or an address in it), and for the votes a stand-in address in
240.0.0.0/4 made from it (`p2p_peer_endpoint_address`). The console's `kick <player
name>` drops a player as `ban` does (every machine told), but adds no line
and keeps no address out: the player may join again at once. Besides
`bans.txt`, the host keeps out a machine dropped for cheating or banned for
ever while it runs, by its address as it joined (an internet play peer's
stand-in), its real address and its hardware id, any of them; a dedicated
server's ban for a while (`ban <player> 30m`) is left to its `bans.txt`
line, whose `until=` ends it, and its `unban` lets the machine in again by
the line's address or hardware id (`network_game_server_port_forget_kicked_address`).

The players' votes to kick a player and to end the game
(`network_votekick.c`): a client sends `_distributed_message_votekick` (the
vote's kind, the player's absolute index for a kick, and yes or no)
reliably, and the host takes it only from the client's stream. The host
alone counts:
one vote per real address (an internet play peer's endpoint, not its
stand-in), and votes again deduplicated by hardware id, which only ever
removes votes (the players who may vote are counted by address alone, so a
copied hardware id cannot lower the votes needed). A vote needs yes votes
scaled with the players who may vote, the target counted (more than half
up to 8, then 40% and at least 5 up to 32, then 30% and at least 13), or a
fixed percentage of them (`network.votekick_threshold` `static`,
`network.votekick_percent`), at least two, and more yes than no; one the no votes have made lost ends at
once;
starting one needs `network.votekick_minutes` played on this host in its
own ticks, voting two minutes; one vote runs at a time, and a failed vote
cools its starter down and protects its target. A vote that passes kicks as
the `kick` command does, and the host refuses the address and hardware id
for `network.votekick_ban_minutes`. The host sends each client
`_distributed_message_votekick_status` every second while a vote runs (and
as it changes: its kind, yes, no and needed), for the vote's box at the
left of the HUD (F1 votes yes, F2 no) and the scoreboard, whose right click
frees the mouse to pick a player; the host's own scoreboard adds Kick and
Ban. A vote to end the game ("!endgame" in the chat, `network.vote_end_game`)
counts as a kick's with no target, from 30 seconds played and not in a
game's first minute, and ends the game as `sv_end_game` does.

The text chat (`network_chat.c`): a client sends its player's line to the
host (`_distributed_message_chat_up`, reliably), which takes it only from
the client's own stream and from one of that machine's players, at most 5
lines at once and one each 1.5 seconds after (more are dropped; a machine
gone from the game has its count let go, so one new to its slot starts
afresh), its text checked as UTF-8 and cut to at most 63 bytes at a character
boundary. Invalid bytes, controls and `|` (which starts a text drawing code)
become `?`, on the host and again on each client. The host alone sends the line on
(`_distributed_message_chat_down`, reliably, with the sender's absolute
index and its channel, the line's flags): to every client, a team's line
only to the machines with a player of the sender's team (to every one in a
game without teams), and a vehicle's line only to those with a player
riding in the sender's vehicle (the outermost object each unit is a child
of, so any map's vehicles), as the host has them; the sender's machine gets
its own line whatever it is. The host shows it itself if one of its own
players hears it or said it. A client shows only
the host's lines, its own too, so every machine shows them in one order,
and takes them (and the chat settings below) only over the host's
connection's stream: a datagram from the host's address could be anyone's.
Each local player's view shows the lines that player hears.
A person on the machine running the game has their name drawn white, on
that machine and on each client. The host marks the line (the next flag
after the notice). Other names keep their team's colors, and the words
stay pale blue. The line is still 68 bytes. A client whose host does not
mark the line still draws white for a person on the machine the chat
settings name, or on the first machine.
The host's own `/mute <player> [minutes]` and `/unmute <player>` are
commands, not lines: it keeps a mute by the player's name (in ASCII,
matched in either case, as the host keeps names apart) and its minutes by
its own clock, drops the lines of a muted player's machine
when they come up, and sends that machine alone a notice of the minutes
left; it tells every machine of each mute and unmute. A notice is a down
line with `_chat_line_notice_bit` set, its text alone (no sender). A
client's `/mute` is never sent, and the host takes the text of a line that
came up as a line, never a command. The host's scoreboard Mute for everyone
is the same mute (20 minutes), and the host relays none of a muted player's
machine's voice either (`network_voice.c`'s `voice_host_relay`, by the
names of the network game's players, which the lobby has too). A
machine's own scoreboard mute stays its own: it plays none of that
machine's voice and shows none of its players' lines, and tells no one.
The host's chat settings (`network.text_chat`: on, links allowed, or off),
in every game, listed in the server browser or not, go to every client in
`_distributed_message_chat_config` (one byte of flags), reliably, after the
joining client's initial object snapshot, whenever the settings change, and
every 3 seconds. Until the settings arrive, the client blocks outgoing chat
and shows "Waiting for host chat settings" if a player tries to chat.
(Older builds keep the chat
off in a public game a player hosts, whatever its host sends: they take no
line from that host and send none, so their players there have no chat;
the messages are unchanged, and the network version with them.) A client refuses a line the
settings refuse before sending it, and the host refuses it again whatever
the client knew, telling its machine why: a changed build gets no further.
Links are found in the line's text (`chat_text_has_link`): a scheme, `www.`,
an address of four numbers, or a name and a common top-level domain, its
dots also written `(dot)`, `[dot]`, `{dot}`, `(.)`, `[.]` or ` dot `, with
spaces about them or not, or a dot with spaces both sides; a domain that is
a word as well (`me`, `to`, `is`) counts only with a path, a port or another
domain after it (`chat_link_domain`).
Builds without the chat drop the three kinds as unknown, so the network
version is unchanged.

Between rounds the chat goes on (`chat_in_lobby`, `chat_at_carnage_report`).
The carnage report is still the round's: its players and the kinds above
serve it, and its lines are drawn over the report (`network_chat_draw_screen`,
from `render.c`) instead of the HUD. The lobby has no round's players, no
epochs and no game time: the general path drops every distributed message
there, so its chat has three kinds of its own, dispatched before that check
as the map vote's are: `_distributed_message_lobby_chat_up` (108),
`_down` (109) and `_config` (110), each one entry, sent reliably over the
sender's connection with a header of no tick or checkpoint (as
`network_map_vote.c` sends). A line names its sender by their place in the
network game's list (`struct network_game`'s `players`, the lobby's list),
which the host checks is one of the sending machine's players, and the host
sends it on by the same rules as a round's, with the list's teams (a
vehicle's line reaches the sender's machine alone). The checks of a round's
line apply (stream, rate, text, OP, mute, settings, word filter); a
dedicated server's `!switch` gets a notice instead (teams change in a
round). The host sends its settings to every client in the lobby every 3
seconds and to a machine as it comes; until they arrive a client refuses
its own line with "Waiting for host chat settings", so a client never sends
a line up to a host without the lobby's chat. Builds without the three kinds
drop them as unknown (they come after every other kind, above
`NUMBER_OF_DISTRIBUTED_MESSAGES` of those builds): their players neither see
nor send lines in the lobby, so the network version is unchanged.

Voice chat (`network_voice.c`, the sound in `port/linux/src/voice_audio.c`)
travels as distributed messages too, but in the lobby as well as in a game:
`network_voice_handles_message` takes them before the netcode's checks that
a game is running (`network_distributed_handle_message`, and the host's
stream and datagram paths in `network_server_message_handler.c`). A client
sends its 20 ms Opus frames to the host unreliably
(`_distributed_message_voice_up`), each with the key the host gave it over
its stream (`_distributed_message_voice_config`, with the host's settings,
again every ten seconds and when they change), so a datagram sent as from
another machine is dropped; an empty one every two seconds says it hears
voices. The host checks the key, the frame's size against its quality, a
rate of 50 frames a second (a burst of 10), and at most 8 machines talking,
then sends the frame to each machine that may hear it
(`_distributed_message_voice_down`, with that machine's key) by its
`network.voice_mode`, `network.voice_lobby` and `network.voice_proximity`,
or plays it itself. The host never decodes a frame it only relays, and
never sends a machine its own. A listener sets the gain and pan of a voice
heard for being near by its own view of the speaker's unit. Mutes are each
machine's own. Builds without voice chat never say they hear voices, so the
host sends them none, and drop the kinds as unknown.
and keeps no address out: the player may join again at once.

A host keeps each client machine's lobby requests (machine and player
settings, players added and removed) to a budget: a burst of 32, then 16 a
second, enough for four players on one machine holding a menu key.
Requests past it are dropped, and the first drop is logged by machine
number alone. The budget fills again when a machine joins and when it
comes back to the lobby. The host's own machine is never limited, and the
wire is unchanged (`network_rules.c`).

A host can also limit the machines that join from one internet address
(`network.max_machines_per_address`, off by default; a dedicated server's
`max_machines_per_address`, 8 by default). A machine past it is refused
with refusal 13, "too many players from your address". Internet play's
peers are counted by the address their tunnel is heard from; local network
addresses are never limited, and neither are the host's own machine and a
machine taking back its old slot.
A speed hack of less than a tenth is let be: the host's bounds on how far
and how fast a client's player moves and fires hold it to the host's time
anyway.

The host's AIM ASSIST option in Player Options defaults to ALLOWED.
BLOCK M+KB overrides optional mouse magnetism on every machine, including
the host. Aiming with the controller or touch retains its existing behavior;
the player's saved preference and the bullets' autoaim are unchanged.
`network_host_policy.c` sends the policy reliably on client ready and on
change. Clients take it only from the host and default to blocked until it
arrives. This adds distributed message 90; network version 32 requires
matching builds so an older client cannot silently ignore the rule.

## Joining a game in progress

A game stays open when it starts (on the Xbox it closed, since every
machine had to simulate it from its first tick), and the game list shows
it. A machine that joins it is accepted as in the
pregame, and its players are added as the game adds a player in game:
every machine in the game spawns them, told by the game's own
`_message_server_add_player_ingame`. Then the host sends that machine alone
the game's settings and its start, with the host's game time (the start
message carries 16 bits of it); the machine loads the game, sets its clock
to that time and the ticks it spent loading, and takes the rest of the time
from the first game update if it is ahead (so that the game's timers read
as the host's). It takes up the host's count of updates where it is. When it has loaded, the distributed netcode
gives it the host's objects (network_objects.c), every player's statistics
and the game type's state, and it plays on as any other client.

The netcode names a player by its datum's index, which must be the same on
every machine, the one that joined too. That machine has not the players
who left (their datums stay until the game ends), nor the order in which
the others added players. So each player's datum is
its slot in the host's player list: every machine makes it there, and the
host gives a player added to the game in progress a slot whose datum is
free (`network_game_manager.c`). A player added to the game in progress
also gets its team and the game type's data, as the players at the start
do (in free for all, a team of its own).

The game is closed to joins while its machines load and after it ends.
A machine must join within 10 seconds of connecting; in a game, the host
drops a machine it has heard nothing from for 15 seconds
(`network.client_timeout_seconds`), and one that
joined the game in progress and has not loaded in two minutes.

Until it has loaded, the machine hears none of the game's messages (which a
machine in the pregame refuses, and which the others no longer need), only
a pregame keep-alive every five seconds from the host
(`network_server_manager.c`, `network_server_message_handler.c`).

## Dedicated servers

A dedicated server (`halo --server`: `docs/dedicated_server.md`) is a host
as any other, with these differences, all on the host's side:

- **No player of its own.** The host machine is in the game as machine 0
  but has no player, so its lobby counts the joined machines' players only
  (`network_server_manager.c`'s `server_ok_to_countdown`, which asks
  `server_director_ok_to_countdown` for `server.min_players` and
  `server.team_start`), and a game with one team's players may start (the
  next players to join balance the teams). The host waits for no player of
  its own to precache, and a client's player that quits the game does not
  end the host's (`network_client_manager.c`: only a local player's quit
  leaves).
- **No ticks of its own player.** The host's own action queue may hold no
  action (`player_queues_new.c`), as a game with no local player has none.
- **The director.** `port/linux/game/server_director.c` drives the lobby as
  a player at the pregame screen would: it sets the map and gametype of the
  rotation's entry, starts the countdown once the server's own rule allows
  it (`network_game_server_port_ok_to_countdown`, the rule the server checks
  each tick, then `network_game_server_port_countdown_begin`), and after the postgame
  goes back to the lobby with the next entry. The clients see a lobby, a
  game and a postgame as with any host.
- **Shutdown.** On SIGTERM, a game in progress goes to its postgame, and
  the host tells every machine it goes (`network_game_server_graceful_shutdown`)
  before it exits, so that the clients show the scores rather than a lost
  connection.
- **The flags.** Since version 39 a dedicated server's LAN advertisement
  carries `HALO_PORT_ADVERTISED_DEDICATED_FLAG` and its internet listing the
  dedicated flag (32); a listing published to the master servers is the
  same signed listing (`docs/master_protocol.md`), and the master's probe
  is answered on the tunnel's socket (`p2p.c`, `server_master_probe`).
- **The timeout.** `network.client_timeout_seconds` (15 seconds by
  default) sets how long a host waits for a silent machine, and two more
  waits with it: how long a stream's writes may stall before its connection
  is dropped (`network_connection.c`), on every machine, clients too; and
  how long a host in a game rides out its network going (an address
  renewed, a wifi drop: `network_game_server_network_lost`). So it is not
  the host's alone, and not a dedicated server's only: each machine reads
  its own setting, and nothing on the wire changes (the machines need not
  agree on it).

## Map sharing

A client may join a game on a Custom Edition map it does not have
(`port/linux/game/map_share.c`, `map_share_files.c`). A game's level name is
the map's own (`custom_maps\hugeass`), which every screen and the server
browser show, and the game record's map version is the first 32 bits of the
map's hash (`map_share_hash_version`), which says which version of the map it
is: a client plays its file of that name and version, so two versions never
meet. A file's hash is BLAKE2b's (32 bytes) of a label, its size and the
BLAKE2b hashes of its pieces (256 KiB each); a map is hashed when it is
needed (a host's game is put on it, a client's settings name its name) and
kept for the run. No map is renamed. A map downloaded beside another version
of its name is named for its hash (`hugeass_0e2b3ee4.map`), and the menus
show it as `Hugeass (2)`; a map an earlier build named so, with no map of
its name alone beside it, has its name given back as the map lists find it.

- **Asking.** A client whose settings name a map it lacks, or lacks of
  their version (`cache_files_map_present`), or one whose resource maps it
  lacks, asks the host over its connection
  (`_distributed_message_map_share_request`: the level, and which of the
  map, bitmaps.map, sounds.map and loc.map it lacks) instead of leaving, if
  `network.map_download` lets it. Its players wait to join until the host's settings
  have named the map, and for a game in progress until it is downloaded; in
  the lobby they join at once. A host that starts while a machine is still
  downloading starts the others without it: the machine's players are held
  out of the game, and so is any player it asks for meanwhile (a machine
  whose download began in the lobby does not know the game has started),
  and the machine joins the game in progress once the map is there. Not
  told to load, it is neither waited for nor timed out while the others
  load, even if the map is there before they have loaded. A
  client told to start before its download is done (by a host of an earlier
  build) puts the start off until the map is there, rather than loading a
  map it does not have yet (the damaged disc error, which stops the game).
- **The offer.** A host that shares maps (`network.map_share`) hashes the
  map, and the resource maps the map needs (its tag index says which: a tag
  whose entry's word at 0x18 is set is held whole by bitmaps.map for a
  bitmap, sounds.map for a sound, loc.map for a font, string list or HUD
  message text) that the client lacks, on a thread of their own, and
  answers with each file's size and hash (`_offer`, or why it does not:
  sharing off, or not the game's map), and which of its other machines may
  have them (`_sources`: an address on a LAN, internet play's key hash on the
  internet), again every ten seconds. A map that is not of the game's version is
  not offered. The client checks that the map is of the game's version, and
  that no file is larger than the cache loader takes, and refuses a map
  name Windows takes for a device (`CON`, `NUL`, `COM1` and the like,
  before the first dot). It connects to a LAN machine the host names only
  at an address of the host's kind (a private network's if the host's is,
  loopback only if the host's is; never 0.0.0.0, multicast or internet
  play's), so that a host cannot send its players anywhere.
- **The swarm.** The client connects to the host and up to eight of the
  others on port 5153 (of two downloading, the one of the lower machine
  connects). Each end says which files it has, whole or by piece, and tells
  the other of each piece it gets; the client asks for the rarest pieces
  first (from a random place, so that clients ask for different pieces),
  eight at a time of the host (as many as every version sends at once: it
  refuses more, so this needs no network version; two at a time held a
  download from it to about 15 MB/s, a piece coming a round trip, about two
  frames, after it is asked for), two of another player (who sends 10 MB/s
  at most, so that a slow one holds few of the last pieces), thirty-two in
  all, and the last few again of
  whoever is quicker. The pieces' hashes come from the host (from the
  others it named after ten seconds without them, and from the connections
  other machines made after thirty), all of them within a minute, checked
  against the file's hash; a frame of none is refused. Each piece is
  checked against its own as it arrives, and an end that sends a wrong one
  is not asked again. A machine
  sends of the game's files (its map, the resource maps the map needs, a
  download's pieces) no faster than `network.map_share_upload` (the host,
  1024 KB/s) or `network.map_seed_upload` (a player, 256 KB/s), round all
  its connections a 16 KiB block at a time, so that the game's own traffic
  keeps the rest of the upload; `network.map_seed = false` sends none. When
  both peers have `network.map_share_compress` enabled, each sends an additive
  `_frame_capabilities` (`10`) frame advertising the `zlib` codec right after
  `_frame_hello` on `MHS1` v1 connections; senders compress at most one `256 KiB`
  piece per frame with `zlib -3` and stream it in `16 KiB` slices via
  `_frame_block_compressed` (`11`), falling back cleanly to raw `_frame_block`
  for incompressible pieces or unpatched V1 peers (which silently ignore unknown
  frame types). Compressed pieces are strictly bounded on inflate before the
  existing BLAKE2b-256 piece check. A player that has downloaded the map sends it
  on at once.
- **Connections.** A machine takes up to 24 connections, of which 15 others
  made (the rest are kept for its own download's), four from one address,
  eight at once that have not said hello (the oldest makes way); a
  connection says hello within ten seconds, and one that sends no whole
  frame for 30 seconds is closed. The host takes connections only from its
  game's machines' addresses.
- **Internet play.** The players of an internet game reach its host alone.
  A player that shares answers the holders of the invite it joined with as
  its host does (`p2p_set_answering_players`), and a downloading client asks
  another player, by the key hash the host told, for a session as it asked
  the host (`p2p_reach_player`: up to eight at once, alongside the request to
  the host, in one topic of the invite's token). Its map sharing connection
  then goes through their tunnel, as the game's connections go.
- **Writing.** A download is written to `<file>.part` beside its file in
  custom_maps, each piece at its place as it comes (the file is not made its
  size at once), and renamed when every piece is had. A part file found
  again is checked piece by piece on the hashing thread and taken up where
  it was. A download that stops deletes a part file that holds none of its
  file, and keeps one map's part file at most (the one kept before is
  deleted), so that a host cannot fill a disk with offers.
  The client checks the map again once it has it (`custom_edition_cache_present`),
  and deletes the files the download put in custom_maps if it cannot be
  played (or if one of them could not be put there), so that none is taken
  for present; it tells the host its progress every two seconds
  (`_progress`). The host does not drop a machine downloading (and for 20
  seconds after) for adding no players or loading slowly, while what it says
  it has grew by a piece (or to the whole, and no more than the files
  offered) in the last 80 seconds, counted from the first offer of the
  game's map however often, and for whatever level, the machine asks again.
  It takes a machine's requests five seconds apart at most: one that comes
  sooner waits its turn (the last of them kept). A connection forgets which
  pieces the other end has of the download's files when the download ends.
  A download that brings nothing for a minute, or a host that does not
  answer in 30 seconds, leaves the game, saying why.
- The download's progress is drawn at the top of the screen.

## MCC package sharing

MCC supports host-only delivery for eligible local and Workshop packages.
It uses MCC-owned messages **103** (request) and **104** (response),
separate from CE sharing 83-86. Every map family uses network version **44** for automatic sharing and local base dependencies.
The shared settings record includes two 32-byte MCC digests, zero for Xbox/CE:
the gameplay/resource identity and the required-JSON identity. The distributed
header is 12 bytes, including its checkpoint epoch.

- **Permission and admission.** The existing `network.map_share` setting
  enables both CE and MCC sharing. MCC offers only the current validated
  package automatically; no manual approval list is required. Loose maps and
  `_shared` are not packages to offer. An existing `mcc_share.txt` may supply
  optional maker attribution but cannot enable or block sharing. The client requires `network.map_download`
  (existing default on) and explicit acceptance of the size/maker prompt.
  Before acceptance it receives only an offer; it creates no stage and requests
  no file chunks. If either setting is off, the download action is absent.
  Valid Workshop IDs offer a Workshop page; other content requires manual
  installation. A Workshop page alone does not install anything in a browser.
  Manual-install and failed-download guidance leaves the unjoinable session
  before displaying at the main menu. Only its copied text and Workshop origin
  survive that deliberate disconnect; it holds no host slot or transfer alive.
  Dismissal, another session or leaving the menu clears it. Live download
  consent still requires the current host's exact content identity.
- **The game's start.** A machine fetching the package from the host (its
  download prompt, then the transfer) does not hold the game's start, as a
  Custom Edition map's downloader does not: the host leaves it and its players
  out of the start (`network_game_server_hold_map_fetcher_players`) and it
  joins the game in progress once it has the package. With the gametype's auto
  team balance on, the players who start are evened as the lobby's are, so
  that the held, most of one team, do not leave it almost empty; the held join
  the smaller team when they come. A machine still checking its own copy does
  hold the start, until its admission ends: told to load before then, it could
  not.
- **Messages and bounds.** `MANIFEST` responses carry up to 16 file entries per
  page. The full offer has at most 168 entries, each with kind, a 128-byte path
  buffer, size and SHA-256. Exactly one map is required. `CHUNK` requests up to
  3072 bytes; the client window is 16 and the host supports four transfers.
  When both peers have `network.map_share_compress` enabled, the joiner sends an
  additive `CAPS` request (`MCC_SHARE_OP_CAPS = 5`, advertising the `zlib` codec)
  after receiving the complete manifest and switches to `CHUNK_Z`
  (`MCC_SHARE_OP_CHUNK_Z = 6`) for `64 KiB` sequential `zlib -3` blocks streamed
  inside existing `<= 3072`-byte response frames (`4` blocks in flight).
  Incompressible blocks fall back to uncompressed fragments with zero expansion,
  and older hosts that ignore `CAPS` fall back automatically to uncompressed
  `CHUNK` requests after 500 ms (leaving `HALO_PORT_NETWORK_VERSION` at 44 for
  additive compatibility on `testing`). Inflated blocks are bounded strictly to
  the exact expected uncompressed length before SHA-256 verification.
  Reserved fields, counts, lengths, session IDs, offsets and sender roles are
  checked. Only the sender's established reliable stream is accepted; datagrams
  and responses from other peers cannot supply content. Backpressure retries
  preserve pending responses, and manifest/data traffic consumes the shared
  `network.map_share_upload` allowance.
- **Selected files.** `mcc_share_package_build` uses the validated resource
  selection cached by `mcc_validation_resources`; it does not scan arbitrary
  siblings. Only used package `bitmaps.map`/`sounds.map` are eligible, including
  their resolved Workshop fallback paths. Root/shared base resources and
  package copies matching an installed base are omitted. Joiners must provide
  matching local dependencies; the complete gameplay fingerprint still covers
  their contents, and missing or mismatched resources prevent admission. Recognized
  package/campaign/mission JSON and referenced supported PNG previews travel
  with the map; `credits.txt`, `readme.txt`, `license.txt` and a valid bounded
  Workshop sidecar preserve attribution. `ModInfo.json` is parsed metadata,
  not an unchecked credit file. Map-only local packages are supported.
- **Metadata and size checks.** JSON is limited to 256 KiB per file; PNG to
  8 MiB and 2048 by 2048 pixels, using the existing supported decoder subset.
  The metadata planner allows at most 160 entries and 24 MiB; the staging
  envelope independently caps metadata at 32 MiB, each map/resource at 768 MiB
  and the whole offer at 1 GiB. Credit text is capped at 64 KiB. The client
  checks free space for the offer plus 64 MiB before writing. Nested paths are
  allowed only for recognized JSON/PNG; devices, traversal, duplicate names
  and file/directory collisions are refused. Required JSON is reparsed and
  hashed separately from gameplay. Unreferenced files fail validation; invalid
  optional PNGs are discarded before publication, retaining placeholder art.
- **Staging and identity.** Files are exclusively created in an owned
  `mcc_staging/dl_<digest>` directory and checked in order. The staged gameplay
  and required-metadata identities must match the advertised values. Native
  publication atomically moves the complete directory to a separate
  `mcc_maps/dl_<digest>` without replacing any destination. The exact installed
  snapshot is rechecked before successful `DONE` and joining resumes; existing local and Steam
  packages remain untouched. Cleanup is limited to owned staging entries.
  Native path checks refuse symlinks/reparse points and special files. These
  checks address untrusted remote paths, not concurrent filesystem replacement
  by another process with the same local user's authority.
- **Lifecycle.** The offer expires after two minutes; a waiting client sends
  bounded heartbeats. Initial unanswered requests time out after 30 seconds,
  stalled downloads after 60 seconds. Leaving, map/identity changes, disabling
  downloads and host preparation revision changes invalidate stale transfers
  and consent. Requests remain bound to the host's current package. Required
  campaign JSON is delivered upfront; subsequent mission maps/resources are
  obtained before their own admission, under the same host-only policy.
  A validated successful `DONE` releases its transfer slot and grants at most
  15 seconds for the client's following player-add request. That admission
  grace protects against the host's older playerless-machine deadline, but
  does not report content as still missing or hold players out of the game.
  Player admission, peer/session removal, map/identity changes, host opt-out
  or expiry clears it. Cancelled, expired, premature or replayed `DONE`
  messages cannot grant or renew the grace period.

Installed packages use a separate bounded validation hold, even when both
sharing preferences are off. Reliable MCC message **105** binds a client
generation to the exact advertised map name/origin, checksum, gameplay digest
and metadata digest. The host acknowledges before the client begins its
asynchronous file checks. Five-second heartbeats keep a twenty-second liveness
window, but never extend the absolute two-minute validation deadline. Expired
or completed holds cannot be restarted by replaying `BEGIN` on the same
connection and host revision. `READY` grants only the existing fifteen-second
player-add grace; it does not prove that an untrusted client checked its files.
Actual map loading still fingerprints content independently.

Local validation enumerates distinct usable files only for resource types the
map references. An explicit package override stays authoritative; an unreadable
or invalid override reports its file error instead of trying base alternatives.
Each distinct combination still requires the full gameplay SHA-256. An unchanged
failed exact path is not hashed again after discovery rescans; changed files or
required metadata permit a fresh check. These are local work and diagnostic
changes, with no change to message layouts, fingerprint framing or version 44.

After admission, synchronous MCC conversion has a separate bounded progress
contract in `mcc_load_network.c` and `mcc_load_network_game.c`. Reliable message
**106** carries the exact admitted name/origin, checksum and both digests,
the game round, and an increasing work sequence (204 bytes after the unchanged
12-byte distributed header). Both sending and accepted state advancement are
limited to once per five seconds. A host waits for a progressing joined peer
for at most thirty seconds without new progress and at most four minutes from
the original round binding. Replays cannot restart either expired hold. The
client also has the four-minute absolute bound; its existing 75-second
pre-start transport-silence timeout remains unchanged. Progress never marks a
machine loaded, bypasses file identity checks or reuses the missing-map state.

The server's ordinary distributed-data gate requires an already loaded player,
so minimal MCC-only routes in `network_server_message_handler.c` admit messages
105/106 from joined reliable connections before that gate. Their MCC handlers
still check joined-peer state, exact framing, identity and sender roles; datagrams
cannot establish these holds. The small start, timeout and loaded-ack hooks in
the server/client managers connect the MCC state to the existing lifecycle.
Terminal loaded acknowledgement retires the peer, all-loaded clears the host
binding, and the client's first game update clears its binding. Disconnect,
peer departure, changed identity/revision and round changes invalidate stale
state. Xbox/CE retain their established loading and timeout paths.

`mcc_loading` feeds this contract independently of its visual feedback: null
renderers and disabled loading presentation still begin/end the network work
lifecycle. Conversion pulses only write bounded reliable transport messages.
They never idle or dispatch the network, advance simulation, run widgets or
invoke normal frame callbacks while tags are incomplete.

Downloaded-file verification stays within its existing transfer. Manifest
heartbeats keep the connection responsive while the bounded checker runs,
without resetting the eighty-second last-data-progress bound. Publication
promotes SHA, CRC and selected-resource facts only after the complete file
snapshot remains unchanged. Local installed identity is established before
successful `DONE`, avoiding a second full-content pass. Cancellation joins the
owned checker and closes its readers before any stage cleanup. A package
already published survives a subsequent admission failure.

Implementation lives in `mcc_share.c`, `mcc_share_package.c`,
`mcc_share_session.c`, `mcc_share_stage.c` and the MCC metadata helpers.
Managed-copy receipts and the removal UI preserve separate ownership of
downloaded snapshots.
Browser publication uses an owned OPFS journal and commit record instead of a
directory rename; see [browser storage](../../docs/reading/browser_imports.md).
Browser gameplay, downloads and persistence have their own Milestone 14
validation gates; native results do not establish browser compatibility.

## Stages

1. (Done) Decoupled ticks: clients tick on their own clock with local input
   for local players and the latest relayed input for remote ones; the host
   no longer waits for clients; taps are accumulated so a quick button
   press is never lost; out-of-sync checks off. The lockstep netcode is
   gone: the host's per-tick game update carries no actions, and only
   keeps the clients' count of its ticks.
2. (Done) Authority: clients skip damage, deaths, spawns, pickups, item
   spawns, and scoring, and apply the host's state for them
   (`port/linux/game/network_distributed.c`):
   - every tick, every player's unit: which it is, alive or not, the seat
     it rides, shields and health (down, recharging, the damage they show),
     its powerups (camouflage and how long each has left), where it is (a
     client's own player's position is its own, within a tolerance, and the
     host takes it), and when dead who killed it;
   - what a client's players pick up, which the host decides: the client
     shows it (the HUD's message, the sound, a powerup's screen flash);
     only that client is told;
   - every two seconds, each player's ping (unreliable): the round trip
     of its machine's messages to the host and back, as the host smooths
     it, 0 for the host's own players, for the scoreboard;
   - twice a second and with every kill, the players' statistics that
     changed (once a second a few more, round them all, as the message is
     unreliable); when it changes (looked at five times a second, sent at
     most every other look unless the game ended; reliably, so never
     again unchanged), the game type's state (scores, the flags, the balls
     and their carriers, the king's hill, the players' speeds) and whether
     the game is over. A machine that has loaded is sent all of both at
     once. It counts the game type's events (captures, grabs and returns
     of the flags, laps, the balls reset, a ball passed to its carrier's
     killer), and a client announces those it has not had,
     as the host does its own; a client runs the rest of the game type's
     update that only shows the game (waypoints, messages, sounds, a
     carrier's speed).

   The messages are a kind of their own (the game's unused "data" message
   type), unreliable per tick, reliable for what must not be lost.
3. (Done) Object identity (`port/linux/game/network_objects.c`): the
   game's units, vehicles, weapons and equipment are the host's, at the same
   datum index (identifier and all) on every machine, so a message names
   one by its index.
   - The host tells its clients (reliably) of each such object it makes
     (what it is, where, how it looks) and each it deletes; clients make
     and delete theirs to match. A client that has loaded asks for all the
     host's objects and is told when it has them; from then on it deletes
     any such object the host has not told it of, and nothing but the
     host's word deletes the host's. That word has deleted a CTF flag or
     an oddball, which the game itself never deletes (two assertions,
     in `objects.c` and `weapons.c`, stop a build that is not `--release`
     there). Why the host deleted it is not known; the client follows
     the host's word whatever the reason: it takes the flag or ball out
     of its carrier's hands, and the goal its game type shows at it goes
     with it. The two assertions are not made for anything a client
     deletes in `distributed_client_delete`: the host's objects on its
     word, one in the place of an object the host creates, and its own
     the host has not told it of.
   - The objects placed when the map loads are placed alike everywhere:
     the host's word finds a client's already there. Past loading, a
     client's own objects (projectiles, effects: what only it sees) take
     indices from the upper half of the object array, clear of the host's.
   - Ten times a second, what every unit carries (the host's weapons, slot
     for slot, their ammunition, the weapon in hand, the grenades); a
     client moves the same weapon objects in and out of its units, which
     carry no grenades until the host says (not the unit tag's: a player
     spawned with the button held threw one the host's copy had not). A
     change of weapons or grenades goes to every client at once; one of
     ammunition only to the unit's player's machine at once, and to the
     others as often as they are sent that player. A client takes its own
     players' ammunition and grenade counts from the host only once a
     round trip has passed since it last fired, reloaded or threw (what
     the host says before then is from before). How old what a unit
     carries is travels in 16 bits. A change of weapons or grenades goes
     the tick it happens (not at the next tenth of a second) and once more
     a fifth of a second later, and a client keeps what the host says a
     unit carries when the unit or a weapon in it has not come yet (the
     objects come over the host's stream, what they carry in a datagram,
     read first when both come at once: a spawned player's gun came a
     second after it, at the host's next refresh) and applies it as soon
     as they come.
   - No grenade is sent: each client's copy of a unit throws its own, from
     the relayed button, and only if it has one. The host's count, less the
     one thrown, can come before the button (a player's last grenade was
     then never seen), or the button be lost: a count of another player's
     one less than the host said before, with no throw here to account for
     it (`GRENADE_THROW_TICKS`), is a throw the client missed, begun then
     (`network_objects_client_grenade_count`). Until the grenade reaches
     the hand, repeated counts leave that grenade in the inventory for
     the hand to take. An AI unit's count tells
     nothing (its grenades are unlimited), so its throw, a flag of one
     tick, goes in `IMPULSE_REPEAT_TICKS` entries, and the client tries it
     for `THROW_HELD_TICKS` or until its unit throws, even if no later
     control clears the flag. The messages and version are unchanged.
     Older hosts send each change once. Older clients apply the repeated
     counts as usual but can still miss a throw.
   - Players take the units the host spawns them with, seats are the
     host's (a client's own player's once it has ridden otherwise for
     longer than a round trip), and the CTF flags and oddballs are the same
     objects everywhere.
4. (Done) Corrections: the host sends each client where its moving objects
   are (vehicles, items, bodies) as often as they are near that client's
   nearest player (every tick within 59 world units, one tick more about
   every 59 further, every eighth at most: "The schedule"), to every client
   three times over half a second as an object comes to rest (one lost
   would leave a falling body hanging until its turn round all of them),
   and a few of those at rest, round them all. An object at rest that a
   script moves (objects_attach and objects_detach, object_teleport) stays
   at rest, so the host sends it as a moving one while it moves: Coldsnap's
   Pelicans carry their cargo that way. A client takes the host's
   word on whether each is at rest even when its copy is close enough to
   leave where it is. A body's pose goes with it: one lying limp that the
   host moves stops lying limp (the blast that moved the host's reaches
   only the machines that see the body's player), and one the host has at
   rest is on the ground, so it lies limp again where it stops instead of
   keeping the pose of its fall in the air. A client puts its copies there, and the difference is
   drawn fading over a few ticks (`render_interpolation.c`) instead of a
   jump. A vehicle no player drives, a recording's lifepod as well as a
   Pelican, moves toward each new position the host sends at its path's
   speed (the last two positions' difference over the host's ticks between
   them), and goes on along the path for a few ticks if the next is late,
   coming back to the newest if none comes. A
   jump further than a step of the path is left where the host put it. A client drives its own player's vehicle and sends where it is,
   which the host takes within a tolerance, as it does its own player's
   unit, and no further from an anchor (one it took, a newer once a
   second) than the vehicle moves in the client's ticks since, those no
   more than its own since and a little jitter (twice the tag's top speed,
   or as fast as the host's own ticks sent its copy in the last few
   seconds beyond the velocity it took of the client, whichever is more;
   since the vehicle's own looping effect last pushed it, a boost, the
   host's ticks alone, which go as fast as the boost takes it,
   no more than 3 world units a tick, and a tenth more a tick, with the
   blend distance; its velocity no faster, without the tenth, so that the
   client's word does not raise it. During a boost the host also allows
   the speed its own copy reached under the vehicle's own push. A vehicle
   falls no faster than
   that and a tick's gravity: a long fall's last moves are the host's; a
   teleporter falls back to the tolerance); a vehicle that does not fly,
   float or stay (not a Banshee, a boat or a turret), in the air, no
   higher above where it left the ground than a thing thrown up as fast
   as it went up then, and a tenth of a world unit a tick, falls to since
   (less the client's round trip, half a second at most, and jitter), with
   2 world units more (as a player on foot); a copy at rest that the
   client's word moves wakes, so that it falls and counts its time in the
   air. A vehicle's own looping effect (Extinction's Spectre boosts so)
   pushes and turns it every tick: replayed from the host a round trip
   late, those turns grew until it tipped over. The host marks such a
   push's damage event (`_damage_event_vehicle_push_bit`, bit 4 of its
   kill flags, which an older build reads only on kills), and once its
   host has marked one, the driver's machine gives its vehicle that push
   itself, at once, and leaves out the host's word of each one it gave.
   Its harm stays the host's. No message changes, nor the version. The
   host sends the client its own
   vehicle every third tick, with the client's tick it took the vehicle at
   (`_distributed_object_predicted_bit` and a 16-bit time in the object's
   state); the client compares that with where it had the vehicle at that
   tick, and past 4 world units moves it by the difference, as it does
   its own player's unit.
5. (Done) Hits (`port/linux/game/network_damage.c`):
   - A client deals no damage. What its own players' shots, grenades,
     melee and vehicles hit, it reports to the host (reliably), with the
     host's latest tick it had heard of when it made the report.
   - The host deals a report once it has checked it: from that machine's
     player; damage one of their weapons (a vehicle's a driver's or
     gunner's; now or in the last ten seconds), a grenade the host's own game
     saw them throw in the last ten seconds that has not gone off (each
     throw's explosion is taken once, its other hits and its other damage
     (a frag grenade's shock wave) that tick with it: holding grenades
     deals nothing) or the vehicle they drove (in the
     last ten seconds: its collisions) can deal (its projectiles' impacts
     and detonations, followed through the tags), no harder than it can be
     (all of it, but an airborne melee blow's half again); of the shape the
     game gives that damage: what hits at a point (a projectile's impact,
     or its detonation on what it sticks to, and an explosion) there, its
     origin its epicenter; a melee blow from the striker's head (its
     origin) and body (its epicenter), both within a few world units of
     where the host had the player; a collision from the vehicle (its
     epicenter) within a few world units and the vehicle's size of where
     the host had the vehicle the player drove, the target (where the
     client had it) no further from it than their sizes and the push the
     vehicle gives it; the origin at the target in each (an explosion's and
     a melee blow's within its reach); what hits at a point within its
     reach of where the host had the player (their unit, or the vehicle it
     rode, and its size) since it could have been fired: the projectile's
     range, or its speed for as long as its timer runs, what it sets off
     going off from there, with 6 world units more (the host keeps thirteen
     seconds of where each player was, every third tick, as a rocket flies
     and a grenade outlives its thrower, and looks no further back than
     the client's round trip and a second before the report came; not checked for what the tags do
     not bound: a projectile that sticks, which what it sticks to carries,
     one whose timer starts once it bounces or rests, a weapon's own
     detonation; no line of sight here, but below); the target within a few world units of
     where the host had it at the tick the report was made at (a player's
     unit or vehicle: the host keeps a second of where they were) or of
     where it is (more for a fast one; also for one that is no longer a
     player's, a body or a vehicle left); a line of sight to the target
     where the shooter saw it (`network.hit_line_of_sight`; off by default since
     0.9.3, when a hit without one is dealt and logged, not refused):
     for a shot, from where the host had the shooter when the client fired:
     the client fires from its own player, which it drives a round trip
     ahead of the host's copy, so the host rewinds the shooter to the
     report's stamp plus the round trip it measures for that client (to the
     nearest tick; the host keeps it from the client's input messages, the
     same stamp and the same clock), and looks at the ticks around that one
     as far as twice the round trip's jitter and a tick more, never before
     the stamp nor after now, then back for the projectile's flight: where
     its tags say how fast it flies, only the ticks a shot from where the
     host had the shooter then lands within those (its fewest and most
     ticks to the impact at its own speeds, as the game slows it, with the
     shooter's speed carried with or against it, a share and two ticks
     either way; one that homes in, up to its longest flight; one with no
     range, a needle or a plasma bolt, too), else for its longest flight in
     the share of its range
     (their view, their head, or the gun of the vehicle seat they drive or
     gun, each tick of the history and every third of the trail, and the
     host's copy as it is now when the report comes before this tick's is
     noted; a little to either side and above too, where the line from the
     point itself there is clear), to the target's
     center, the impact or the edges of its bounding sphere and a little
     more; for an explosion, from its epicenter to the target's center or
     sphere's edges, or from a point its core reaches (as the game spreads
     an explosion with a core), whoever threw it and from wherever, so a
     grenade around a corner hits what it sees. The test is the game's own
     collision test against what every machine has the same: the map's
     structure and scenery, front faces only; never units, vehicles or
     machines (doors, lifts), which each machine has where it last heard,
     nor glass that breaks. For a shot, surfaces that cannot be seen or are
     two-sided (fences, grates), and any material the projectile goes
     through (overpenetrate in its material responses), do not block it; a
     projectile that homes in is also taken along a path through a point
     beside the middle of the line, as far as it turns over that distance
     (and half that), and one that falls through a point above it, as high
     as its arc at its slowest speed rises. What does not come from the
     shooter's gun has no line looked for: a grenade's hit (it is thrown,
     and bounces), what an explosion fires, a detonation on what a
     projectile stuck to. Melee blows and collisions are at hand and are
     not looked at, nor hits on the map's scenery and devices (a light set
     in a wall). A ricochet around a corner is refused. Each report takes
     a thousand collision tests at most (a refused one a few hundred); one
     the tests run out on is taken, as is one with no point of the
     shooter's kept for those ticks. The host's log counts these refusals
     with the others ("N with no line of sight"); no message changes, and
     a client of any build is checked the same way. (This fork also keeps
     OpenCE's own check, run before it on a shot at a point: a line from
     the shooter's eye or vehicle gun at one of their trail points since
     it was fired, or from the hand message 93 gives, above, to the
     target's sphere through the map's structure alone. Either refusing
     refuses the hit, `network.hit_line_of_sight` turns both off, and a
     shot OpenCE's check saw only from a client's hand is not looked at
     again, as this one looks from no hand);
     and no more reports than the weapon that deals them fires (its rate of
     fire and projectiles a shot, with a margin; an explosion's hits count
     as one, when its damage has a reach, and no object is hit twice by
     one, the explosions of each player's reports told apart on their
     own); and (this fork, `network_fairplay.c`, `network.fair_play`) a
     bullet's hit on a player (a projectile that flies straight: not guided
     or falling; from on foot) not through a solid wall from every point
     the host had the shooter's eyes at since it could have been fired, nor
     more than 45 degrees from everywhere they aimed then (the host keeps
     four seconds of each player's eyes and aim, every tick); near misses
     of those, snaps of the aim and aim held on enemies behind walls are
     logged, as are the host's refusals of a client's positions (too far,
     too fast, too high: teleports and flying; not just after a teleporter,
     a new life or a ride) (`server/docs/admin.md`, "Fair play checks"). A report made more than three seconds ago (a burst of them held
     back while the network was out) is refused, as is one stamped with a
     tick from before the game began. A report is paid for
     before the host looks through its history, so a flood of them costs
     the sender its hits. The damage is dealt as a client's own hit can
     be: only the flags such a hit has, area damage as the game deals that
     damage (the report's only for damage dealt both ways), an explosion's
     direction from its epicenter to the target's centre (where the client
     had it) and its scale no more than its fall off over that distance
     gives (unless it does not fall off), any other's direction one long,
     and the host's multiplier and team, not the report's, its owner the
     player's unit (or the vehicle it rides, or a unit of theirs); a
     report with a number that is not finite, or a node, region or
     material the target does not have, is refused. Its own copies of a
     client's projectiles deal nothing (the report does), but once that
     client has left the game they deal what they hit, as its own do (a
     hit the client reported just before it left may so be dealt twice).
   - A vehicle's boost can turn it as well as push it. A turn applied a
     round trip late can tip it over. The driver's client predicts the push
     from the vehicle's own looping effect. Each marked push from the host
     cancels one pending prediction for that vehicle, driver and damage tag.
     Predictions expire after two seconds. Other damage using the same tag
     still plays. The host alone decides harm and how fast the vehicle may
     go. A snapshot cannot recreate the attached boost, so the client keeps
     it when discarding predicted effects. Effects that create objects are
     still discarded.
   - The host sends its clients the damage it dealt to units, and a client
     replays what it does besides the harm (which the units' states
     bring): the player's screen flash and shake, the unit's flinch, pain
     sound, knockback and stun, the scope it knocks the player out of, and
     who the HUD shows hit them. A killing blow it replays whole, so the
     body falls as the shot had it and the kill is announced with the
     host's killer (and the killer's score after it, as the host's game
     type has it: the game type's state, which brings the scores, may come
     after the blow), and a telefrag's message (a client does not decide a
     telefrag itself: it sees who blocks a teleporter a latency late); an actor's (a biped no player's, alive until then)
     too, counted by no one there (the host's statistics come as they
     are). A killing blow goes to every client; other damage to
     the machines of the unit's player, its riders and the damage's owner,
     and of the clients sent that player this tick (who can see them); a
     player's screen effects to that player's machine alone, but for a
     weapon's own shake of the player firing it (no one's damage), which
     that player's machine shows itself at once. The killing blow is sent
     with the tick's other damage and once more reliably (a client replays
     one blow of a unit only), so every body falls as the host's did: a
     body the host says is dead (the objects' states say so of an actor's,
     the units' states of a player's) that is still alive half a second on
     is killed with nothing to show.
   - A client's own projectiles respond to what they hit as the game has
     them: the host's shields and health, which the client has, say
     whether the shield or the body took the hit, and how much is left of
     it (the host's own copies of a client's projectiles likewise).
   - Every machine draws a shot's spread alike. The Xbox drew each
     round's error from the one random seed every machine shared in
     lockstep; here each machine fires every player's rounds itself, so
     each drew its own, and a burst or a shotgun's pellets landed apart on
     each screen (3 to 4 degrees apart at the median in a bots game). In a
     network game of Halo 1 with another machine in it, a round's error
     comes instead from a seed made of the shooter, the host's tick it was
     fired on, the trigger and barrel, the shot of that tick and the
     projectile of the shot (`network_shot_vector_in_cone3d`,
     `network_distributed.c`). Each machine finds the host's tick for its
     own players (its lead on the host, from their own unit states'
     stamps), for other players (the host's update number in their relayed
     actions) and for actors (the objects' states' stamp). Nothing new goes
     on the wire, and a Legacy machine draws as before (its rounds then
     still differ from ours). The aim and the muzzle still differ a little
     between machines, an actor's aim error is the host's alone, and what
     a projectile does after it is fired (its timer, a bounce's random
     angle) is each machine's own. A solo game and a recording's replay
     draw from the shared seed as before.

## Transport

What reaches the other machines, and how, decides how the game feels over
a real network as much as the model does (compared with Quake III, Source,
Unity's Netcode for Entities, lightyear and netfox):

- **Datagrams carry only what is theirs.** A datagram is known to be a
  machine's only by the address it came from, which anyone can send one
  as. So a client takes from a datagram only what the host sends in one: its
  game's advertisement, its answer to a ping, and the distributed netcode's
  messages (checked as the host's below); the game's own messages (a player
  added or removed, the game begun or over, its settings), which the host
  sends over its connection, are ignored in a datagram
  (`network_client_message_handler.c`). The host takes a client's hits,
  Discord user and readiness only over its connection too, and every
  machine drops a datagram of the netcode stamped with a tick more than 15
  seconds from the latest it had from that machine (one stamped far ahead
  would have the machine's newer ones taken for stale); a message over the
  connection is taken whatever its tick (`network_distributed.c`).
- **Nothing held back.** The game's connections (the reliable messages:
  objects made and deleted, the game type's state, hits, pickups) send each
  write at once (`TCP_NODELAY`, in `xnet.c` for the game's sockets and in
  `p2p.c` for internet play's): with Nagle's algorithm a small write waited
  for the other end's delayed acknowledgement, up to 200 ms on Windows.
- **Input every tick, unreliably, each tick's buttons several times.** A
  client sends the host its players' input after each tick, with the
  buttons of the three ticks before it, and the host sends every client
  every player's input as its tick ran it, the same way. Each tick's
  buttons are taken once, from whichever message brings them first
  (`player_queues_new.c`), so a press is lost only with four datagrams lost
  in a row, and nothing waits for a lost one to be sent again (the game's
  own per-tick update, reliable and so held up by any loss, now carries no
  input). The host's clock still reaches the clients in it, and the game's
  own client update, whose input the host no longer takes, goes ten times
  a second instead of sixty; the host takes its own players' input at
  each of its ticks.
- **As few datagrams a tick as they fill.** The unreliable messages of a
  tick to a machine go together (`_distributed_message_batch`), saving each
  one's headers (internet play's tunnel adds 36 bytes to every datagram: 15
  of its header, 16 of its tag and 5 of its own inside), each message split
  between two where one is full, so none goes out part empty; the machines'
  datagrams go in a turn that starts one further each tick.
- **Stamped with their tick.** Every message carries the sender's tick
  (its header's game time); an unreliable one (the units, the input, the
  objects, the statistics, what units carry, the damage) that arrives after
  a newer of its kind is dropped, so a late datagram never puts anything
  back.
- **Taken at the tick.** The host takes a client's players' and vehicles'
  positions (the latest of each) at its next tick, not as each arrives.
- **Fewer bytes.** Vectors travel in 16 bits a part, shields and health in
  16 bits; a unit's state goes without the parts that are their defaults
  (the vehicle and seat of one that rides nothing, the position of one that
  rides, its up when straight up, the damage its shields and body show,
  powerups and camouflage when it has none, the tick its own client
  predicted it at to any other client), 35 bytes for a player on foot
  instead of 64; a player's input goes with its tick's update once a
  message, and the buttons of the three ticks before only where they
  differ from the tick after (14 to 20 bytes instead of 24); what a unit
  carries is sent when it changes (and once a second); the moving objects
  as often as they are near the client's players, the objects at rest
  round all of them, four a tick; the players' statistics when
  they change (with every kill, twice a second), with sixteen more
  players' once a second round them all; the game type's state when it
  changes, at most two and a half times a second.
- **The players each client needs, when it needs them.** The host sends a
  client every player's unit and input as seldom as keeps the error that
  adds to the client's copy within a pixel of its screen ("The schedule"):
  every tick within 14 world units of the client's nearest player, every
  second tick from there, every third from 16.5, every fourth from 41,
  every sixth from 100 and every eighth from 152; through a zoomed view, as if that many
  times nearer (a sniper rifle's 8x sees a player 100 world units off as one
  12.5 off); and every eighth when no cluster of the client's players'
  can see theirs (the map's potentially visible set, which errs on the side
  of seeing: Halo's are coarse, and most of a map sees most of it) or they
  are dead. A client whose players
  are dead is sent the others as from where its players last were alive.
  None is ever left out, but a player who has left the game, whose unit
  goes only when it changes, and a dead player's input, which drives
  nothing. Whatever changes what a client sees goes at once:
  - a player's death, spawn or seat, and a player coming into sight;
  - a player's input every tick while their buttons or weapon choices
    change (the ticks it carries), so no jump, grenade or melee of theirs
    is missed, even out of sight;

  A client's own players' units go to it every tick, their input never (it
  has its own).
- **The round trip.** A client's input messages tell the host the latest
  host tick the client has had, which gives the host each client's round
  trip (smoothed as TCP smooths its own, once a message). The host keeps a
  second (32 ticks) of where players' units and vehicles were, and checks a
  client's hit against where the target was from the host tick the client
  had last heard of when it made the report (three ticks more), instead of
  against where it is now with a wide margin: however long the report
  took to come (the reliable channel's resending holds it up), that is
  when the shooter saw the target (as far back as the host keeps). A
  report made more than three seconds ago, or stamped with a tick from
  before the game began, is refused.
- **A browser's datagrams are datagrams too.** A browser's tunnel is a
  WebRTC data channel that never sends a message again (port/linux/README.md,
  "Browsers"), so a lost datagram is lost as on UDP and KCP sends it again,
  as on UDP. A native build gives up a lost chunk of the browser's SCTP
  after 200 ms if the browser has not given it up (`p2p_webrtc.c`), as the
  browsers' SCTP (dcsctp) can fall behind at it, or stop, on a path that
  loses datagrams. `port/web/tests/webrtc_native.mjs` checks the channel
  with a tenth of the datagrams lost each way.
- **The latency meter** (`latency_meter.c`, `display.latency_meter`) shows
  the same round trips, timed in milliseconds by when each machine sent the
  tick they come back naming (the last 64 ticks' send times kept), with
  nothing more sent: the host each client's, by the host tick its input
  names; a client its own, by its tick the host's state of its player (or,
  driving, its vehicle) says the host has it at. Each is the network both
  ways plus each machine's wait for its next tick, so a LAN reads 15 to 35
  ms. A client that has heard nothing from the host for two seconds shows
  "Connection problem"; the host logs a client silent as long. With the
  meter on, the scoreboard shows these where the machine has them (the
  host every client's, a client its own players'), and the host's measure
  in ticks, which every machine is sent, for the others.
- **Internet play's streams.** Over the internet a game's connections go
  as KCP streams inside the tunnel (`p2p.c`, `port/third_party/kcp`). The
  round trip an acknowledgement reports is the other machine's to set, so
  it is capped at KCP's longest timeout (60 seconds) before it is used.

## Where the numbers come from

How often the host sends what, how far an error glides and how far the host
takes a client's word are our own numbers: worked out from what each is for,
then measured on our own rig (`tools/netcode_rig.sh`, "Testing" below) and
set from what it measured. The public sources gave the ideas, not the
numbers:

- Bungie's GDC 2011 talk on Halo: Reach's networking ("I Shot You First",
  David Aldridge): a host that sends each client what matters most to that
  client's view first, by distance and direction, and that takes a client's
  word on where its own player is.
- Riot's articles on VALORANT's netcode ("Peeking into VALORANT's
  Netcode"): an authoritative server, a client that predicts its own
  movement, the server's own simulation as the final word.
- Quake III's source (`cg_predict.c`'s `cg_errorDecay`, 100 ms), and the
  common practice in client prediction of smoothing a correction over about
  a tenth of a second: a prediction's error smoothed over about 100 ms, and
  a jump too far for any network put there at once.
- Glenn Fiedler's "State Synchronization" (Gaffer On Games): updates by
  priority, each machine's copies smoothed toward what it is told.
- Halo 1 itself: its 70 degree field of view (`first_person_camera.c`), its
  weapons' zoom magnification (`weapon_get_zoom_magnification`), its motion
  sensor's 15 ticks (`motion_sensor.c`), and a biped's collision radius (0.2
  world units, read from the tags during the tests).

The rig plays 16 players (the host's, 12 server bots and 3 joining clients,
each a scripted bot) on one Linux machine, each run in a network namespace of
its own, with netem delaying every packet 40 or 75 ms each way (80 and 150 ms
round trips) and dropping 1% or 3% of them, for a minute counted after 40
seconds. Each machine writes its trace; `tools/netcode_measure.py` lines the
clients' ticks up with the host's (again every 150 ticks: a client's clock
moves against the host's) and measures every copy of every other player
against where the host has them.

### The schedule

A copy of another player is driven from the input the host relays every
tick while their buttons change, and put right by the state the host sends:
the slower the state comes, the further the copy can drift. What a slower
schedule adds is seen as an error on the screen: that many world units over
the distance, in radians, times the pixels a radian takes, 960 / tan 35
degrees (1371) for a view 1920 pixels across at Halo's 70 degrees, and that
many times more through a zoomed view. So the host sends each player and
moving object as seldom as keeps the error that adds within a pixel: the
smallest error a screen can show.

To measure what each period adds, every other player was sent to every
client at that period alone (`HALO_NET_TEST_PERIOD`), on Blood Gulch (open)
and Chill Out (close), at a 150 ms round trip and 3% loss; the error the
copies had 95 times in 100, less the every-tick one (0.053 world units), the
larger of the two maps:

| Period (ticks) | Added error (world units) | Every tick nearer than (world units) |
| --- | --- | --- |
| 2 | 0.010 | 13.7 |
| 3 | 0.012 | 16.5 |
| 4 | 0.030 | 41 |
| 6 | 0.073 | 100 |
| 8 | 0.111 | 152 |

Every eighth tick is the slowest for anything in sight: at it, a copy was
within a biped's collision radius (0.2 world units) of the host's player 95
times in 100 (0.16), so a shot at the copy is a shot at the player; every
twelfth was not (0.28). A player out of sight (the map's potentially visible
set) or dead goes every eighth tick too, so one who comes into sight (sent at
once) is as close as one in sight; the motion sensor, every 15 ticks, needs
them less often. A zoomed view counts that many times as near, in its view
to the corners (a sniper rifle's 8x: a player 100 world units off is sent as
one 12.5 off, every tick). The moving objects were measured the same way
(`HALO_NET_TEST_OBJECT_PERIOD`): a dropped weapon's copy met about 0.043
world units more error a tick of the period, so an object goes one tick
slower about every 59 world units (every eighth at most); vehicles' copies,
driven by their drivers' input, barely changed with the period at all.

### Corrections

A copy put right glides half of the way each tick (seven eighths of the
error in 100 ms, as Quake III and Source smooth theirs), and a larger error
is put there at once. A client's copies are only seen, so each glides the
errors it met but once in 10,000 corrections (the 99.99th percentile), so
that what the network does glides and only a respawn or a teleporter's jump
does not; the host's copy of a client's player is what every machine is
told and what hits are checked against, so it glides only what it met 99
times in 100, and is put where the client says otherwise. A quarter of a
world unit rounded up:

| Copy | Met (world units) | Glides within |
| --- | --- | --- |
| A client's of a player (and of an object: a dropped weapon met 2.2) | 1.21 (99.99%) | 1.25 |
| A client's of a vehicle | 0.66 (99.99%) | 0.75 |
| The host's of a client's player | 0.10 (99%) | 0.25 |
| The host's of a client's vehicle (a scripted drive) | 0.10 (99%) | 0.25 |

### Tolerances

A client puts its own player where the host has them only when the host's
word on a tick is further than a tolerance from its own record of it: twice
the furthest the two were apart in every run (0.51 world units), a quarter
rounded up, 1.25. The host takes a client's word on its player within its
own tolerance, which must be further than any client's (this build's 1.25,
older builds' and Legacy's 3) by as far as a player runs in the three ticks
the host still tells a client which of its ticks it has them at (0.11 world
units a tick, the fastest 99 times in 100): 3.33, a quarter rounded up, 3.5.
Nearer, a client the host no longer takes would not put itself right, and
the two would disagree for good. The furthest the host's copy was from what
an honest client said was 2.48 world units, within it. A client's vehicle
keeps its 4 and the host's 5: 1 holds for vehicles to 0.33 world units a
tick, and the fastest went 0.23.

### Before and after

Each cell is before, then after. 16 players, the mean of the three clients
(bandwidth: the host's bytes to each client; a copy's error: every copy of
every other player against the host's, each tick), on Blood Gulch but for the
last row:

| Round trip, loss | kbit/s a client | Unit states a second | Copy error, 95% (world units) | On screen, 95% (pixels) | Copies within a biped's radius | Copies snapped | Own player corrected |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 80 ms, 1% | 247, 204 | 305, 212 | 0.077, 0.084 | 6.1, 6.3 | 99.7%, 99.8% | 6, 0 | 0, 0 |
| 80 ms, 3% | 238, 219 | 301, 210 | 0.070, 0.084 | 6.7, 6.3 | 99.6%, 99.7% | 9, 3 | 0, 0 |
| 150 ms, 1% | 246, 209 | 292, 202 | 0.068, 0.084 | 6.9, 5.6 | 99.6%, 99.7% | 1, 2 | 0, 0 |
| 150 ms, 3% | 237, 210 | 290, 209 | 0.066, 0.083 | 6.5, 7.0 | 99.9%, 99.6% | 4, 1 | 0, 0 |
| Chill Out, 150 ms, 3% | 299, 286 | 402, 344 | 0.057, 0.058 | 10.0, 8.9 | 99.9%, 99.9% | 14, 2 | 0, 0 |

The host sends 8 to 17% less on an open map (4% on a close one) and about
30% fewer unit states (14%), for copies 0.01 to 0.02 world units further off
that look the same on the screen (within a pixel, as the schedule means
them to), as many within a biped's radius of the player, and fewer snapped.
No client's own player was put right in an honest game, before or after.

## Testing

`debug.network_test` (`port/linux/game/network_test.c`) hosts or joins a
game without the menus (in a team game the joining player takes the other
team; `local:<map>` plays a local split screen game instead, which the
bots of `bots.count` join), and `debug.test_input` plays controller 1 with a scripted bot (or,
`look:<seed>`, one that stands still, only turning and looking up and
down); each machine logs every player's position, health and shields,
where they aim and face, their animation state and how hard they move,
weapons, grenades, score, kills and deaths every second, with the objects
made and removed and the hits reported, dealt, rejected and replayed, so
two machines' views of one game can be compared. `debug.network_test_kill`,
`debug.network_test_shoot`, `debug.network_test_vehicle` and
`debug.network_test_pickup` script kills, hits, a vehicle ride and a weapon
swap the bots' wandering does not reach (the scripted hits are not aimed: a
host of this fork refuses them as silent aim unless its `network.fair_play`
is `log`; `debug.network_test_aim` instead has each player aim at the next
and fire their weapon, real shots the host must deal) (`debug.network_test_pickup_weapon`
picks the weapon: the first whose tag name has it in it, as "sniper"; with
`debug.network_test_shoot_weapon` the test shots use the carried weapon whose
tag name has that in it (the host gives the last player one lying about
while they carry none), and with `debug.network_test_shoot_flight` each
lands as long after it is fired as its projectile takes to fly there, at
the target as it is then, so the host's look back for a projectile's flight
is tested),
`debug.network_test_chat` has each machine's player say a chat line to
everyone, one to the team and one to the vehicle (the host seats the last
two players in one first), then the host mutes the last player for a
minute, each says a line, the host unmutes them and each says another,
each says a line with a link (a client's sent past its own check, for the
host to refuse), the host turns the text chat off (and on again) as each
says one more, the host mutes the last player for everyone (as its
scoreboard does) around a line each, and the last player's machine mutes
the host's for itself (as a client's scoreboard does) before another; then
each says a line at the carnage report and another two seconds into the
lobby after it, all of
which every machine's `debug.txt` records as
it shows them (the notices as `chat notice:`), and `debug.network_test_score`
shortens the game, to test the next (`host:<map>:<variant>,<variant>...`
plays the variants in turn, the next once a game is over, as the host's
button on the scores does). `debug.network_test_public` lists the host's
game in the server browser, and `browse` joins the one listed there with the
most players (not co-op, if it can), as the server browser does
(port/web/tests/internet.mjs plays the native build and browsers so).
`local:<map>[:<variant>...]` sets up a split
screen game instead, as Multiplayer, Split Screen does: no other machine
joins it. `debug.network_test_elevator` rides a campaign
level's elevator in co-op, each machine logging its riders' heights over its
own floor every tick. `debug.network_test_devices` logs every machine's
devices each second while the host flips their groups, for
`tools/device_sync_check.py` to compare, and `debug.network_test_looks` its
vehicles' regions' permutations while the host changes them, and
`debug.network_test_extras` each player's flashlight and weapon heat while
the host turns them.
`debug.network_test_shots` logs every round each
machine fires, keyed by its shooter and the host's tick, with its
direction and where its projectile ended (a joining machine's player holds
the trigger a second in every three), and `tools/shot_sync_check.py`
compares the machines' rounds (`debug.network_shots_own_random` draws each
machine's own spread again, for a before). `debug.network_latency` and
`debug.network_loss` hold back what a machine receives and drop some of its
datagrams, to test as over the internet. `debug.network_corrupt` damages
that share of the datagrams a machine receives at random (bytes changed,
cut short, stretched to a full datagram, or replaced throughout: `xnet.c`),
and `debug.network_corrupt_stream` that share of its reads of connections
(a damaged connection is closed, so a little goes a long way), from
`debug.network_corrupt_after` seconds after the start (what a host sends its
own client over the loopback is damaged too, so the game is set up and
started first), to test that nothing another machine sends can crash the
game: a host and a client with a third of their datagrams damaged must play
on, their logs noting what they refused.

With `log`, `debug.network_test` hosts and joins nothing: it logs the game
one machine plays (a `map_name` in `init.txt` plays one without the menus),
as above. `debug.network_test_cues` has the host, or that machine, run
console lines at their ticks, from the first tick every player is in.

The host logs to `debug.txt` when a player on another machine presses the
action button where the host has nothing for them to pick up, with where it
has them and the nearest item: a client that sees a pickup the host does
not.

### Comparing two builds

`tools/net_compare.py` checks that two builds play a network game in step:
a build with a change to the simulation, the compiler or the maths against
one without. It plays them together on the loopback, build A
hosting and B joining (and, with `--swap`, the other way round), on each
map given, each copy's player a seeded bot (`debug.test_input`
`bot:<seed>`, `--events` adds `debug.network_test_shoot` and
`debug.network_test_kill`), headless (`debug.null_renderer`, with no
display; or with `--window` a hidden window, on the display the tool was
started with, `DISPLAY` or `WAYLAND_DISPLAY`, or `--display`'s: a virtual
one, Xvfb, rather than a desktop), and compares the two machines' logs:

```sh
python tools/net_compare.py --a build/linux/halo --b <other checkout>/build/linux/halo \
    --data <folder holding maps/> --maps bloodgulch,beavercreek,hangemhigh --swap
```

It needs the retail maps, so it runs on a developer's machine or a
self-hosted runner, not in the public CI; run it before merging a change to
a build's compiler, maths or the simulation itself. A build
is its executable: a build's (`build/linux/halo`) or a release's. Each copy
gets its own folder (an executable, `config.toml` written in the copy's
folder, a data root linking the maps, and saves) in `build/net_compare/`,
removed when every game passes. It prints PASS, FAIL (with the first
divergent player, tick and field) or ERROR (a copy that did not start, join or log) for each game and
a line of figures; a copy's log and the end of its `debug.txt` are kept for
each game. It exits 0 when every game passes, 1 when any fails, even if
another was an error (a divergence is the finding; an error only a gap in
it), else 2 when any was an error. Each copy runs in a process group of its
own, which the tool ends however it ends: stopped with Ctrl-C, SIGTERM or
SIGHUP, it stops the copies and exits 128 plus the signal's number, and
killed outright, the kernel ends the copies (`PR_SET_PDEATHSIG`). `--compare <host log>
<client log>` judges two logs already written, and
`--a-wrapper`/`--b-wrapper` run a build under another program (a tracer, a
debugger). Both builds
must log the drift (below): one built before it is an error.

The host decides and a client predicts its own player, so the comparison
is not lockstep's bit for bit, but of what the netcode allows:

- **Each second's state.** For every player, what the host logged and what
  the client logged at the same tick (the machines' clocks agree: the
  ticks match). Positions within 1 world unit: a remote player's word
  comes a tick or so late, a client's prediction reaches the host as late,
  and a player runs about 0.08 world units a tick, so identical builds are
  0.04 apart on average and 0.24 at most, and a client puts its copy of a
  remote player where the host has it past `REMOTE_BLEND_DISTANCE` (1
  world unit); out for 2 seconds in a row fails. Aim within 15 degrees,
  body and shield within 0.15, and alive or dead, riding, grenades,
  weapons, score, kills, deaths and team the same: out for 3 seconds in a
  row fails, as the host's word on damage, a death, a pickup or a score is
  a round trip, or a death blow's wait, late, and a player thrown by a
  blast aims as no input says for a second or two. Rounds within 3: out
  for 6 seconds fails, as a client keeps its own player's ammunition
  while it fires and takes the host's (a pickup's) only once it stops
  (`network_objects.c`).
- **Drift.** Those agree between builds that simulate differently too,
  as the netcode corrects every copy toward the host's. What does not is
  how the host moves a client's player: each tick the host moves it on
  from where it took the client's last prediction, with the client's
  input, and then hears the client's prediction of the same tick. Where
  the host took the last a tick ago, it was of the client's tick before,
  and the host has the input of the client's tick, both machines moved
  the player one tick with the same input from much the same place, and
  `distributed_take_prediction` (network_distributed.c) notes how far
  apart the two moves were, and whether further than
  `DIVERGENCE_APART_DISTANCE` (0.0001 world units, far above the last
  bits' rounding). (The moves, not where they end: the host puts its copy
  only halfway to a prediction a little off, so where it ends would be as
  far off for ticks after anything that set them apart.) Identical builds
  move it alike to the last bit but where the player touched something
  the two machines have in slightly different places (the other player,
  a grenade's blast, an item knocked about). A build that moves a player
  otherwise is apart in most of the ticks the player moves. More than 60%
  of the ticks apart fails.

The per-second line each machine logs (`network_test_log_players`) is:

```
network test: tick <tick> player <index>: (<x> <y> <z>) h<body>/<shield>[ riding][ camo] g<grenades>/<grenades> w
  a<aim yaw>/<aim pitch> f<facing yaw> l<look yaw>/<look pitch> as<aiming screen>/<looking screen> st<animation state>
  thr<throttle>[ <weapon tag>:<rounds>...] s<score> k<kills> d<deaths> f<team kills> t<team> m<machine>
  [player <index>: dead s<score> k<kills> d<deaths> f<team kills> t<team> m<machine>] ...
  | items <on the ground> (+<created> -<deleted> !<failed> x<removed>) | <playing|game over> to <score to win>
  | sent <n> received <n> corrected <n> | hits <n> dealt <n> rejected <n> replayed <n>
  | local <player> camera (<x> <y> <z>) respawn <ticks> | drift <ticks> <apart> <mean> <largest>
```

(on one line; a riding player's position is the vehicle's, angles are in
degrees, a weapon's tag is its tag index's low 16 bits in hexadecimal, and
its rounds are those loaded and in reserve). `drift` is the host's: how
many ticks of the second it compared a client's move of its player with
its own (above), how many of them were apart, and the mean and largest
distance apart (world units); a client's is 0. net_compare.py reads every
field but the items, the hits and the camera, and compares the last game a
log has.

Calibration (on one 24-thread computer, with up to four games played at
once, 60 seconds each, both ways round, on bloodgulch, beavercreek,
hangemhigh, chillout, prisoner, ratrace, longest and carousel):

| Builds | Games | Result | Ticks apart |
| --- | --- | --- | --- |
| The Linux build against itself | 64 | 63 pass (one copy crashed, an error) | 0-13%, up to 42% with the frames uneven |
| The Linux build against itself, `--events` | 12 | 12 pass | 7-36% |
| B's players 0.5% faster | 10 | 10 fail, at the first second compared | 77-88% |
| B's players 2% faster | 6 | 6 fail, at the first second compared | 88-93% |
| B's gravity 0.5% or 2% stronger | 14 | 14 pass | 25-38% |

(B a build of the same sources with `movement_desired` or `global_gravity`
scaled in `biped_update_physics`, a change made for the test.) A change to
how players move on the ground is caught in the first second; one that
changes only the ticks in the air, as gravity does, is within what
identical builds show, and not caught. Positions agree to 0.04 world units
on average, 0.24 at most, in every game, perturbed or not: the netcode
corrects them.

`tools/netcode_rig.sh` (Linux: `unshare -rn tools/netcode_rig.sh`, with
`GAME`, `MAPS` and `OUT` set) plays one measured game of 16 players in a
network namespace of its own, nothing reaching any network, with netem's
delay and loss on its loopback (`DELAY`, `LOSS`), and `python3
tools/netcode_measure.py OUT` reads its traces: the numbers of "Where the
numbers come from". `HALO_NET_TRACE` (a file) has each machine write every
tick's players, where they aim and their zoom, the vehicles, what the host
sent each client, what a client took, and every correction, and
`HALO_NET_TEST_PERIOD` and `HALO_NET_TEST_OBJECT_PERIOD` send every other
player, or every moving object, at that period alone, to measure what it
adds. All three are off unless set.
