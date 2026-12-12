/*
HALO_LINUX_SOURCE_FIXUPS.H

The port's functions that the game's sources call, declared for them.
*/

#ifndef __HALO_LINUX_SOURCE_FIXUPS_H
#define __HALO_LINUX_SOURCE_FIXUPS_H

/* Discard measured listener motion at camera cuts and lifecycle boundaries
(source/sound/sound_manager.c). NONE resets every local listener. */
void sound_listener_motion_reset(short local_player_index);

/* MCC weapon-deletion notification (port/linux/game/mcc_first_person.inl). */
void mcc_first_person_weapon_deleted(long weapon_index);

/* frames between the 30 Hz ticks (port/linux/game/render_interpolation.c);
the platform layer reads the display.interpolation setting */
struct observer_result;
struct render_camera;
struct real_matrix4x3;
union real_point3d;
union real_rgb_color;
int halo_interpolation_enabled(void);
float game_time_get_tick_fraction(void);
void render_interpolation_tick(void);
void render_interpolation_reset(void);
/* the scripts cut to a new shot (camera_scripting.c) */
void render_interpolation_cut(void);
void render_interpolation_camera_cut(short local_player_index);
void render_interpolation_first_person_cut(short local_player_index);
void render_interpolation_frame_begin(void);
void render_interpolation_frame_end(void);
float render_interpolation_fraction(void);
unsigned char render_interpolation_drawing(void);
struct real_matrix4x3 *render_interpolation_object_node_matrices(long object_index);
float *render_interpolation_object_function_values(long object_index);
union real_rgb_color *render_interpolation_object_change_colors(long object_index);
unsigned char render_interpolation_unit_camouflage(long unit_index, float *amount, float *super_amount);
struct new_particle_data;
unsigned char render_interpolation_particle_later(struct new_particle_data const *data, long object_index,
	short node_index, float fraction);
void render_interpolation_particles_due(void);
/* a point on an object (a nav marker's), moved to where the frame draws it */
void render_interpolation_object_point(long object_index, union real_point3d *point);
union real_vector3d;
void render_interpolation_flashlight(long light_index, long unit_index, union real_vector3d *forward,
	union real_vector3d *up);
struct observer_result const *render_interpolation_camera(short local_player_index,
	struct observer_result const *observer);
union real_vector3d;
void render_interpolation_view_turn(long unit_index, union real_point3d *position, union real_vector3d *forward,
	union real_vector3d *up);
void render_interpolation_first_person(short local_player_index, long weapon_index, long animation_graph_index,
	struct real_matrix4x3 *node_matrices, short node_count, struct render_camera const *camera);
void render_interpolation_first_person_cut(short local_player_index);
float render_interpolation_game_time_sec(long ticks);
float render_interpolation_ticks_since(long now, long then);

/* whether the map being loaded, by the name it was loaded by, is a
downloaded one, whose scripts may call and set less: one map sharing
downloaded, or one game.downloaded_maps names (port/linux/game/map_share.c) */
int map_share_map_downloaded(char const *map_name);

/* an IP address as the log may show it: a public one as a tag of the run's,
never whole (port/linux/src/log_address.c, log_address.h) */
const char *log_address(const unsigned char *bytes, int length, int port, char *text, int size);

/* the port's menus' screen for one of ui.map's, by name, else the name
(port/linux/game/menu_tags.c) */
char const *pc_menus_screen(char const *name);
/* debug.fixed_step: a game of this machine alone runs a tick a frame
(port/linux/src/port_config.c; game_time.c, main.c) */
int halo_fixed_step(void);
/* a Custom Edition map's HUD meter drawn from a bitmap its HUD draws as
artwork too, whose channels are kept as they are (not a Halo PC meter's
swizzle: port/linux/game/ce_hud.c): set for that draw alone, which then
samples the fill order from alpha and the shape from red (hud_draw.c;
port/linux/src/xbox_textures.c, nv2a_psh.c). OpenCE's, for ChupathingyCE's
Custom Edition loader */
void halo_custom_edition_hud_meter(int active);
/* the width of the screen the game draws, 480 lines tall: the device's or
the display's shape, or 640 (port/linux/src/d3d8_gl.c) */
long halo_screen_width(void);
/* the screen's pixels to the Xbox's one (port/linux/src/d3d8_gl.c) */
float halo_screen_scale(void);
/* takes up a new width between frames (F11); returns the width */
long halo_screen_commit(void);
/* the title-safe frame (the HUD's) shrunk to fit inside a round display, a
watch's (display.round_screen); left alone on others
(port/linux/src/d3d8_gl.c) */
void halo_screen_round_frame(short *x0, short *y0, short *x1, short *y1);
/* the shadow maps' pixels for each of their 128 texels each way, a power of
two (display.shadow_resolution) */
long halo_shadow_map_scale(void);
/* how many times a model's size in the 480-line screen's pixels to measure
it at (display.model_detail, source/models/models.c): level nonzero, to
choose its level of detail, otherwise whether it is drawn */
float halo_model_detail_scale(int level);
/* whether display.model_detail is "stock" (port/linux/src/d3d8_gl.c), for
each permutation's level (port/linux/game/model_detail.c) */
int halo_model_detail_stock(void);
/* while TRUE, drawing shifts right to center 640-column layouts */
void halo_screen_ui_offset(unsigned char centered);
/* the same for a player's view of a split screen (its width): a half
screen's 640 columns are centred as the screen's, a quarter's 320 in the
quarter; the shift in effect */
void halo_screen_ui_offset_view(long view_width);
long halo_screen_ui_offset_current(void);
/* (port/linux/game/menu_functions.c, for source/interface/ui_widget.c) the
network lobby, which reads every controller's events however many players
there are: another controller's START joins it, a player's B leaves it (its
handlers know each controller), where a screen of player 1's would read
theirs alone; and ADD PLAYER's screen, whose quarters are each a
controller's: the screen takes every controller's events, its widgets their
own controller's alone */
struct widget_instance;
unsigned char pc_menu_screen_reads_every_controller(struct widget_instance const *widget);
unsigned char pc_menu_screen_routes_by_controller(struct widget_instance const *widget);
#ifdef HALO_CONSOLE_ANAMORPHIC_SCREEN
/* a console's 640 pixels stretched to a 16:9 television (halo_console_features.h):
the present flags that ask for the mode, the interface's units for one of the
pixels' columns and back, and the mode in debug.txt once the device is made */
unsigned long halo_screen_present_flags(void);
long halo_screen_interface_x(long physical_x);
long halo_screen_physical_x(long interface_x);
void halo_screen_device_report(void);
/* the stretched picture's width for each of the 640 pixels' columns, 1 while
the interface is drawn in its own wider units (rasterizer_xbox.c) */
float rasterizer_screen_pixel_aspect(void);
#endif
/* names a model lighting vertex program, whose draws can be lit for each
pixel (port/linux/src/d3d8_gl.c, display.per_pixel_lighting) */
void halo_vertex_shader_lighting(unsigned long handle);
/* display.anti_aliasing's pass over a window's 3D view, before the HUD and
menus (source/render/render.c): the window's bounds on the screen */
void halo_screen_anti_alias(short x0, short y0, short x1, short y1);
/* display.hdr's tone mapping of a window's 3D view, before its
anti-aliasing (source/render/render.c), and what the code drawing knows of
the draws that follow (HALO_HDR_KIND_*, 0 none: port/linux/src/d3d8_gl.c's
hdr_draw_tag, xgpu_tone_map.h) */
/* (the ports with port/linux/src/d3d8_gl.c, the desktop's, Android's and
iOS's, have them; the others, the original Xbox's, the Switch's and the
PS3's own renderers, draw into their own 8 bits: nothing to do, and no stub
to add in their ports. The dedicated server draws nothing. Only the game's
units see this header (the prefix headers include it without
HALO_LINUX_PLATFORM_LAYER), so that define can't be the test here) */
#if !defined(HALO_XBOX_CONSOLE) && !defined(HALO_SWITCH_CONSOLE) && !defined(HALO_CONSOLE) && \
	!defined(HALO_CONSOLE_GL_LAYER) && !defined(HALO_WIIU_CONSOLE) && !defined(HALO_XBOX360_CONSOLE) && \
	!defined(HALO_SERVER)
#define HALO_PORT_HDR 1
#endif
/* Port/linux/game/modern_lighting_scene.c,
in the 64-bit desktop builds (HALO_PORT_HDR is the platform layer's alone:
the game's units, render.c among them, do not have it): the builds of
halo_port_features.h's HALO_PORT_MODERN_LIGHTING, its gate word for word
(the Switch's build defines HALO_SWITCH_CONSOLE alone, and the Mac's
OpenGL draws none of it) */
#if defined(HALO_64BIT) && !defined(HALO_SERVER) && !defined(HALO_ANDROID) && !defined(__APPLE__) && \
	!(defined(HALO_CONSOLE) || defined(HALO_SWITCH_CONSOLE) || defined(HALO_WIIU_CONSOLE) || \
	defined(HALO_XBOX_CONSOLE) || defined(HALO_XBOX360_CONSOLE) || defined(HALO_CONSOLE_GL_LAYER))
struct render_camera;
void modern_lighting_opaque(const struct render_camera *camera);
void modern_lighting_shine(const struct render_camera *camera);
void modern_lighting_reflections(const struct render_camera *camera);
unsigned char modern_lighting_replaces_object_shadows(void);
#else
#define modern_lighting_opaque(camera) ((void)(camera))
#define modern_lighting_shine(camera) ((void)(camera))
#define modern_lighting_reflections(camera) ((void)(camera))
#define modern_lighting_replaces_object_shadows() 0
#endif
#ifdef HALO_PORT_HDR
void halo_screen_tone_map(short x0, short y0, short x1, short y1);
void halo_hdr_draw_kind(int kind);
#else
#define halo_screen_tone_map(x0, y0, x1, y1) ((void)0)
#define halo_hdr_draw_kind(kind) ((void)sizeof(kind))
#endif
#ifndef HALO_HDR_KIND_NONE
#define HALO_HDR_KIND_NONE 0
/* a transparent part of the first-person weapon (and the bits below) */
#define HALO_HDR_KIND_FIRST_PERSON 1
/* ... its shader draws a number (the assault rifle's ammunition) */
#define HALO_HDR_KIND_NUMERIC 2
/* ... its shader is a meter (a plasma weapon's heat) */
#define HALO_HDR_KIND_METER 4
/* a deliberate glow of the HUD's: a meter flashing, the motion tracker */
#define HALO_HDR_KIND_HUD_GLOW 16
/* a surface that is light (in the 3D view): a transparent shader the map
says emits light (its radiosity power: a teleporter's field, a light
fixture), a plasma shader (an energy shield), a light's volume (a plasma
bolt's) */
#define HALO_HDR_KIND_LIGHT 32
#endif
/* the loading screen's picture, RGBA bytes with its top row first, over the
whole back buffer (port/linux/src/d3d8_gl.c, port/linux/game/loading_screen.c) */
void halo_draw_picture(const unsigned char *rgba, long width, long height);
#ifdef HALO_SWITCH_CONSOLE
/* whether the zoom's blur is drawn on a small copy of the screen and blended
over it once (source/rasterizer/xbox/rasterizer_xbox_screen_effect.c), and
that blend's shader on or off for the draws that follow: the Switch's
renderer (port/switch/guest/d3d8_dk.c; debug.original_zoom) */
unsigned char halo_screen_fast_warp(void);
void halo_screen_warp_blend(unsigned char on);
/* whether a blur screen effect is drawn on small targets (the same file;
debug.original_blur) */
unsigned char halo_screen_fast_blur(void);
#endif
/* network.client_timeout_seconds, in milliseconds (port/linux/src/port_config.c) */
unsigned long network_client_timeout_milliseconds(void);
/* a dedicated server (halo --server: port/linux/src/server_mode.c,
port/linux/game/server_director.c; docs/dedicated_server.md): whether this
run is one; its start, before the game's (shell_xbox.c); its frames' pace
(main.c); the game's fatal error ended with (main.c); and the console's
output, which it logs and captures for its commands' replies (terminal.c) */
int halo_server_mode(void);
void server_mode_start(void);
void server_mode_pace_frame(void);
void server_fatal(char const *text);
void server_console_output(const char *text);
/* ... whether debug.txt's lines go to the standard error too
(server.log_debug_echo: errors.c) */
int halo_server_debug_echo(void);
/* ... the level its rotation plays next, NULL if none (game_engine.c) */
char const *server_director_first_level(void);
/* the deflection of a stick (0 the left, 1 the right) read as none, of
32767: input.left_stick_dead_zone and input.right_stick_dead_zone, else the
game's own (port/linux/src/xinput_sdl.c) */
short halo_stick_dead_range(short stick);
#ifdef HALO_PORT_SAFE_SAVES
/* the file at path (an Xbox path) made to hold size bytes of data whole, or
left as it was: TRUE once it does (port/linux/src/xbox_files.c,
halo_port_features.h) */
int halo_file_write_whole(const char *path, const void *data, unsigned long size);
#endif
/* the mouse in the menus (source/interface/ui_widget.c) */
#include "halo_ui_pointer.h"
/* a level not in the maps folder (source/cache/cache_files_windows.c): a
campaign map left out of the first start's Multiplayer only, offered for
download (port/linux/src/sdl_platform.c; nonzero once it is here), and the
words the damaged disc error says instead for it (nonzero for such a map) */
int platform_offer_missing_map(const char *name);
int platform_missing_map_message(const char *name, char *text, int size);
/* Halo MCC's shared files (bitmaps.map and sounds.map of its shared sets,
into maps_mcc/_shared) an MCC map needs and this machine lacks
(port/linux/game/mcc_cache.c): offered for download (sdl_platform.c; nonzero
once they are here), and the words saying how to get them where the game
cannot download them itself (nonzero when there are any) */
int platform_offer_mcc_shared(void);
int platform_mcc_shared_message(char *text, int size);
/* the debug camera's mouse and keys (source/camera/director.c): whether the
middle button, R and F are held, and the wheel's notches since the last call
(port/linux/src/xinput_sdl.c) */
int halo_linux_debug_camera_input(int *middle, int *up, int *down, float *wheel);

#endif
