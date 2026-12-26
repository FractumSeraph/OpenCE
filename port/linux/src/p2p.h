/*
P2P.H

Internet play (p2p.c): machines that shared an invite reach each other's
system link games as if they were on one LAN. xnet.c routes the game's
traffic for them through here; sdl_platform.c passes invite links in and
out through the clipboard, as the player's settings allow.

Addresses and ports are in network byte order.
*/

#ifndef __HALO_LINUX_P2P_H
#define __HALO_LINUX_P2P_H

/* starts internet play, if network.online is set, when the game starts
its networking; local_address is the address the game's sockets are
reached at (network.address, else 127.0.0.1) */
void p2p_initialize(unsigned long local_address);

/* on the desktop, before anything else: if this process was started with
an invite link (halo://join/...) and another copy of the game is running,
passes the link to it and returns nonzero (this one should quit) */
int p2p_hand_off_invite(void);

/* joins the game an invite link or code leads to; text may hold other
words around it. Returns nonzero if it held an invite */
int p2p_join_invite(const char *text);
/* p2p_join_invite for the invite of a public game without a password (a
listing's), which a player in it shares on Discord too (discord.show_join) */
int p2p_join_listed_invite(const char *text);
/* an invite link opened from outside the game (a link clicked while it was
closed or running, Discord's Join): joined from the main menu through Online
Games once the menus are up, in a game as p2p_join_invite (p2p.c) */
void p2p_link_opened(const char *text, int public);
#ifdef HALO_GAME_BROWSER
/* the link p2p_link_opened holds for the menus, taken (invite_prompt.c):
nonzero if there was one; public as p2p_join_listed_invite's */
int p2p_take_link_join(char *text, int size, int *public);
#endif
#ifdef HALO_GAME_BROWSER
/* the invite of the game this machine hosts on the internet (its 44 digits,
without halo://join/); 0 when it hosts none (browser.c) */
int p2p_hosting_invite(char *text, int size);
/* as p2p_hosting_invite, but 0 also when the game is private or has a
password: only a public game without a password is listed by its invite
(browser.c) */
int p2p_hosting_listable_invite(char *text, int size);
/* the game list took the hosted game's invite (browser.c): the token is
public now, so going private or setting a password makes a new one; one
that is no longer public is replaced at once */
void p2p_hosting_invite_announced(const char *invite);
/* a new invite for the game hosted, at once (a matchmaking server's, for
each match: port/common/server/host/server_matchmaking.c); the last one joins no more */
void p2p_new_invite(void);
/* whether the game this machine hosts has a password (Server Setup's
PASSWORD: p2p_set_hosting_password): its host then takes joins from the
internet only through the locked invite (network_server_manager.c) */
int p2p_hosting_has_password(void);
/* whether a game this machine hosts may be joined from the internet
(p2p_set_hosting_allowed): not one hosted for the LAN alone */
int p2p_hosting_internet(void);
#ifdef HALO_GAME_BROWSER
unsigned long p2p_peer_public_address(unsigned long game_address);
unsigned long p2p_public_address_number(void);
int p2p_joined_invite(char *text, int size);
void p2p_joining_host(const unsigned char *identifier);
#endif
#endif

/* why the last invite joined has not reached its host, for a failed
join's message: 0 it has (or none was joined); P2P_JOIN_NO_ANSWER the host
never answered (it stopped hosting, or quit); P2P_JOIN_NO_CONNECTION it
answered, but the tunnel could not get through (both networks' NATs too
strict) */
enum
{
	P2P_JOIN_NO_ANSWER = 1,
	P2P_JOIN_NO_CONNECTION = 2,
};
int p2p_join_failure(void);
/* hosting: how many players' joins failed since it was last asked (the
host answered, and the tunnel never got through: a strict NAT on either
side), and none until the next */
int p2p_take_failed_joins(void);

/* this machine's identifier, which its XNADDR carries (6 bytes) */
const unsigned char *p2p_identifier(void);
/* port (this fork): whether internet play's own machinery runs (its UDP
tunnel, the brokers' listings, the pings, the art's downloads): with
network.online, and never in the browser's build, which a page has none of
and which plays online through the page instead (its WebRTC and the native
gateway), so that its INTERNET PLAY row shows the setting as it is */
int p2p_native_online(void);
/* the address the game reaches the machine with this identifier at, if it
is an internet play peer (reached yet or not) */
int p2p_peer_address(const unsigned char *identifier, unsigned long *address);
/* Online Games' pings before joining (p2p_probe.c): while on (the screen
is open, and network.ping_games), the hosts asked about may be probed; never
when internet play is off */
void p2p_probe_browse(int on);
/* Delta's doorbell (browser.c; docs/delta/link.md, "The doorbell"): listened
for over the signalling connections to our brokers, NULL or "" for none
(0 while internet play is off: nothing taken); and the rings heard since
the last call */
int p2p_doorbell(const char *doorbell);
int p2p_doorbell_rings(void);
/* the round trip in milliseconds to the host of an invite (its code: the
host's key hash and token in hexadecimal), as a probe measured it; -1 if
none has. wanted: probe it (only a host that answers pings, as the list
says, should be asked about) */
int p2p_probe_ping(const char *invite, int wanted);
/* the last round trip to the machine with this identifier in milliseconds
(the tunnel's own pings), if the tunnel reaches it; -1 if not, or not timed
yet */
int p2p_peer_ping(const unsigned char *identifier);

/* a destination the game sends to or connects to (stream: a TCP socket;
socket: the game's UDP socket connected to it, else -1): 1 if it is a peer's
address, rewritten to the local address standing in for it; -1 if it is a
peer's (or was) but the peer cannot be reached now (the game's traffic must
not go to the address itself); 0 if it is not a peer's */
int p2p_outgoing(int stream, int socket, unsigned long *address, unsigned short *port);
/* a source the game received from, accepted from or is connected to: if
it is one standing in for a peer, the peer's address */
int p2p_incoming(int stream, unsigned long *address, unsigned short *port);
/* whether a source the game received from or accepted from, as the system
gave it (before p2p_incoming), is a peer's address, or one that was a
peer's. A peer's traffic reaches the game only from the local addresses
standing in for it, never from its address itself, so such a source is
not the peer: the game drops what came from it */
int p2p_spoofed_source(unsigned long address);
/* the local addresses standing in for this port (a broadcast's) on every
peer; returns their count */
int p2p_broadcast_targets(unsigned short port, unsigned long *addresses, unsigned short *ports, int maximum_count);
/* a datagram the game sends from a socket with the local port source_port
(bound: not 0) to address and port, sealed onto the tunnel at once (no
stand-in carries it; one is made for the answers when they come): 1 if it
is a peer's address (sent, or lost as a datagram may be); -1 if it is a
peer's (or was) but the peer cannot be reached now; 0 if it is not a
peer's */
int p2p_send_datagram(unsigned short source_port, unsigned long address, unsigned short port, const void *data,
	int size);
/* the same for a broadcast to port: to every peer the tunnel reaches;
returns their count */
int p2p_broadcast_datagram(unsigned short source_port, unsigned short port, const void *data, int size);

/* the game's socket has this local port: bound, given one, or listening
(stream and listening: it is hosting). Peers reach only these ports (a
stream's only while it listens), and datagram ports it sent them from */
void p2p_socket_port(int socket, int stream, int listening, unsigned short port);
/* a socket that peers are not to reach (bound to 127.0.0.1 alone) has this
local port: traffic from it is not a peer's whose stand-in had the port */
void p2p_port_taken(int stream, unsigned short port);
/* the game closes a socket, a datagram one of this local port (0: none, or
a stream's) */
void p2p_socket_closed(int socket, unsigned short datagram_port);

/* the host's reachability, in one or two short sentences for the menus
(Server Setup, the lobby): whether the router forwards the tunnel's port
(UPnP), whether this network's NAT lets most players in (the two STUN
servers saw the same port), and what to forward if not. 0 (text empty)
when internet play is off. check_network starts the STUN servers' look,
which hosting does anyway, so the status is known before the game starts */
int p2p_hosting_status(char *text, int size);
void p2p_check_network(void);
/* the same facts as fields, for the dedicated server's status (sv_status,
its control panel): 0 when internet play is off (reach zeroed) */
enum
{
	P2P_UPNP_NOT_ASKED,
	P2P_UPNP_FORWARDED,
	P2P_UPNP_NO_ROUTER,
	P2P_UPNP_REFUSED,
};
struct p2p_reach
{
	/* the tunnel's UDP port, and whether it stays from run to run */
	unsigned short port;
	int port_fixed;
	/* P2P_UPNP_*, and whether network.allow_upnp lets it ask */
	int upnp;
	int upnp_allowed;
	/* the STUN servers that answered, whether two of them saw different
	ports (a strict NAT), and whether the look is over */
	int stun_answers;
	int strict;
	int settled;
};
int p2p_hosting_reach(struct p2p_reach *reach);

/* text for the clipboard (a new invite link), once; NULL if none. Called
from the main thread, which copies it only with network.copy_to_clipboard */
const char *p2p_take_clipboard_text(void);

/* whether a game this machine hosts may be joined from the internet (an
invite, Discord): the PC menus' Create Game > Internet (the default), not
> LAN */
void p2p_set_hosting_allowed(int allowed);
/* the invite link of the game this machine hosts (empty, 0: none, or LAN
only) */
int p2p_invite_link(char *link, int size);
/* the site's join page, before an invite's digits: the link a copied invite
is (p2p_invite_share_link), which opens halo://join/<digits> in the game */
#define P2P_INVITE_PAGE "https://chupathingy.org/join/"
/* the hosts (and the hosts under them) whose /join/<digits> pages are read
as invites, as halo://join/ links are */
#define P2P_INVITE_PAGE_HOSTS "chupathingy.org", "halo.milenko.org"
/* where an invite's digits start in text: after its halo://join/, or after a
join page's https://chupathingy.org/join/; NULL if text has neither */
const char *p2p_invite_link_digits(const char *text);
/* the link to share for an invite (a copy for the clipboard): a
halo://join/ link as its join page (P2P_INVITE_PAGE), which Discord and
chat programs make a link of, anything else as it is. 1, or 0 if it does
not fit */
int p2p_invite_share_link(const char *invite, char *link, int size);
/* an invite (a link or a code, or any text holding one) as the log shows
it: its first digits only, since players post their logs and an invite lets
anyone join; the dedicated server's log, its operator's, has it whole */
const char *p2p_invite_log_text(const char *invite, char *text, int size);

/* the hosted game's players and the most it takes, which Discord shows
(0, 0: not hosting; until the game says, the machines the tunnel reaches
are shown). The game's server calls it as they change (calling it with the
same counts again costs little) */
void p2p_set_game_player_counts(int count, int maximum);

/* ---- the server browser's public games (p2p_lobby.c) */

/* whether the game this machine hosts for the internet (not LAN) is listed
in everyone's server browser: Create Game's PUBLIC; a private game is
reached only by its invite. Going private makes a new invite, if the old one
was listed */
void p2p_set_hosting_public(int public);
/* whether the game this machine hosts is listed in everyone's server
browser (PUBLIC, and network.public_lobby) */
int p2p_hosting_listed(void);
/* the network version a host advertises (its game's advertisement, its
server browser listing): network.advertise_version's when this build plays
with it, else HALO_PORT_NETWORK_VERSION_ADVERTISED; in a game on an MCC map
(mcc) one an MCC game plays with (halo_port_limits.h) */
unsigned int network_version_advertised(int mcc);
/* the password of the game hosted for the internet (Server Setup's
PASSWORD; NULL or empty: none): its listing lets only those who know it
join from the server browser, and its invite link is a locked one, which
joins only with the password (p2p_locked_invite_unlock). Setting or
changing it makes a new invite at once (the old link joins no more). It
takes a few milliseconds (the password's keys) */
void p2p_set_hosting_password(const char *password);
/* a locked invite (a game with a password's link, from anywhere: the
clipboard, a link opened, Discord) waits for its password: the menus ask
for it (invite_prompt.c). Unlock joins the game if the password is the
game's, else returns 0 (it takes a few milliseconds); cancel forgets it */
int p2p_locked_invite_waiting(void);
int p2p_locked_invite_unlock(const char *password);
void p2p_locked_invite_cancel(void);
/* whether a dedicated server hosts: its listing says so, for browsers that
list dedicated servers apart (the next p2p_set_game_listing publishes it) */
void p2p_set_hosting_dedicated(int dedicated);
/* the hosted game's details as listed (printable ASCII is kept; NULL leaves
one as it was): the game's server calls it as they change (calling it with
the same again costs little) */
void p2p_set_game_listing(const char *name, const char *map, const char *gametype, int engine_type, int kind,
	int open, int in_progress, int has_teams, unsigned int version);
/* the map's format in a listing (OpenCE's network version 46: its stamp's
fourth byte), by its family: not said, an Xbox map, a Custom Edition map,
an MCC map */
enum
{
	P2P_MAP_UNKNOWN = 0,
	P2P_MAP_XBOX = 1,
	P2P_MAP_CE = 2,
	P2P_MAP_MCC = 3
};
/* the hosted game's bots among the players p2p_set_game_player_counts says
(-1: not known) and its map's format (P2P_MAP_*): its listing then counts
people and bots apart, as OpenCE's browsers of 46 show them, when they fit
(p2p_listing_population_fits). The game's server calls it as they change */
void p2p_set_game_population(int bot_count, int map_format);
/* the server browser: while on, the public games are gathered (asked for
when turned on, and by p2p_lobby_refresh) */
void p2p_lobby_browse(int on);
void p2p_lobby_refresh(void);

enum
{
	P2P_LISTING_NAME_SIZE = 32,
	P2P_LISTING_MAP_SIZE = 32,
	P2P_LISTING_GAMETYPE_SIZE = 24,
	/* an invite link's text (P2P_LINK_SIZE) */
	P2P_LISTING_INVITE_SIZE = 77,
	/* a password's game's: its host's key and its key's hash, and its token
	sealed (P2P_KEY_SIZE, P2P_KEY_HASH_SIZE, P2P_SEALED_TOKEN_SIZE) */
	P2P_LISTING_SIGNING_KEY_SIZE = 32,
	P2P_LISTING_KEY_HASH_SIZE = 16,
	P2P_LISTING_SEALED_TOKEN_SIZE = 56,
	/* a master server's word on a listed server (master_list.c) */
	P2P_LISTING_PUBLISHER_SIZE = 32,
	P2P_LISTING_REGION_SIZE = 16,
	/* the masters that list it, by their key ids (a Discord link's pass is
	shown from one of them: player_link.c) */
	P2P_LISTING_MAXIMUM_MASTERS = 4,
	P2P_LISTING_MASTER_KEY_ID_SIZE = 8,
	/* the most players a listing that counts bots apart may say (OpenCE's
	browsers of 46 turn away one with more) */
	P2P_LISTING_MAXIMUM_PLAYERS = 128,
};
/* whether people and bots may be listed apart: both said, and together no
more than the most players, which is 1 to P2P_LISTING_MAXIMUM_PLAYERS */
int p2p_listing_population_fits(int people, int bots, int maximum);

struct p2p_listing
{
	/* (empty for a locked one until p2p_listing_unlock opens it) */
	char invite[P2P_LISTING_INVITE_SIZE];
	/* the host's (its XNADDR's abEnet once reached) */
	unsigned char identifier[6];
	char name[P2P_LISTING_NAME_SIZE + 1];
	/* the name as the host sent it (UTF-8; control bytes as spaces), for
	the blocked-names check: name is printable ASCII for the menus' font,
	where a letter outside ASCII is '?', which the check can't see past */
	char name_utf8[P2P_LISTING_NAME_SIZE + 1];
	char map[P2P_LISTING_MAP_SIZE + 1];
	char gametype[P2P_LISTING_GAMETYPE_SIZE + 1];
	unsigned char player_count, maximum_player_count, engine_type;
	/* the game's kind (version 37, read from the listing's stamp: an OpenCE
	gametype's mode in the low seven bits, Hardcore in bit 7, as
	port/linux/game/game_modes.h's game_modes_kind makes it; 0 for a stock
	game or an older host); only a name for the list */
	unsigned char kind;
	/* port (this fork): listed_dedicated, the listing's own dedicated flag
	(ChupathingyCE's 128 or OpenCE's 32, which any host may set: the
	ChupathingyCE menus' "(DEDICATED)"; OpenCE's DEDICATED goes by
	dedicated below, a master server's word) */
	unsigned char open, in_progress, has_teams, listed_dedicated;
	/* joining it failed this run (p2p_lobby_mark_failed) */
	unsigned char failed;
	/* milliseconds, -1 if not known */
	short ping;
	/* its host is being probed for the ping now (a ping known stays), and
	whether Refresh asked for it (until that probe ends) */
	unsigned char probing, refreshing;
	/* it has a password: its invite is sealed with it (p2p_listing_unlock) */
	unsigned char locked;
	unsigned char key_hash[P2P_LISTING_KEY_HASH_SIZE];
	unsigned char signing_key[P2P_LISTING_SIGNING_KEY_SIZE];
	unsigned char sealed_token[P2P_LISTING_SEALED_TOKEN_SIZE];
	/* the network version it was listed under (0: not known) */
	unsigned short version;
	/* a dedicated server's, on a master server's word (its listing's own
	flag, which its host sets, is not taken: a game the brokers alone list
	is shown as the players'); listed by the master servers
	(master_list.c): by how many, its publisher's name and its region
	(empty: none said) */
	unsigned char dedicated;
	unsigned char master;
	unsigned char master_count;
	char publisher[P2P_LISTING_PUBLISHER_SIZE + 1];
	char region[P2P_LISTING_REGION_SIZE + 1];
	/* the network version its host plays (another's cannot be joined) */
	unsigned short network_version;
	/* the stamp's bots (OpenCE's version 46): player_count is then the
	people alone; -1 when the listing does not say (player_count is
	everyone) */
	short bot_count;
	/* the map's format (P2P_MAP_*), from the same stamp */
	unsigned char map_format;
	/* the title its host says in the same stamp (titles.h: 2 or 3), 0 when
	it says none (a Halo 1 game, or the Shadowrun prototype's by its
	engine) */
	unsigned char title;
	/* an OpenCE dedicated server's game, by its flags (OpenCE's 32 without
	ChupathingyCE's 128: delta_compat_opence_server_listing): only a label in
	the lists */
	unsigned char opence_server;
	/* the key ids of the masters that listed it this time the browser was
	open (master_list.c): the masters its server publishes to, of those this
	machine asks */
	unsigned char master_key_ids[P2P_LISTING_MAXIMUM_MASTERS][P2P_LISTING_MASTER_KEY_ID_SIZE];
	unsigned char master_key_id_count;
};
/* joins a public game the server browser found (p2p_join_invite with its
invite), remembering its host: nonzero if it held an invite */
int p2p_join_listing(const struct p2p_listing *listing);
/* whether this machine is in the public game it joined from the server
browser: the tunnel still reaches its host, and no other invite was joined
since */
int p2p_joined_listed_host(void);
/* the key ids of the masters that listed the game being joined, if it was
joined from the server browser (master_key_ids): how many, 0 if not known (an
invite's, a LAN's) */
int p2p_joined_listing_masters(unsigned char (*key_ids)[P2P_LISTING_MASTER_KEY_ID_SIZE], int maximum);
/* a copy of the public games found, each once (p2p_listing_older_copy), in
the order shown (the most players first; then those not failed, the open
ones, by name); returns their count */
int p2p_lobby_games(struct p2p_listing *games, int maximum_count);
/* whether games[index] is a copy p2p_lobby_games leaves out (p2p_copies.c):
a host can sign one game's listing once for every network version, each
with a key and an invite of its own. Listings alike in all but their
version (the name, without case or the spaces around it; the map and
gametype, without case; the engine, players, most players and whether under
way) are one game, kept at its newest version, and of copies of that, the
last heard (heard_times: p2p_now's); two hosts' games of one version stay
apart. The game list's rule too (its one_per_version_set) */
int p2p_listing_older_copy(const struct p2p_listing *games, const unsigned long *heard_times, int count, int index);
/* the games the server browser shows, in its order (its sort, after its
tab and Filters): their hosts are probed in that order, those not shown
last */
void p2p_lobby_shown(const struct p2p_listing *games, int count);
/* the master servers' (port/linux/src/master_list.c, server_master.c): a
fresh signed listing of the game this machine hosts for the internet, as
the brokers get it (0 if it hosts none, or none public); a master's entry's
listing taken into the server browser's games (its signature checked) with
the master's word on it, 1 if it was; and the masters' lists fetched again
(each game's count of them starts over) */
int p2p_lobby_host_listing(unsigned char *bytes, int size);
/* network.public_address as last looked up (p2p.c), "a.b.c.d:port": 0 if it
is unset or cannot be looked up (an IPv6 one, which the tunnel does not use) */
int p2p_public_address(char *text, int size);
int p2p_lobby_take_master_listing(const unsigned char *payload, int size, const char *publisher, const char *region,
	int network_version_shown, int dedicated, const unsigned char *master_key_id);
void p2p_lobby_masters_heard(void);
/* how many hosts list a game of a newer network version, which is not
shown (an old build sees none of the games) */
int p2p_lobby_newer_games(void);
/* p2p_listing_older_copy, for a client that joins versions minimum to
maximum: games of other versions are kept too (the browser marks them, and
joins none), but each as a game of their own side of the window only, and
never beside a copy that is joinable */
int p2p_listing_hidden_copy(const struct p2p_listing *games, const unsigned long *heard_times, int count, int index,
	int minimum, int maximum);
/* a game the browser could not join: kept, marked failed, for this run */
void p2p_lobby_mark_failed(const unsigned char *identifier);
/* whether a signalling broker answers (the player-hosted games' lists come
through them) */
int p2p_lobby_brokers_reached(void);

/* ---- what the server browser shows of the games found, and in what order:
its source (its top-left tab), Filters and the column titles (the menus'
network.browser_* settings). Pure, over a copy of the games (the harness
tests them) */

/* network.browser_source */
enum
{
	P2P_LOBBY_SOURCE_ALL,
	P2P_LOBBY_SOURCE_DEDICATED,
	P2P_LOBBY_SOURCE_PLAYERS,
};
/* network.browser_maps: games on maps this machine lacks shown, not, or
those it could download as it joins */
enum
{
	P2P_LOBBY_MAPS_YES,
	P2P_LOBBY_MAPS_NO,
	P2P_LOBBY_MAPS_DOWNLOADABLE,
};
/* what a game's map is to this machine */
enum
{
	P2P_LOBBY_MAP_INSTALLED,
	P2P_LOBBY_MAP_DOWNLOADABLE,
	P2P_LOBBY_MAP_MISSING,
};
/* network.browser_sort's orders (a column title's), each in its own first
direction: dedicated servers first, then the most players, then by name
(dedicated); the most players (players, the default); by name, map or type
(A to Z); those with a password first */
enum
{
	P2P_LOBBY_SORT_DEDICATED,
	P2P_LOBBY_SORT_PLAYERS,
	P2P_LOBBY_SORT_NAME,
	P2P_LOBBY_SORT_MAP,
	P2P_LOBBY_SORT_TYPE,
	P2P_LOBBY_SORT_LOCKED,
	NUMBER_OF_P2P_LOBBY_SORTS,
};
struct p2p_lobby_choices
{
	int source;
	int show_empty, show_full;
	/* one game engine's only (1 CTF, 2 Slayer, 3 Oddball, 4 King, 5 Race),
	0 any */
	int engine_type;
	int maps;
};
/* the games the choices show, kept at the front in their order; returns
how many. map_state tells what a game's map is to this machine (NULL: every
map installed). A game of another network version is kept: shown, greyed,
not joinable */
int p2p_lobby_filter(struct p2p_listing *games, int count, const struct p2p_lobby_choices *choices,
	int (*map_state)(const char *map));
/* the games in the order's (reverse: the other way), those of another
network version last; equal ones keep their order */
void p2p_lobby_sort(struct p2p_listing *games, int count, int order, int reverse);
/* network.browser_sort's text: an order's name, "-" before it reversed
("-players"); an unknown one is players', and so is "servers" (the name
dedicated's order had while it was the default, which every config.toml
was written with) */
int p2p_lobby_sort_parse(const char *text, int *reverse);
void p2p_lobby_sort_text(int order, int reverse, char *text, int size);

/* the join of an invite (or a listing) under way: its stage, and once it
failed why, as a word ("" while it goes on): "no_answer" (the host never
answered), "no_route" (it answered, and the tunnel never reached it); or
the host's game refused it (p2p_join_refused): "full", "closed", "banned",
"password", "version" or "token" (its invite was replaced). Returns the
stage */
enum
{
	P2P_JOIN_NONE,
	/* asking the brokers for the host */
	P2P_JOIN_ASKING,
	/* the host answered: the tunnel being made (hole punching) */
	P2P_JOIN_ANSWERED,
	/* the tunnel reaches the host: the game's own join follows */
	P2P_JOIN_CONNECTED,
	P2P_JOIN_FAILED,
};
int p2p_join_progress(int *stage, char *reason, int size);
/* the host of the game joined refused it (the game's rejection code:
network_game_protocol.h's _rejection_code_*), the game's client says */
void p2p_join_refused(int rejection_code);
/* a locked game's invite (into its invite), if the password is its own:
FALSE if not; TRUE for a game with none. It takes a few milliseconds */
int p2p_listing_unlock(struct p2p_listing *listing, const char *password);

/* the sizes of a Discord user's id and name as kept (with their end), and
the text kept of either as told: only the characters allowed (digits in an
id; letters, digits, "_", "." and "-" in a name), no longer than that */
enum
{
	P2P_DISCORD_ID_SIZE = 24,
	P2P_DISCORD_NAME_SIZE = 40,
};
void p2p_discord_sanitize(char *destination, int size, const char *source, int name);
/* the Discord user signed in to the client on this machine, as its
READY told (empty if none, or internet play is off) */
void p2p_discord_identity(char *id, int id_size, char *name, int name_size);
/* what the game is doing, for its activity on Discord, and the player's
settings of it (discord_activity.h; port/linux/game/discord_game.c) */
struct discord_activity_game;
struct discord_activity_options;
void p2p_discord_set_game(const struct discord_activity_game *game, const struct discord_activity_options *options);
/* this machine's hardware id, as hex (empty if none), a host told it when
joining (a keyed hash of what the machine is known by: p2p.c); and the hex
kept of one told: lowercase hex digits only, P2P_HARDWARE_ID_BYTES' worth */
enum
{
	P2P_HARDWARE_ID_BYTES = 16,
	P2P_HARDWARE_ID_SIZE = 2 * P2P_HARDWARE_ID_BYTES + 1,
};
void p2p_hardware_id(char *hex, int size);
void p2p_hardware_id_sanitize(char *destination, int size, const char *source);

/* the real address (network byte order) of the internet play peer of this
virtual address (network byte order): where its packets come from; 0 if
it is no peer's. A peer reached over IPv6 has a stand-in in 240.0.0.0/4
(reserved, no machine's) from its /64, the same for every address in it */
unsigned long p2p_peer_endpoint_address(unsigned long virtual_address);
/* the same as text, whole (an IPv4 address, or an IPv6 peer's /64:
"2001:db8:1:2::/64"), for the host's own files; nonzero if it is a peer's */
int p2p_peer_endpoint_text(unsigned long virtual_address, char *text, int size);
/* an IPv6 address or /64 as a person may write it in the host's files
(length bytes of text: "2001:DB8:B:0::/64", "2001:db8:b::1"), as
p2p_peer_endpoint_text writes its /64, into normal; 0 if it is none */
int p2p_address_text_normal(const char *text, int length, char *normal, int size);

/* ---- map sharing between the players of a game (port/linux/game/map_share.c)

The players of an internet game reach its host alone. To share a map they
reach each other too: a host tells a player the key hash of another, which
answers holders of the invite it joined with as its host does (only while
answering), and the player asks it for a session as it asked the host. */

enum
{
	/* the hash of a machine's public key, which reaches it */
	P2P_PLAYER_KEY_HASH_SIZE = 16,
	/* the port each machine takes the others' map sharing connections on:
	its game listens there without hosting */
	P2P_MAP_SHARE_PORT = 5153,
};

/* the identifier (6 bytes) and key hash of the internet play peer of this
virtual address (network byte order): 0 if it is no peer's */
int p2p_peer_key_hash(unsigned long virtual_address, unsigned char *identifier, unsigned char *key_hash);
/* the binding of the internet play tunnel's session with the peer of this
virtual address (network byte order), for a Discord link's pass
(player_link_binding of the session's secret, which both ends share and
nobody else has); 0 if it is no peer's */
int p2p_peer_binding(unsigned long virtual_address, unsigned char *binding);
/* whether this machine, a player of an internet game (not its host),
answers the game's other players: holders of the invite it joined with */
void p2p_set_answering_players(int on);
/* asks for a session with another player of the internet game this
machine joined, whose key has this hash (as the game's host told), if there
is none: nonzero if there is one, or it is asked for (for some seconds, or
until reached; asked again, it is asked for anew) */
int p2p_reach_player(const unsigned char *key_hash);
/* whether the tunnel reaches the machine with this identifier, and the
virtual address (network byte order) the game reaches it at */
int p2p_peer_reached(const unsigned char *identifier, unsigned long *address);
/* this network's NAT gives each destination its own port and no router
forwards the tunnel's: only games behind more lenient NATs can be reached */
int p2p_nat_strict(void);

/* BLAKE2b with a 32-byte digest (Monocypher's): a map's pieces
(map_share.c) */
void p2p_blake2b_256(const void *data, unsigned long size, unsigned char *digest);

#endif
