/*
LATENCY_METER.C

The latency meter of a network game (display.latency_meter, off by
default): this machine's round trip to the host, "Ping 45 ms" with four
bars, green below 80 ms, yellow below 150, red from 150, at the screen's top
right under the shields while a game is played (the frame rate counter is at
the bottom right, a map's download at the top). With the meter on, the
scoreboard's pings are drawn in the same colours, and where this machine
times a player's round trip itself (the host: every client's; a client: its
own players'), the scoreboard shows that, so it agrees with the meter; the
others are the host's measure in ticks, which every machine is sent
(game_engine.c).

What it shows is the distributed netcode's own round trip (NETCODE.md),
timed in milliseconds rather than ticks (network_distributed.c): nothing is
sent for it, so it is the same over system link, internet play's tunnel
and a browser's WebRTC data channel.

- A client: its players' input names the host's latest tick it had, and the
  host's state of its player names the client's tick the host has it at
  (its own prediction come back; driving, its vehicle's). The time since
  this machine sent that tick is the round trip: the network both ways, and
  each machine's wait for its next tick to send what it had (up to a tick,
  33 ms, each; on a LAN 15 to 35 ms in all). A client that has heard nothing
  from the host for two seconds shows "Connection problem", pulsing,
  instead.
- The host: its clients' round trips, timed the same way by when it sent
  the tick each client's input names. It shows "Max ping", its slowest
  client's (one silent for a while, as long as it has been); alone,
  nothing.

Never shown in the menus, a game over, a co-op cutscene (but a connection
problem), or a game the host plays alone.

display.net_info (off by default) adds the network info overlay under it,
the facts Halo 2 kept as debug text tokens and never drew (net_info_rules.h):
the share of the host's ticks that never came ("Loss", a client's), this
machine's game traffic up and down in kbit/s, and its NAT's kind as Xbox Live
named them (Open, Moderate, Strict) from what internet play learned. All of
it is measured here; nothing is sent for it. A build without the game list
(a console's) shows the ping and the loss.
With it on, the meter is shown too (ChupathingyCE's).
*/

#include "cseries.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "interface/interface.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "network_distributed.h"
#include "latency_meter.h"
#include "net_info_rules.h"
#ifdef HALO_GAME_BROWSER
#include "../src/p2p.h"
#endif

#include <stdio.h>

/* ---------- constants */

enum
{
	/* the colours' bounds (milliseconds): green below the first, yellow
	below the second, red from it; four bars below the first, three below
	the second, two below the third, one */
	LATENCY_GOOD_MILLISECONDS = 80,
	LATENCY_FAIR_MILLISECONDS = 150,
	LATENCY_POOR_MILLISECONDS = 250,
	LATENCY_BARS = 4,
	/* the longest shown */
	LATENCY_MAXIMUM_MILLISECONDS = 9999,
	/* the meter's right edge from the screen's, its bars' width and gap,
	and the gap between the bars and the text (the HUD's 480 lines) */
	LATENCY_RIGHT_MARGIN = 12,
	LATENCY_BAR_WIDTH = 4,
	LATENCY_BAR_GAP = 1,
	LATENCY_TEXT_GAP = 4,
	/* the network info's lines under the meter, and how often its numbers
	are taken (a window of this long) */
	NET_INFO_LINES = 3,
	NET_INFO_WINDOW_MILLISECONDS = 2000,
	/* draw_string.c's right-justified text (its enum is its own) */
	_latency_text_right = 1,
};

/* its top: this share of the screen's height down, clear of the shields
and health at the top right */
#define LATENCY_TOP_FRACTION 0.15f

/* ---------- prototypes */

/* port_config.c's, cseries_windows.c's, cinematics.c's */
int config_boolean(const char *name);
unsigned long config_changes(void);
unsigned long system_milliseconds(void);
void draw_quad(rectangle2d *rectangle, pixel32 color);
#ifdef HALO_GAME_BROWSER
/* xnet.c's: the game's datagrams and stream bytes each way */
void xnet_datagram_counts(unsigned long *sent, unsigned long *sent_bytes, unsigned long *received,
	unsigned long *received_bytes);
void xnet_stream_counts(unsigned long *writes, unsigned long *written_bytes, unsigned long *reads,
	unsigned long *read_bytes);
#endif

/* ---------- globals */

/* the network info's window: the host's ticks heard in it, the bytes when
it began, and the last whole window's numbers (NONE: none yet) */
static struct
{
	unsigned long started;
	struct net_info_ticks ticks;
	unsigned long up_bytes;
	unsigned long down_bytes;
	long loss;
	long up_kbits;
	long down_kbits;
} net_info;

/* ---------- private code */

static pixel32 latency_pixel(
	real_argb_color const *color)
{
	return ((pixel32)(PIN(color->alpha, 0.0f, 1.0f) * 255.0f + 0.5f) << 24) |
		((pixel32)(PIN(color->red, 0.0f, 1.0f) * 255.0f + 0.5f) << 16) |
		((pixel32)(PIN(color->green, 0.0f, 1.0f) * 255.0f + 0.5f) << 8) |
		(pixel32)(PIN(color->blue, 0.0f, 1.0f) * 255.0f + 0.5f);
}

static boolean net_info_enabled(
	void)
{
	static unsigned long changes_seen;
	static boolean enabled;
	static boolean read;
	unsigned long changes = config_changes();

	if (!read || changes != changes_seen)
	{
		enabled = config_boolean("display.net_info") ? TRUE : FALSE;
		changes_seen = changes;
		read = TRUE;
	}
	return enabled;
}

/* the game's bytes so far each way (0 without the game list's sockets) */
static void net_info_bytes(
	unsigned long *up,
	unsigned long *down)
{
	*up = *down = 0;
#ifdef HALO_GAME_BROWSER
	{
		unsigned long datagrams[4], streams[4];

		xnet_datagram_counts(&datagrams[0], &datagrams[1], &datagrams[2], &datagrams[3]);
		xnet_stream_counts(&streams[0], &streams[1], &streams[2], &streams[3]);
		*up = datagrams[1] + streams[1];
		*down = datagrams[3] + streams[3];
	}
#endif
}

static void net_info_start(
	unsigned long now)
{
	net_info.started = now;
	net_info_ticks_reset(&net_info.ticks);
	net_info_bytes(&net_info.up_bytes, &net_info.down_bytes);
}

/* the window's numbers, once it has run its time */
static void net_info_update(
	void)
{
	unsigned long now = system_milliseconds();
	unsigned long elapsed = now - net_info.started;
	unsigned long up, down;
	long newest = net_info.ticks.newest;

	if (!net_info.started)
	{
		net_info.loss = net_info.up_kbits = net_info.down_kbits = NONE;
		net_info_start(now);
		return;
	}
	if (elapsed < NET_INFO_WINDOW_MILLISECONDS)
		return;
	net_info_bytes(&up, &down);
	net_info.loss = net_info_loss_percent(net_info.ticks.heard, net_info.ticks.skipped);
	if (net_info.loss < 0)
		net_info.loss = NONE;
#ifdef HALO_GAME_BROWSER
	net_info.up_kbits = net_info_kbits(up - net_info.up_bytes, elapsed);
	net_info.down_kbits = net_info_kbits(down - net_info.down_bytes, elapsed);
#endif
	net_info_start(now);
	/* (the next window's first tick is told against this one's last) */
	net_info.ticks.newest = newest;
}

/* the NAT's word, "--" when internet play is off or still looking */
static char const *net_info_nat_text(
	void)
{
#ifdef HALO_GAME_BROWSER
	struct p2p_reach reach;

	if (p2p_hosting_reach(&reach))
		return net_info_nat_word(net_info_nat(reach.upnp == P2P_UPNP_FORWARDED, reach.strict, reach.settled,
			reach.stun_answers));
#endif
	return net_info_nat_word(NET_INFO_NAT_UNKNOWN);
}

/* whether a network game is being played */
static boolean latency_game_shown(
	void)
{
	short connection = game_connection();

	return (connection == _game_connection_network_client || connection == _game_connection_network_server) &&
		game_in_progress() && game_engine_in_play();
}

/* ... and over the screen: not over a co-op cutscene (but a connection
problem) */
static boolean latency_meter_drawn(
	void)
{
	/* (the settings first: off, nothing else is asked each frame) */
	return (latency_meter_enabled() || net_info_enabled()) && latency_game_shown() && (!cinematic_in_progress() || distributed_connection_problem());
}

/* ---------- public code */

boolean latency_meter_enabled(
	void)
{
	static unsigned long changes = (unsigned long)-1;
	static boolean enabled = FALSE;

	if (changes != config_changes())
	{
		changes = config_changes();
		enabled = config_boolean("display.latency_meter") != 0;
	}
	return enabled;
}

boolean latency_meter_shown(
	void)
{
	return latency_meter_enabled() && latency_game_shown();
}

short latency_meter_color(
	long milliseconds,
	real_argb_color *color)
{
	short bars;

	color->alpha = 1.0f;
	if (milliseconds < LATENCY_GOOD_MILLISECONDS)
	{
		bars = 4;
		color->red = 0.35f;
		color->green = 1.0f;
		color->blue = 0.35f;
	}
	else if (milliseconds < LATENCY_FAIR_MILLISECONDS)
	{
		bars = 3;
		color->red = 1.0f;
		color->green = 0.85f;
		color->blue = 0.25f;
	}
	else
	{
		bars = milliseconds < LATENCY_POOR_MILLISECONDS ? 2 : 1;
		color->red = 1.0f;
		color->green = 0.3f;
		color->blue = 0.3f;
	}
	return bars;
}

long latency_meter_player_ping(
	short player_index)
{
	long ping = latency_meter_shown() ? distributed_player_measured_ping(player_index) : NONE;

	return ping != NONE ? ping : distributed_player_ping(player_index);
}

void latency_meter_host_tick(
	long game_time)
{
	if (net_info.started)
		net_info_tick_heard(&net_info.ticks, game_time);
}

void latency_meter_draw(
	void)
{
	long font_index;
	struct font_header *font;
	short line_height;
	short bar_height;
	short top;
	short right;
	short bars = 0;
	short index;
	long ping;
	boolean ping_row = TRUE;
	boolean info = net_info_enabled();
	char text[48];
	real_argb_color color;
	rectangle2d bounds;

	if (!latency_meter_drawn())
	{
		if (!info || !latency_game_shown())
			net_info.started = 0;
		return;
	}
	if (info)
		net_info_update();
	else
		net_info.started = 0;
	font_index = interface_get_tag_index(_interface_font_terminal);
	if (font_index == NONE)
		return;
	font = font_definition_get(font_index);
	line_height = (short)(font->ascending_height + font->descending_height + font->leading_height);
	if (line_height <= 0)
		return;
	if (game_connection() == _game_connection_network_server)
	{
		/* (the host: its slowest client's; alone, nothing) */
		ping = distributed_slowest_client_ping();
		if (ping == NONE)
		{
			/* (alone: no ping to show, only the network info) */
			if (!info)
				return;
			ping_row = FALSE;
		}
		else
		{
			bars = latency_meter_color(ping, &color);
			snprintf(text, sizeof(text), "Max ping %ld ms", MIN(ping, (long)LATENCY_MAXIMUM_MILLISECONDS));
		}
	}
	else if (distributed_connection_problem())
	{
		/* (pulsing, the bars empty) */
		color.alpha = system_milliseconds() % 1000 < 500 ? 1.0f : 0.45f;
		color.red = 1.0f;
		color.green = 0.3f;
		color.blue = 0.3f;
		snprintf(text, sizeof(text), "Connection problem");
	}
	else
	{
		ping = distributed_own_ping();
		if (ping == NONE)
		{
			color.alpha = 1.0f;
			color.red = color.green = color.blue = 0.6f;
			snprintf(text, sizeof(text), "Ping -- ms");
		}
		else
		{
			bars = latency_meter_color(ping, &color);
			snprintf(text, sizeof(text), "Ping %ld ms", MIN(ping, (long)LATENCY_MAXIMUM_MILLISECONDS));
		}
	}

	bounds = render.camera.window_bounds;
	offset_rectangle2d(&bounds, (short)-render.camera.viewport_bounds.x0, (short)-render.camera.viewport_bounds.y0);
	top = (short)(bounds.y0 + (bounds.y1 - bounds.y0) * LATENCY_TOP_FRACTION);
	right = (short)(bounds.x1 - LATENCY_RIGHT_MARGIN);
	if (ping_row)
	{
		rectangle2d text_bounds = bounds;

		/* the bars, rising left to right, as many lit as earned */
		bar_height = (short)MAX(line_height - 4, 4);
		for (index = 0; index < LATENCY_BARS; index++)
		{
			rectangle2d bar;
			real_argb_color bar_color = color;
			short height = (short)(bar_height * (index + 1) / LATENCY_BARS);

			if (index >= bars)
			{
				bar_color.red = bar_color.green = bar_color.blue = 0.25f;
				bar_color.alpha = 0.6f * color.alpha;
			}
			bar.x0 = (short)(right - (LATENCY_BARS - index) * (LATENCY_BAR_WIDTH + LATENCY_BAR_GAP) + LATENCY_BAR_GAP);
			bar.x1 = (short)(bar.x0 + LATENCY_BAR_WIDTH);
			bar.y1 = (short)(top + line_height - 2);
			bar.y0 = (short)(bar.y1 - height);
			draw_quad(&bar, latency_pixel(&bar_color));
		}
		/* the text, right-justified to their left */
		text_bounds.x1 = (short)(right - LATENCY_BARS * (LATENCY_BAR_WIDTH + LATENCY_BAR_GAP) - LATENCY_TEXT_GAP);
		text_bounds.y0 = top;
		text_bounds.y1 = (short)(top + line_height);
		draw_string_set_draw_mode(font_index, NONE, _latency_text_right, 0, &color);
		rasterizer_draw_string(&text_bounds, NULL, NULL, 0, text);
		top = (short)(top + line_height);
	}
	/* the network info's lines under it, right-justified to the bars' edge */
	if (info)
	{
		real_argb_color info_color;
		short line;

		info_color.alpha = 1.0f;
		info_color.red = info_color.green = info_color.blue = 0.85f;
		draw_string_set_draw_mode(font_index, NONE, _latency_text_right, 0, &info_color);
		for (line = 0; line < NET_INFO_LINES; line++)
		{
			rectangle2d line_bounds = bounds;

			switch (line)
			{
			case 0:
				/* (a client's: the host's ticks it heard) */
				if (game_connection() != _game_connection_network_client)
					continue;
				if (net_info.loss == NONE)
					snprintf(text, sizeof(text), "Loss --");
				else
					snprintf(text, sizeof(text), "Loss %ld%%", net_info.loss);
				break;
			case 1:
				if (net_info.up_kbits == NONE || net_info.down_kbits == NONE)
					snprintf(text, sizeof(text), "Up -- Down --");
				else
					snprintf(text, sizeof(text), "Up %ld Down %ld kbps", MIN(net_info.up_kbits, 99999L),
						MIN(net_info.down_kbits, 99999L));
				break;
			default:
				snprintf(text, sizeof(text), "NAT %s", net_info_nat_text());
				break;
			}
			line_bounds.x1 = right;
			line_bounds.y0 = top;
			line_bounds.y1 = (short)(top + line_height);
			rasterizer_draw_string(&line_bounds, NULL, NULL, 0, text);
			top = (short)(top + line_height);
		}
	}
}
