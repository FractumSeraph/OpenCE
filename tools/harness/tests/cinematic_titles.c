/*
CINEMATIC_TITLES.C (test)

The real cinematic_render (cinematics.c) over a fake scenario with one title, as
some Custom Edition maps show their name for the whole game: drawn in the game,
not over a menu (the screen's overlays are drawn after the players' menus), and
its time going on under one, its box reaching down to its last line's
descenders. test_cinematic_titles.py takes the structures, the slots' count,
the text styles (config.inc) and the code (under_test.inc).
*/

#include <math.h>
#include "harness.h"
#include <wchar.h>

typedef unsigned short word;
typedef unsigned long pixel32;
typedef struct { short y0, x0, y1, x1; } rectangle2d;
typedef struct { real alpha, red, green, blue; } real_argb_color;
#define TAG_STRING_LENGTH 31
#define TICKS_PER_SECOND 30
#define _real_epsilon 0.0001f
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define PIN(n, low, high) ((n) < (low) ? (low) : ((n) > (high) ? (high) : (n)))
#define fast_ftol(value) ((long)(value))

#include "config.inc"

static struct cinematic_global_data globals_data;
static struct cinematic_global_data *cinematic_globals = &globals_data;

/* a menu (any local player's widget) is up or not */
static boolean menu_up;
static boolean ui_widgets_active(void) { return menu_up; }

/* the game's clock: one tick a frame */
static long ticks;
#define game_time_get() (ticks)
#define game_time_get_paused() FALSE
#define game_time_get_elapsed() 1
#define game_in_editor() FALSE

/* the letterbox's camera and bars */
static struct { struct { rectangle2d viewport_bounds; } camera; } render;
static long quads;
static void draw_quad(rectangle2d const *bounds, pixel32 color) { quads++; }

/* the HUD's font and the scenario's one title, its text in the ingame help text */
static struct
{
	struct { struct { long index; } single_player_font; } messaging;
	struct { rectangle2d default_title_bounds; } defaults;
} hud_globals_data = { { { 3 } } }, *hud_globals = &hud_globals_data;
struct tag_block { long count; void *address; };
static struct scenario_cutscene_title titles[1];
static struct
{
	struct tag_block cutscene_chapter_titles;
	struct { long index; } ingame_help_text;
} scenario = { { 1, titles }, { 7 } };
#define global_scenario_get() (&scenario)
#define TAG_BLOCK_GET_ELEMENT(block, element, type) (&((type *)(block)->address)[(element)])
struct string_list { struct { long count; } strings; };
static struct string_list help_text = { { 1 } };
#define unicode_string_list_definition_get(tag_index) (&help_text)
static wchar_t const *title_text;
#define unicode_string_list_get_string(tag_index, string_index) (title_text)

/* the text drawn: recorded */
static long draws;
static real drawn_alpha;
static pixel32 shadow, drawn_shadow;
static void pixel32_to_real_argb_color(pixel32 pixel, real_argb_color *color)
{
	color->alpha = (real)((pixel >> 24) & 0xFF) / 255.0f;
	color->red = (real)((pixel >> 16) & 0xFF) / 255.0f;
	color->green = (real)((pixel >> 8) & 0xFF) / 255.0f;
	color->blue = (real)(pixel & 0xFF) / 255.0f;
}
static void draw_string_set_draw_mode(long font_index, short style, short justification, unsigned long flags,
	real_argb_color const *color)
{
	drawn_alpha = color->alpha;
}
static void rasterizer_text_set_shadow_color(pixel32 color) { shadow = color; }
static short screen_width = 640;
static boolean mcc_loaded;
#define SHORT_MAX 32767
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
static short halo_screen_width(void) { return screen_width; }
static boolean mcc_cache_tags_loaded(void) { return mcc_loaded; }
static rectangle2d drawn_bounds;
/* the title's text, as tall as text_height from the top of its bounds */
static short text_height;
static void draw_unicode_string_compute_bounds(rectangle2d const *bounds, wchar_t const *string,
	rectangle2d *text_bounds, rectangle2d *cursor_bounds)
{
	*text_bounds = *bounds;
	text_bounds->y1 = (short)(bounds->y0 + text_height);
	*cursor_bounds = *text_bounds;
}
static wchar_t const *drawn_string;
/* the fonts (font_group.h's heights and style fonts): the HUD's (3) has no
descenders but in the descenders case */
static struct font_header
{
	short ascending_height;
	short descending_height;
	short leading_height;
	struct { long index; } style_fonts[NUMBER_OF_TEXT_STYLES];
} fonts[8];
static struct font_header *font_definition_get(long font_index)
{
	CHECK(font_index >= 0 && font_index < (long)NUMBEROF(fonts), "font %ld read", font_index);
	return &fonts[font_index];
}
#define rasterizer_draw_unicode_string(bounds, style, color, flags, string) (draws++, drawn_shadow = shadow, drawn_bounds = *(bounds), drawn_string = (string))

/* (no Stubbs title pictures: the titles here are text) */
static long cinematic_title_picture(struct scenario_cutscene_title const *title) { (void)title; return NONE; }
static void cinematic_title_picture_draw(long bitmap_group_index, real fade_amount)
{
	(void)bitmap_group_index;
	(void)fade_amount;
}

#include "under_test.inc"

/* the title in its slot, at its start: up for up_time ticks, then fading out for fade_out_time */
static void queue_title(real up_time, real fade_out_time)
{
	short slot;

	for (slot = 0; slot < MAXIMUM_QUEUED_CINEMATIC_TITLES; slot++)
	{
		globals_data.queued_titles[slot].title_index = NONE;
		globals_data.queued_titles[slot].time = NONE;
	}
	globals_data.queued_titles[0].title_index = 0;
	globals_data.queued_titles[0].time = 0;
	titles[0].bounds.x0 = 400;
	titles[0].bounds.x1 = 640;
	titles[0].bounds.y0 = 440;
	titles[0].bounds.y1 = 480;
	titles[0].foreground_color = 0xFF80C0FF;
	titles[0].shadow_color = 0xFF000000;
	titles[0].fade_in_time = 0.0f;
	titles[0].up_time = up_time;
	titles[0].fade_out_time = fade_out_time;
}

/* one frame: the draws it made */
static long frame(void)
{
	draws = 0;
	ticks++;
	cinematic_render();
	return draws;
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct cinematic_title const *slot = &globals_data.queued_titles[0];
	long index;
	long style;

	for (index = 0; index < (long)NUMBEROF(fonts); index++)
	{
		for (style = 0; style < NUMBER_OF_TEXT_STYLES; style++)
			fonts[index].style_fonts[style].index = NONE;
	}

	CASE("mcc-title-bounds")
	{
		rectangle2d original, legacy_bounds;
		queue_title(1000000.0f, 1.0f);
		titles[0].bounds.x0 = 240;
		titles[0].bounds.x1 = 400;
		titles[0].justification = 2;
		original = titles[0].bounds;
		/* Xbox and CE keep the exact authored clipping rectangle. */
		frame();
		CHECK(drawn_bounds.x0 == 240 && drawn_bounds.x1 == 400, "legacy bounds changed");
		mcc_loaded = TRUE;
		frame();
		CHECK(drawn_bounds.x0 == 0 && drawn_bounds.x1 == 640, "MCC title still clipped");
		CHECK(drawn_bounds.y0 == original.y0 && drawn_bounds.y1 == original.y1, "vertical bounds changed");
		CHECK(!memcmp(&original, &titles[0].bounds, sizeof(original)), "authored tag changed");
		screen_width = 854;
		frame();
		CHECK(drawn_bounds.x0 == 0 && drawn_bounds.x1 == 854, "widescreen center moved");
		/* port: a wrapping title keeps this build's own widescreen bounds
		(cinematic_title_edge_shift), as a map that is not MCC's draws it */
		titles[0].text_flags = 1;
		mcc_loaded = FALSE;
		frame();
		legacy_bounds = drawn_bounds;
		mcc_loaded = TRUE;
		frame();
		CHECK(drawn_bounds.x0 == legacy_bounds.x0 && drawn_bounds.x1 == legacy_bounds.x1, "wrapping bounds changed");
		titles[0].text_flags = 0;
		mcc_loaded = FALSE;
		frame();
		CHECK(drawn_bounds.x0 == legacy_bounds.x0 && drawn_bounds.x1 == legacy_bounds.x1, "MCC bounds leaked after unload");
		return 0;
	}
	/* an MCC title's line breaks as MCC counts them (mcc_hud_title_text,
	ChupathingyCE's): a run of breaks,
	"\r\n\r\n" or "|n", one line; any other map's text as it is, and the
	title drawn from it */
	CASE("mcc-title-text")
	{
		wchar_t const *text;

		mcc_loaded = FALSE;
		title_text = L"one\r\n\r\ntwo";
		CHECK(mcc_hud_title_text(title_text) == title_text, "a title that is not MCC's changed");
		mcc_loaded = TRUE;
		text = mcc_hud_title_text(title_text);
		CHECK(!wcscmp(text, L"one\rtwo"), "\"one\\r\\n\\r\\ntwo\" read as %ls", text);
		text = mcc_hud_title_text(L"a|n|nb\n c");
		CHECK(!wcscmp(text, L"a\rb\r c"), "\"a|n|nb\\n c\" read as %ls", text);
		text = mcc_hud_title_text(L"plain");
		CHECK(!wcscmp(text, L"plain"), "a title with no breaks read as %ls", text);
		CHECK(mcc_hud_title_text(NULL) == NULL, "no text");
		queue_title(10.0f, 0.0f);
		frame();
		CHECK(drawn_string && !wcscmp(drawn_string, L"one\rtwo"), "the title drawn from its text as it is");
		return 0;
	}
	/* an MCC title whose text ends past the screen's bottom (480) moves up by
	what is past it, and no further than the top; any other stays */
	CASE("mcc-title-fit")
	{
		short y0, height;

		title_text = L"plain";
		text_height = 40;
		mcc_loaded = TRUE;
		queue_title(10.0f, 0.0f);
		titles[0].bounds.y0 = 400;
		titles[0].bounds.y1 = 440;
		frame();
		y0 = drawn_bounds.y0;
		height = (short)(drawn_bounds.y1 - drawn_bounds.y0);
		CHECK(y0 == 400, "a title that fits was drawn at %d", y0);
		text_height = 130;
		frame();
		CHECK(drawn_bounds.y0 == 350 && drawn_bounds.y1 == 350 + height, "a title 50 past the bottom was drawn from %d to %d",
			drawn_bounds.y0, drawn_bounds.y1);
		text_height = 1000;
		frame();
		CHECK(drawn_bounds.y0 == 0, "a title taller than the screen was drawn at %d", drawn_bounds.y0);
		mcc_loaded = FALSE;
		text_height = 130;
		frame();
		CHECK(drawn_bounds.y0 == 400, "a title that is not MCC's moved to %d", drawn_bounds.y0);
		return 0;
	}
	CASE("mcc-title-anchors")
	{
		rectangle2d bounds = { 160, 100, 500, 261 };
		mcc_loaded = TRUE;
		mcc_hud_title_bounds(&bounds, 2, 0);
		CHECK(bounds.x0 == 0 && bounds.x1 == 361, "odd-width center moved");
		bounds.x0 = 240; bounds.x1 = 400;
		mcc_hud_title_bounds(&bounds, 0, 0);
		CHECK(bounds.x0 == 240 && bounds.x1 == 640, "left anchor moved");
		bounds.x0 = 240; bounds.x1 = 400;
		mcc_hud_title_bounds(&bounds, 1, 0);
		CHECK(bounds.x0 == 0 && bounds.x1 == 400, "right anchor moved");
		bounds.x0 = -10; bounds.x1 = 400;
		mcc_hud_title_bounds(&bounds, 2, 0);
		CHECK(bounds.x0 == -10 && bounds.x1 == 400, "offscreen bounds changed");
		bounds.x0 = 400; bounds.x1 = 240;
		mcc_hud_title_bounds(&bounds, 2, 0);
		CHECK(bounds.x0 == 400 && bounds.x1 == 240, "inverted bounds changed");
		return 0;
	}
	/* a title for the whole game, no menu: drawn each frame, opaque */
	CASE("drawn-in-the-game")
	{
		queue_title(1000000.0f, 1.0f);
		for (index = 0; index < 3; index++)
			CHECK(frame() == 1, "the title was drawn %ld times in frame %ld", draws, index);
		CHECK(drawn_alpha > 0.99f, "the title was drawn with alpha %f", drawn_alpha);
		CHECK(drawn_shadow >> 24 == 0xFF, "the title's shadow was drawn with alpha %lu", drawn_shadow >> 24);
		CHECK(quads == 0, "%ld letterbox bars drawn without a letterbox", quads);
		return 0;
	}
	/* a menu up: the title is not drawn over it, and is again once it is gone */
	CASE("not-over-a-menu")
	{
		queue_title(1000000.0f, 1.0f);
		menu_up = TRUE;
		for (index = 0; index < 3; index++)
			CHECK(frame() == 0, "the title was drawn over a menu in frame %ld", index);
		menu_up = FALSE;
		CHECK(frame() == 1, "the title was not drawn after the menu was gone");
		return 0;
	}
	/* a menu up: the title's time goes on, so it ends when it would have */
	CASE("time-goes-on-under-a-menu")
	{
		queue_title(5.0f, 5.0f);
		menu_up = TRUE;
		for (index = 0; index < 3; index++)
			frame();
		CHECK(slot->time == 3, "the title's time is %d after 3 frames under a menu", slot->time);
		for (index = 0; index < 7; index++)
			frame();
		CHECK(slot->title_index == NONE, "the title's slot is still taken after its 10 ticks under a menu");
		menu_up = FALSE;
		CHECK(frame() == 0, "an ended title was drawn after the menu was gone");
		return 0;
	}
	/* draw_string cuts the text at its box's bottom: the box reaches down
	to the descenders of the last line that starts in it, no further (b40's
	chapter titles: 19 rows, the HUD's font 17 above the baseline and 4
	below), and is never made shorter */
	CASE("descenders")
	{
		fonts[3].ascending_height = 17;
		fonts[3].descending_height = 4;
		queue_title(1000000.0f, 1.0f);
		titles[0].bounds.y1 = 440 + 19;
		frame();
		CHECK(drawn_bounds.y0 == 440 && drawn_bounds.y1 == 440 + 21, "one line's box drawn to %d, not %d",
			drawn_bounds.y1, 440 + 21);
		CHECK(titles[0].bounds.y1 == 440 + 19, "the tag's bounds changed");
		/* (two lines of 21 rows start in 40: the second's descenders, not a
		third line's room) */
		titles[0].bounds.y1 = 480;
		frame();
		CHECK(drawn_bounds.y1 == 440 + 17 + 21 + 4, "two lines' box drawn to %d, not %d", drawn_bounds.y1,
			440 + 17 + 21 + 4);
		titles[0].bounds.y1 = 470;
		frame();
		CHECK(drawn_bounds.y1 == 470, "a box already below the descenders drawn to %d", drawn_bounds.y1);
		/* (a bold title's font: its own heights, 10 and 6 with 2 between
		lines; the plain font's first line would not start in 12 rows) */
		fonts[3].style_fonts[0].index = 5;
		fonts[5].ascending_height = 10;
		fonts[5].descending_height = 6;
		fonts[5].leading_height = 2;
		titles[0].style = 1;
		titles[0].bounds.y1 = 440 + 12;
		frame();
		CHECK(drawn_bounds.y1 == 440 + 16, "a bold title's box drawn to %d, not %d", drawn_bounds.y1, 440 + 16);
		/* (a font without descenders: the box as it is) */
		titles[0].style = 0;
		fonts[3].descending_height = 0;
		titles[0].bounds.y1 = 440 + 19;
		frame();
		CHECK(drawn_bounds.y1 == 440 + 19, "a box without descenders drawn to %d", drawn_bounds.y1);
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
