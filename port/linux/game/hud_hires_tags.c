/*
HUD_HIRES_TAGS.C

The bitmaps the high-res HUD's textures stand for (port/linux/src/hud_hires.c),
found in each map's tags as it loads (scenario_tags_load): every map holds
its own copy of the HUD's bitmap groups.

An MCC map's bitmaps are its own converted copies, which the texture cache
never sees (mcc_texture_bridge.c draws them): its stock HUD sheets are found
as its tags load (hud_hires_mcc_tags_loaded), each by its tag's name, its
size and the checksum of its first mip level as the map stores it, so that
a map maker's own art keeps its look whatever its tag is named; and the MCC
texture bridge asks hud_hires_mcc_asset which texture stands for one.

A bitmap's pixels are loaded into the texture cache's memory at its
base_address (xbox_texture_cache.c), which it keeps until its cache block is
reused (when cache_block_index and base_address are cleared). The texture
cache of the platform layer uploads the pixels at an address whenever they
are written there, and asks hud_hires_asset_at which bitmap they are: a block
reused for another bitmap, or a map unloaded, is a write, which asks again.

A texture drawn for only some of a bitmap's sprites (hud_msg_icons_sm's
buttons) does not stand for its bitmap: the game draws those sprites from a
placeholder (hud_hires_sprite_bitmap), a bitmap of the same size and format,
so the same coordinates, made when first needed and deleted with the map;
the texture cache draws the texture for it (hud_hires_placeholder_texture).
When the texture cannot be drawn, the sprites are drawn from their bitmap.
*/

#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_group_lookup.h"
#include "bitmaps/bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_files.h"
#include "cache/cache_files.h"
#include "interface/unit_hud_interface_definition.h"
#include "scenario/scenario_definitions.h"
#include "../src/hud_hires.h"
#include "../src/mcc_texture_bridge.h"
#include "mcc_cache.h"
#include "content_bitmap_format.h"

#include <string.h>

/* hud_hires.c's */
void hud_hires_register_placeholder(long asset, unsigned long const *texture);
unsigned long hud_hires_asset_sprites(long asset);
int hud_hires_sprites_drawable(long asset, unsigned long address, unsigned long level0_size);
#include "game/players.h"
#include "game/game.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "rasterizer/rasterizer.h"
#include "text/draw_string.h"
#include "hud_button_layout.h"
#include "hud_hires_crosshairs.h"
#include "controller_glyphs.h"
#include "keyboard_glyphs.h"
#include "scenario/scenario_definitions.h"
#include "cache/texture_cache.h"
/* (HALO_ANDROID_CE_TEXTURES: the 32-bit Android guest's Custom Edition
textures, android_ce_texture_cache.c) */
#include "android_ce_texture_cache.h"

static boolean hud_hires_bitmap_resident(struct bitmap_data const *bitmap)
{
#ifdef HALO_ANDROID_CE_TEXTURES
	/* CE heap pixels have no Xbox LRU block. Query without touching their age. */
	if (android_ce_texture_resident(bitmap))
		return TRUE;
#endif
	return bitmap->cache_block_index != NONE;
}

/* the platform layer's (port/linux/src) */
void platform_log(char const *format, ...);
unsigned long config_changes(void);
int config_boolean(char const *name);
char const *config_string(char const *name);
long hud_hires_asset_count(void);
char const *hud_hires_asset_tag(long asset);
long hud_hires_asset_bitmap(long asset);
long hud_hires_asset_fits(long asset, long width, long height);
int hud_hires_asset_ce_only(long asset);
long hud_hires_ce_stock_count_get(void);
long hud_hires_ce_stock_find(char const *tag, long bitmap);
char const *hud_hires_ce_stock_tag(long index);
long hud_hires_ce_stock_bitmap(long index);
int hud_hires_ce_stock_matches(long index, unsigned long address, long width, long height, unsigned long size);
/* (cache_files.c: whether a Custom Edition map's tags are loaded, as
OpenCE's custom_edition_cache_tags_loaded) */
boolean cache_file_tags_are_ce(void);

long hud_hires_asset_alternate(long asset);
void hud_hires_map_loaded(const long *assets, long count);
void hud_hires_map_unloaded(void);
int hud_hires_asset_custom_edition(long asset);
#ifdef HALO_CUSTOM_EDITION
/* (ce_resources.c: the resource map a tag's pixels are read from, NULL for
the map itself: a Custom Edition map's stock tags are its resource maps';
an offset no bitmap of the map's own has, -1: the tag's) */
void *ce_resources_file_for_tag(long tag_index, long offset);
#endif

void hud_hires_tags_loaded(long scenario_index);
void hud_hires_tags_unloaded(void);
long hud_hires_asset_at(unsigned long address, long width, long height);
struct bitmap_data const *hud_hires_sprite_bitmap(struct bitmap_data const *bitmap, short sequence_index);

/* ---------- constants */

enum
{
	MAXIMUM_HIRES_BITMAPS = 128,
	MAXIMUM_HIRES_SPRITE_BITMAPS = 8,
};

/* ---------- globals */

static struct
{
	struct bitmap_data *bitmap;
	long asset;
	/* A compatible CE resource sheet: checked against CE's pixel signature
	in the platform layer, rather than the Xbox signature. */
	boolean stock_custom_edition;
} hires_bitmaps[MAXIMUM_HIRES_BITMAPS];
static long hires_bitmap_count = 0;

/* Sheets without redraws: retain their original lettering and sprite layout. */
static struct { struct bitmap_data *bitmap; long kind; } upscale_bitmaps[16];
static long upscale_bitmap_count;
static struct { struct bitmap_data *bitmap; long signature; } ce_stock_bitmaps[128];
static long ce_stock_bitmap_count;

/* the bitmaps some of whose sprites have a texture, with their placeholder,
and whether the texture can be drawn for the pixels at checked_address
(checked again when the texture cache loads them elsewhere, or the settings
change) */
static struct
{
	struct bitmap_data *bitmap;
	long asset;
	struct bitmap_data *placeholder;
	boolean placeholder_failed;
	/* (the bitmap's base_address, as its type has it: an Xbox address on
	the 64-bit builds) */
	XPTR(void) checked_address;
	unsigned long checked_at;
	boolean drawable;
} hires_sprite_bitmaps[MAXIMUM_HIRES_SPRITE_BITMAPS];
static long hires_sprite_bitmap_count = 0;

/* Original Xbox controller faces, shared with the menu redraws. */
static struct
{
	struct bitmap_data *bitmap;
	long asset;
	boolean attempted;
} hud_buttons[14];
static short hud_buttons_style;

static void hud_buttons_forget(void)
{
	long index;
	for (index = 0; index < 14; index++)
	{
		if (hud_buttons[index].bitmap)
		{
			hud_hires_register_placeholder(hud_buttons[index].asset, NULL);
			bitmap_delete(hud_buttons[index].bitmap);
		}
	}
	csmemset(hud_buttons, 0, sizeof(hud_buttons));
}

/* ---------- private code */

static void hud_hires_sprite_bitmaps_forget(
	void)
{
	long index;

	for (index = 0; index < hires_sprite_bitmap_count; index++)
	{
		if (hires_sprite_bitmaps[index].placeholder)
		{
			hud_hires_register_placeholder(hires_sprite_bitmaps[index].asset, NULL);
			bitmap_delete(hires_sprite_bitmaps[index].placeholder);
		}
	}
	hires_sprite_bitmap_count = 0;
	hud_buttons_forget();
	controller_glyphs_dispose();
	keyboard_glyphs_dispose();

	return;
}

/* whether the loaded map's bitmap tag is a Custom Edition map's stock one:
in this fork, one read from Custom Edition's resource maps (ce_resources.c),
as OpenCE's custom_edition_cache_stock_tag has it */
static boolean stock_custom_edition_tag(
	long tag_index)
{
#ifdef HALO_CUSTOM_EDITION
	return tag_index != NONE && ce_resources_file_for_tag(tag_index, -1) != NULL;
#else
	(void)tag_index;
	return FALSE;
#endif
}

/* an MCC map's stock sheets, and the textures standing for them */
static struct
{
	struct bitmap_data const *bitmap;
	long asset;
} mcc_bitmaps[MAXIMUM_HIRES_BITMAPS];
static long mcc_bitmap_count = 0;

/* the stock unit HUD's sheets: its panels' backgrounds and their meters,
drawn over each other (a vehicle's health panel's outlined wrench over its
meter's filled one), so an MCC map has them whole, every one of them the
high-res HUD's or every one the map's own */
static char const *const mcc_unit_sheet_tags[] =
{
	"ui\\hud\\bitmaps\\combined\\hud_unit_backgrounds",
	"ui\\hud\\bitmaps\\combined\\hud_unit_meters",
};

/* whether a tag is one of the unit HUD's sheets (mcc_unit_sheet_tags) */
static int hud_hires_mcc_unit_sheet(
	char const *tag)
{
	long index;

	for (index = 0; tag && index < (long)NUMBEROF(mcc_unit_sheet_tags); index++)
	{
		if (!strcmp(tag, mcc_unit_sheet_tags[index]))
			return 1;
	}
	return 0;
}

/* whether a panel draws one of the unit HUD's sheets with a bitmap of the
map's own: a vehicle's health panel whose background (its name and outlined
wrench) is the map's own bitmap over the stock meter sheet, as Mercury
Rising's Warthog's is. NULL when it doesn't, else the name of the map's own
bitmap */
static char const *hud_hires_mcc_panel_mixed(
	struct metered_panel_definition const *panel)
{
	long background = panel->background.interface_bitmap.index;
	long meter = panel->meter.meter_bitmap.index;
	char const *background_name, *meter_name;
	int background_stock, meter_stock;

	if (background == NONE || meter == NONE)
		return NULL;
	background_name = tag_get_name(background);
	meter_name = tag_get_name(meter);
	background_stock = hud_hires_mcc_unit_sheet(background_name);
	meter_stock = hud_hires_mcc_unit_sheet(meter_name);
	if (background_stock == meter_stock)
		return NULL;

	return background_stock ? meter_name : background_name;
}

/* whether any of the map's unit HUD interfaces has a panel drawn from a
unit HUD sheet and a bitmap of the map's own (hud_hires_mcc_panel_mixed) */
static int hud_hires_mcc_unit_panels_mixed(
	void)
{
	struct tag_iterator iterator;
	long index;

	tag_iterator_new(&iterator, UNIT_HUD_INTERFACE_DEFINITION_TAG);
	while ((index = tag_iterator_next(&iterator)) != NONE)
	{
		struct unit_hud_interface_definition const *definition = unit_hud_interface_definition_get(index);
		char const *own = hud_hires_mcc_panel_mixed(&definition->shield_meter);
		short meter;

		if (!own)
			own = hud_hires_mcc_panel_mixed(&definition->health_meter);
		for (meter = 0; !own && meter < definition->auxilary_meters.count; meter++)
		{
			own = hud_hires_mcc_panel_mixed(&TAG_BLOCK_GET_ELEMENT(&definition->auxilary_meters, meter,
				struct auxilary_meter_definition)->panel);
		}
		if (own)
		{
			platform_log("high-res hud: %s draws a unit HUD sheet with this MCC map's own %s",
				tag_get_name(index), own);
			return 1;
		}
	}

	return 0;
}

/* whether the embedded texture stands for the MCC map's bitmap of this tag,
index, size and first mip level's checksum (as the map stores it): an MCC
stock sheet's texture, for that sheet alone, as large as it or larger */
static int hud_hires_mcc_match(
	const struct hud_hires_embedded *embedded,
	char const *tag,
	long bitmap,
	long width,
	long height,
	unsigned long crc)
{
	return embedded->mcc && embedded->tag && tag && !strcmp(embedded->tag, tag) && embedded->bitmap == bitmap &&
		width > 0 && height > 0 && embedded->width % width == 0 && embedded->height % height == 0 &&
		embedded->width / width == embedded->height / height &&
		(crc & 0xffffffffUL) == (embedded->crc & 0xffffffffUL);
}

/* an MCC bitmap's texel at x, y as RGBA, as the renderer reads its format
(xbox_textures.c); FALSE for a format or layout not read here: a kept
cell's texels are only ever an uncompressed, swizzled sheet's */
static int mcc_texel(
	struct bitmap_data const *bitmap,
	unsigned char const *pixels,
	unsigned long bytes,
	long x,
	long y,
	unsigned char rgba[4])
{
	unsigned long masks[3], texel;
	long width = bitmap->width, height = bitmap->height;
	int size = bitmap->format == 10 || bitmap->format == 11 ? 4 : bitmap->format == 3 ? 2 :
		bitmap->format >= 0 && bitmap->format <= 2 ? 1 : 0;

	if (!size || (bitmap->flags & 16) || width <= 0 || height <= 0 || (width & (width - 1)) ||
		(height & (height - 1)) || x < 0 || y < 0 || x >= width || y >= height)
	{
		return 0;
	}
	/* (the Xbox's swizzled order: x and y bits interleaved, x first, the
	longer side's leftover bits on top: content_bitmap_format.h) */
	content_swizzle_masks((unsigned long)width, (unsigned long)height, 1, masks);
	texel = (content_swizzle_spread(masks[0], (unsigned long)x) | content_swizzle_spread(masks[1], (unsigned long)y)) *
		size;
	if (texel + size > bytes)
		return 0;
	switch (bitmap->format)
	{
	case 0: /* a8 */
		rgba[0] = rgba[1] = rgba[2] = 255;
		rgba[3] = pixels[texel];
		break;
	case 1: /* y8 */
		rgba[0] = rgba[1] = rgba[2] = pixels[texel];
		rgba[3] = 255;
		break;
	case 2: /* ay8 */
		rgba[0] = rgba[1] = rgba[2] = rgba[3] = pixels[texel];
		break;
	case 3: /* a8y8 */
		rgba[0] = rgba[1] = rgba[2] = pixels[texel];
		rgba[3] = pixels[texel + 1];
		break;
	default: /* x8r8g8b8, a8r8g8b8 */
		rgba[0] = pixels[texel + 2];
		rgba[1] = pixels[texel + 1];
		rgba[2] = pixels[texel];
		rgba[3] = bitmap->format == 10 ? 255 : pixels[texel + 3];
		break;
	}
	return 1;
}

/* ---------- public code */

void hud_hires_tags_loaded(
	long scenario_index)
{
	long asset_count = hud_hires_asset_count();
	long asset;
	long missing = 0;

	hires_bitmap_count = 0;
	hud_hires_sprite_bitmaps_forget();
	upscale_bitmap_count = 0;
	ce_stock_bitmap_count = 0;
	/* (port, this fork: a Custom Edition map's tags, ChupathingyCE's loader's;
	none of its HUD is drawn in high resolution, cache_files.c, so these
	gates stand as OpenCE's for when it is) */
	if (cache_file_tags_are_ce())
	{
		long index;
		for (index = 0; index < hud_hires_ce_stock_count_get() && ce_stock_bitmap_count < NUMBEROF(ce_stock_bitmaps); index++)
		{
			long group = tag_loaded(BITMAP_GROUP_TAG, hud_hires_ce_stock_tag(index));
			struct bitmap_data *bitmap = group == NONE ? NULL :
				bitmap_group_try_and_get_bitmap(group, (short)hud_hires_ce_stock_bitmap(index));
			if (bitmap && stock_custom_edition_tag(group))
			{
				ce_stock_bitmaps[ce_stock_bitmap_count].bitmap = bitmap;
				ce_stock_bitmaps[ce_stock_bitmap_count++].signature = index;
			}
		}
	}
	{
		static struct { char const *tag; short first, last; } const sheets[] = {
			{ "ui\\hud\\bitmaps\\combined\\hud_unit_backgrounds", 8, 12 },
			{ "ui\\hud\\bitmaps\\combined\\hud_reticle_warnings", 0, 0 },
			{ "ui\\hud\\bitmaps\\combined\\hud_msg_icons", 0, 3 },
			{ "ui\\hud\\bitmaps\\hud_msg_icons_sm", 0, 1 }
		};
		long sheet;
		short index;

		for (sheet = 0; sheet < NUMBEROF(sheets); sheet++)
		{
			long group = tag_loaded(BITMAP_GROUP_TAG, sheets[sheet].tag);

			/* CE's custom sheets must not enter the Xbox-only upscaler. */
			if (group == NONE || cache_file_tags_are_ce())
				continue;
			for (index = sheets[sheet].first; index <= sheets[sheet].last; index++)
			{
				struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(group, index);

				if (bitmap && upscale_bitmap_count < NUMBEROF(upscale_bitmaps))
				{
					upscale_bitmaps[upscale_bitmap_count].bitmap = bitmap;
					upscale_bitmaps[upscale_bitmap_count++].kind = sheet == 0 ?
						(index == 9 || index == 10 ? 3 : 2) : 1;
				}
			}
		}
	}
	for (asset = 0; asset < asset_count && hires_bitmap_count < MAXIMUM_HIRES_BITMAPS; asset++)
	{
		long group_index;
		struct bitmap_data *bitmap;

		/* (a title of the cyborg set stands in for its classic one, which
		the map's bitmap is found for: hud_hires.c) */
		if (hud_hires_asset_alternate(asset))
			continue;
		/* (and an MCC sheet's is found for MCC maps alone: below) */
		if (hud_hires_asset_mcc(asset))
			continue;
		group_index = tag_loaded(BITMAP_GROUP_TAG, hud_hires_asset_tag(asset));
		bitmap = group_index == NONE ? NULL :
			bitmap_group_try_and_get_bitmap(group_index, (short)hud_hires_asset_bitmap(asset));

		/* Only the verified compatible resource sheets have CE redraws.
		Embedded custom art keeps its own pixels, even under a stock name. */
		if (cache_file_tags_are_ce() &&
			(!hud_hires_asset_custom_edition(asset) || !stock_custom_edition_tag(group_index)))
			continue;
		if (!cache_file_tags_are_ce() && hud_hires_asset_ce_only(asset))
			continue;

		if (!bitmap)
		{
			/* (the main menu's map has only some of the HUD) */
			missing++;
		}
		else if (!hud_hires_asset_fits(asset, bitmap->width, bitmap->height))
		{
			platform_log("high-res hud: %s bitmap %ld is %dx%d here, which its texture does not fit",
				hud_hires_asset_tag(asset), hud_hires_asset_bitmap(asset), bitmap->width, bitmap->height);
		}
		else if (hud_hires_asset_sprites(asset))
		{
			if (hires_sprite_bitmap_count < MAXIMUM_HIRES_SPRITE_BITMAPS)
			{
				csmemset(&hires_sprite_bitmaps[hires_sprite_bitmap_count], 0, sizeof(hires_sprite_bitmaps[0]));
				hires_sprite_bitmaps[hires_sprite_bitmap_count].bitmap = bitmap;
				hires_sprite_bitmaps[hires_sprite_bitmap_count].asset = asset;
				hires_sprite_bitmap_count++;
			}
		}
		else
		{
			hires_bitmaps[hires_bitmap_count].bitmap = bitmap;
			hires_bitmaps[hires_bitmap_count].asset = asset;
			hires_bitmaps[hires_bitmap_count].stock_custom_edition =
				hud_hires_asset_custom_edition(asset) && stock_custom_edition_tag(group_index);
			hires_bitmap_count++;
		}
	}
	platform_log("high-res hud: %ld of %ld bitmaps in this map, %ld for some of their sprites (%ld not in it)",
		hires_bitmap_count + hires_sprite_bitmap_count, asset_count, hires_sprite_bitmap_count, missing);
	/* (their PNGs decoded now, ahead of the HUD's first frame: not the main
	menu's, which draws no HUD) */
	if (scenario_definition_get(scenario_index)->type != _scenario_type_main_menu)
	{
		long assets[MAXIMUM_HIRES_BITMAPS + MAXIMUM_HIRES_SPRITE_BITMAPS];
		long count = 0;
		long index;

		for (index = 0; index < hires_bitmap_count; index++)
			assets[count++] = hires_bitmaps[index].asset;
		for (index = 0; index < hires_sprite_bitmap_count; index++)
			assets[count++] = hires_sprite_bitmaps[index].asset;
		hud_hires_map_loaded(assets, count);
	}

	return;
}

void hud_hires_tags_unloaded(
	void)
{
	hires_bitmap_count = 0;
	upscale_bitmap_count = 0;
	ce_stock_bitmap_count = 0;
	hud_hires_sprite_bitmaps_forget();
	mcc_bitmap_count = 0;
	hud_hires_map_unloaded();

	return;
}

struct bitmap_data const *hud_hires_sprite_bitmap(
	struct bitmap_data const *bitmap,
	short sequence_index)
{
	long index;

	for (index = 0; index < hires_sprite_bitmap_count; index++)
	{
		struct bitmap_data *sprite_bitmap = hires_sprite_bitmaps[index].bitmap;

		if (sprite_bitmap != bitmap ||
			sequence_index < 0 ||
			sequence_index >= 32 ||
			!(hud_hires_asset_sprites(hires_sprite_bitmaps[index].asset) & (1UL << sequence_index)))
		{
			continue;
		}
		/* (checked on its pixels in the texture cache, once they are loaded) */
		if (!hud_hires_bitmap_resident(sprite_bitmap) || !sprite_bitmap->base_address)
			break;
		if (hires_sprite_bitmaps[index].checked_address != sprite_bitmap->base_address ||
			hires_sprite_bitmaps[index].checked_at != config_changes())
		{
			hires_sprite_bitmaps[index].checked_address = sprite_bitmap->base_address;
			hires_sprite_bitmaps[index].checked_at = config_changes();
			hires_sprite_bitmaps[index].drawable = hud_hires_sprites_drawable(
				hires_sprite_bitmaps[index].asset,
				(unsigned long)sprite_bitmap->base_address,
				(unsigned long)bitmap_mipmap_get_pixel_data_size(sprite_bitmap, 0)) != 0;
		}
		if (hires_sprite_bitmaps[index].drawable &&
			!hires_sprite_bitmaps[index].placeholder &&
			!hires_sprite_bitmaps[index].placeholder_failed)
		{
			struct bitmap_data *placeholder = bitmap_2d_new(
				sprite_bitmap->width,
				sprite_bitmap->height,
				0,
				sprite_bitmap->format);

			if (placeholder && !rasterizer_bitmap_new(placeholder))
			{
				bitmap_delete(placeholder);
				placeholder = NULL;
			}
			if (placeholder)
			{
				hud_hires_register_placeholder(
					hires_sprite_bitmaps[index].asset,
					(unsigned long const *)xbox_pointer(placeholder->hardware_format));
			}
			else
			{
				platform_log("high-res hud: no placeholder for %s's sprites: drawn as they are",
					hud_hires_asset_tag(hires_sprite_bitmaps[index].asset));
				hires_sprite_bitmaps[index].placeholder_failed = TRUE;
			}
			hires_sprite_bitmaps[index].placeholder = placeholder;
		}
		if (hires_sprite_bitmaps[index].drawable && hires_sprite_bitmaps[index].placeholder)
			return hires_sprite_bitmaps[index].placeholder;
		break;
	}

	return bitmap;
}

/* CE packs 2x and 8x into the same sequence. Only the supplied 2x and
 * reticle have replacements; the original 8x must keep its own pixels.
 * Identify the registered stock sheet, then use the existing CRC-checked,
 * setting-gated placeholder path. No tags, bounds or anchoring are changed. */
struct bitmap_data const *hud_hires_crosshair_bitmap(struct bitmap_data const *bitmap,
    short sequence_index,short frame_index)
{
    long index;
    if (!cache_file_tags_are_ce() || !config_boolean("display.high_res_hud") ||
        frame_index!=0 || (sequence_index!=0 && sequence_index!=1)) return bitmap;
    for (index=0;index<hires_sprite_bitmap_count;index++)
        if (hires_sprite_bitmaps[index].bitmap==bitmap && !strcmp(
            hud_hires_asset_tag(hires_sprite_bitmaps[index].asset),
            "ui\\hud\\bitmaps\\sniper\\hud_reticles_scope"))
            return hud_hires_sprite_bitmap(bitmap,sequence_index);
    return bitmap;
}

/* whether the bitmap at address that `asset` stands for is a Custom Edition
map's stock one (its pixels are not those the texture was drawn from) */
long hud_hires_asset_stock_custom_edition(
	unsigned long address,
	long width,
	long height,
	long asset)
{
	long index;

	for (index = 0; index < hires_bitmap_count; index++)
	{
		struct bitmap_data *bitmap = hires_bitmaps[index].bitmap;

		if (hires_bitmaps[index].asset == asset && hud_hires_bitmap_resident(bitmap) &&
			(unsigned long)bitmap->base_address == address && bitmap->width == width && bitmap->height == height)
		{
			return hires_bitmaps[index].stock_custom_edition;
		}
	}

	return FALSE;
}

void hud_hires_mcc_tags_loaded(
	void)
{
	long asset_count = hud_hires_asset_count();
	long asset;
	long assets[MAXIMUM_HIRES_BITMAPS];

	/* (a unit HUD sheet of the map's that is not the stock one, or a panel
	that draws one with a bitmap of the map's own) */
	int unit_sheet_own = hud_hires_mcc_unit_panels_mixed();
	long index, kept;

	mcc_bitmap_count = 0;
	for (asset = 0; asset < asset_count && mcc_bitmap_count < MAXIMUM_HIRES_BITMAPS; asset++)
	{
		const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];
		struct bitmap_data *bitmap;
		long group_index;
		unsigned long crc = 0;

		if (!embedded->mcc)
			continue;
		group_index = tag_loaded(BITMAP_GROUP_TAG, embedded->tag);
		bitmap = group_index == NONE ? NULL :
			bitmap_group_try_and_get_bitmap(group_index, (short)embedded->bitmap);
		if (!bitmap || !mcc_cache_bitmap_source_crc(bitmap, &crc) ||
			!hud_hires_mcc_match(embedded, embedded->tag, embedded->bitmap, bitmap->width, bitmap->height, crc))
		{
			if (bitmap && hud_hires_mcc_unit_sheet(embedded->tag))
				unit_sheet_own = 1;
			continue;
		}
		/* (its kept cells are copied from the map's texels: a sheet whose
		texels are not read here keeps all of its own look) */
		if (embedded->keep_count)
		{
			unsigned long bytes = 0;
			unsigned char const *pixels = mcc_cache_bitmap_pixels(bitmap, &bytes, NULL);
			unsigned char texel[4];

			if (!pixels || !mcc_texel(bitmap, pixels, bytes, 0, 0, texel))
				continue;
		}
		mcc_bitmaps[mcc_bitmap_count].bitmap = bitmap;
		mcc_bitmaps[mcc_bitmap_count].asset = asset;
		assets[mcc_bitmap_count] = asset;
		mcc_bitmap_count++;
	}
	/* (a map with a unit HUD sheet of its own, as an MCC campaign mod's
	bitmaps.map can have, or a panel that draws one with a bitmap of its own,
	keeps all of them its own: one of its backgrounds with the high-res HUD's
	meter drew two wrenches, apart) */
	if (unit_sheet_own)
	{
		for (index = kept = 0; index < mcc_bitmap_count; index++)
		{
			if (hud_hires_mcc_unit_sheet(hud_hires_embedded[mcc_bitmaps[index].asset].tag))
				continue;
			mcc_bitmaps[kept] = mcc_bitmaps[index];
			assets[kept] = assets[index];
			kept++;
		}
		platform_log("high-res hud: this MCC map's unit HUD sheets are its own (%ld of its stock bitmaps left so)",
			mcc_bitmap_count - kept);
		mcc_bitmap_count = kept;
	}
	platform_log("high-res hud: %ld of this MCC map's bitmaps are the stock HUD's", mcc_bitmap_count);
	mcc_texture_bridge_hud_refresh();
	hud_hires_map_loaded(assets, mcc_bitmap_count);

	return;
}

long hud_hires_mcc_asset(
	void const *bitmap)
{
	long index;

	for (index = 0; bitmap && index < mcc_bitmap_count; index++)
	{
		if (mcc_bitmaps[index].bitmap == bitmap)
			return mcc_bitmaps[index].asset;
	}

	return NONE;
}

void hud_hires_mcc_keep(
	long asset,
	unsigned char *rgba,
	unsigned long width,
	unsigned long height)
{
	const struct hud_hires_embedded *embedded;
	struct bitmap_data const *bitmap = NULL;
	unsigned char const *pixels;
	unsigned long bytes = 0, cell, scale;
	long index;

	for (index = 0; index < mcc_bitmap_count; index++)
	{
		if (mcc_bitmaps[index].asset == asset)
			bitmap = mcc_bitmaps[index].bitmap;
	}
	pixels = bitmap ? mcc_cache_bitmap_pixels(bitmap, &bytes, NULL) : NULL;
	if (!pixels || bitmap->width <= 0 || width % (unsigned long)bitmap->width ||
		height != width / (unsigned long)bitmap->width * (unsigned long)bitmap->height)
	{
		return;
	}
	embedded = &hud_hires_embedded[asset];
	scale = width / (unsigned long)bitmap->width;
	for (cell = 0; cell < embedded->keep_count; cell++)
	{
		const unsigned short *keep = embedded->keep + cell * 4;
		long x, y;

		for (y = keep[1]; y < keep[3] && y < bitmap->height; y++)
		{
			for (x = keep[0]; x < keep[2] && x < bitmap->width; x++)
			{
				unsigned char texel[4];
				unsigned long dx, dy;

				if (!mcc_texel(bitmap, pixels, bytes, x, y, texel))
					return;
				for (dy = 0; dy < scale; dy++)
				{
					for (dx = 0; dx < scale; dx++)
						memcpy(rgba + (((unsigned long)y * scale + dy) * width + (unsigned long)x * scale + dx) * 4,
							texel, 4);
				}
			}
		}
	}

	return;
}

long hud_hires_asset_at(
	unsigned long address,
	long width,
	long height)
{
	long index;

	for (index = 0; index < hires_bitmap_count; index++)
	{
		struct bitmap_data *bitmap = hires_bitmaps[index].bitmap;

		if (hud_hires_bitmap_resident(bitmap) &&
			(unsigned long)bitmap->base_address == address &&
			bitmap->width == width &&
			bitmap->height == height)
		{
			return hires_bitmaps[index].asset;
		}
	}

	return NONE;
}

long hud_hires_upscale_at(unsigned long address, long width, long height)
{
	long index;

	for (index = 0; index < ce_stock_bitmap_count; index++)
	{
		struct bitmap_data const *bitmap = ce_stock_bitmaps[index].bitmap;
		if (hud_hires_bitmap_resident(bitmap) && (unsigned long)bitmap->base_address == address &&
			bitmap->width == width && bitmap->height == height &&
			hud_hires_ce_stock_matches(ce_stock_bitmaps[index].signature, address, width, height,
				(unsigned long)bitmap_mipmap_get_pixel_data_size(bitmap, 0)))
			return 4;
	}

	for (index = 0; index < upscale_bitmap_count; index++)
	{
		struct bitmap_data const *bitmap = upscale_bitmaps[index].bitmap;

		if (hud_hires_bitmap_resident(bitmap) && (unsigned long)bitmap->base_address == address &&
			bitmap->width == width && bitmap->height == height)
			return upscale_bitmaps[index].kind;
	}
	return FALSE;
}

/* Shared legacy glyph ownership for gameplay and optional menu legends. */
struct bitmap_data *hud_hires_button_bitmap(short style, short slot)
{
	static char const *names[] = {
		"ui\\shell\\bitmaps\\a_butn", "ui\\shell\\bitmaps\\b_butn",
		"ui\\shell\\bitmaps\\x_butn", "ui\\shell\\bitmaps\\y_butn",
		"ui\\shell\\bitmaps\\black_butn", "ui\\shell\\bitmaps\\white_butn"};
	static char const *classic_names[] = {
		"ui\\hud\\buttons\\classic_a", "ui\\hud\\buttons\\classic_b",
		"ui\\hud\\buttons\\classic_x", "ui\\hud\\buttons\\classic_y",
		"ui\\hud\\buttons\\classic_black", "ui\\hud\\buttons\\classic_white"};
	static char const *gem_names[] = {
		"ui\\hud\\buttons\\gem_a", "ui\\hud\\buttons\\gem_b",
		"ui\\hud\\buttons\\gem_x", "ui\\hud\\buttons\\gem_y",
		"ui\\shell\\bitmaps\\black_butn", "ui\\shell\\bitmaps\\white_butn"};
    struct bitmap_data *bitmap;
    long asset;
    if (style < 0 || style > 2 || slot < 0 || slot >= 14) return NULL;
	if (style != hud_buttons_style)
	{
		hud_buttons_forget();
		hud_buttons_style = style;
	}
	if (!hud_buttons[slot].attempted)
	{
		hud_buttons[slot].attempted = TRUE;
		for (asset = 0; asset < hud_hires_asset_count(); asset++)
		{
			if (strcmp(hud_hires_asset_tag(asset), slot >= 6 ? hud_button_control_name(slot) : style == 0 ? classic_names[slot] :
				style == 1 ? gem_names[slot] : names[slot])) continue;
			bitmap = bitmap_2d_new(slot >= 6 ? 64 : 32, slot >= 6 ? 64 : 32, 0, 11);
			if (!bitmap) break;
			if (!rasterizer_bitmap_new(bitmap))
			{
				bitmap_delete(bitmap);
				break;
			}
			hud_hires_register_placeholder(asset, XBOX_POINTER(unsigned long const, bitmap->hardware_format));
			hud_buttons[slot].asset = asset;
			hud_buttons[slot].bitmap = bitmap;
			break;
		}
	}
	bitmap = hud_buttons[slot].bitmap;
    return bitmap;
}

/* Match the controller entry itself: weapon icons may reuse its sequence.
 * Draw the existing Xbox menu faces with straight alpha, independently of
 * the messaging sheet and its tint. Disabling the HUD keeps the map's art.
 * (port, this fork: a Custom Edition map's button icons are the Xbox's,
 * which ChupathingyCE adds to its HUD from ui.map, ce_hud.c; OpenCE's
 * stock-entry check and its controller faces read from a Custom Edition
 * resource map with the high-res HUD off, custom_edition_hud_buttons.h, are
 * left out for them) */
boolean hud_hires_button_draw(struct icon_hud_element_definition const *icon,
	rectangle2d *cursor, pixel32 color)
{
	struct icon_hud_element_definition const *buttons;
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	struct dynamic_screen_vertex vertices[4];
	struct bitmap_data *bitmap;
	real viewport, scale, x, y, width, height, u, v;
	short advance;
	long index;
	short i;
	short style, slot;

	if (!config_boolean("display.high_res_hud") || !hud_globals)
		return FALSE;
	/* (port, this fork: Xbox addresses, offsets in the 64-bit builds) */
	buttons = XBOX_POINTER(struct icon_hud_element_definition const, hud_globals->messaging.button_icons.address);
	if (!buttons) return FALSE;
	for (index = 0; index < 18 && index < hud_globals->messaging.button_icons.count; index++)
		if (icon == buttons + index) break;
	if (index >= 18 || index >= hud_globals->messaging.button_icons.count)
		return FALSE;
	/* (OpenCE's controller families' artwork, controller_glyphs.c, for the
	styles past display.hud_button_style's classic, gems and menu_gems, 0
	to 2, which are drawn below as before) */
	style = controller_glyph_style();
	if (controller_glyph_draw(style, (short)index, icon, cursor, color)) return TRUE;
	slot = index < 6 ? (short)index : hud_button_control_slot((short)index,
		icon->frame_rate > 0 ? game_time_get() / icon->frame_rate : 0);
	if (slot < 0) return FALSE;
	if (style >= 3) style = 0; /* unavailable new artwork: the legacy fallback */
	bitmap = hud_hires_button_bitmap(style, slot);
	if (!bitmap) return FALSE;
	viewport = local_player_count() > 1 ? 0.75f : 1.0f;
	scale = viewport;
	/* Account for the text renderer's leading inset on the following run. */
	x = cursor->x0 + 4.0f * viewport;
	y = draw_unicode_string_capital_middle(cursor, L"") + 13.0f * viewport;
	width = 21.0f * scale;
	height = 26.0f * scale;
	advance = (short)(cursor->x0 + (index < 4 ? 22.0f : 20.0f) * viewport);
	y -= height;
	hud_button_face_bounds(style, (short)index, &x, &y, &width, &height);
	u = 21.0f / 32.0f;
	v = 26.0f / 32.0f;
	if (slot >= 6)
	{
		width = (slot < 8 ? 44.0f : 32.0f) * scale;
		height = (slot < 8 ? 33.0f : 34.0f) * scale;
		x = cursor->x0 + 4.0f * viewport;
		y = draw_unicode_string_capital_middle(cursor, L"") - height * 0.5f;
		u = (slot < 8 ? 50.0f : 36.0f) / 64.0f;
		v = (slot < 8 ? 35.0f : 40.0f) / 64.0f;
		advance = (short)(cursor->x0 + width + viewport);
		hud_button_control_bounds(slot, &x, &y, &width, &height);
	}
	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map[0] = bitmap;
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	/* Stick/trigger art uses the original HUD blend, with premultiplied edges. */
	parameters.framebuffer_blend_function = slot >= 6 ? 7 : 0;
	/* Keep the icon's authored opacity, as the low-resolution path does.
	 * The embedded artwork supplies RGB; prompt text may be translucent. */
	if (icon->flags & 2) color = icon->color;
	for (i = 0; i < 4; i++)
	{
		boolean right = ((i + 1) & 2) != 0, bottom = i > 1;
		vertices[i].position.x = x + (right ? width : 0.0f);
		vertices[i].position.y = y + (bottom ? height : 0.0f);
		vertices[i].texture_coordinates.x = right ? u : 0.0f;
		vertices[i].texture_coordinates.y = bottom ? v : 0.0f;
		vertices[i].color = slot >= 6 ? color : (color & 0xFF000000UL) | 0xFFFFFFUL;
	}
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
	cursor->x0 = advance;
	return TRUE;
}
