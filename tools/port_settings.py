"""The port's settings screens, which tools/ce_menus.py writes in place of the
PC version's (port/assets/menus/ce): laid out as its are (rows of a label and
a spinner over its row backgrounds, a line of help for the row chosen,
Defaults, OK and Cancel), with what this port has to set instead of what the
PC version had (no connection speed or texture quality: a window or the full
screen, the frame rate, the keyboard's own controls).

A row's spinner sets one of config.toml's settings (setting=, values=), or of
the profile being edited ("profile.<field>": the controller's settings), by
port/linux/game/menu_functions.c: "port setting load" shows its value,
"port settings save" (OK) writes those changed and applies them, "port
settings defaults" shows the defaults. A screen's VIEWS are nested lists in
it, which a row of its list opens; a few rows open screens of their own
instead, OpenCE's that a nested list cannot be (_screen_link: Discord
Account, the controller's Button Remapping, Button
Appearance and Stick Dead Zones). Controls Setup has every device's
controls in one list: the keyboard's keys, the mouse's settings, and the
controller's settings and buttons. Each platform's rows are packed in places
of their own, so that a row another platform has leaves no gap (_layout).
"""

import re
import sys
from pathlib import Path
from xml.sax.saxutils import quoteattr

PE = "main_menu/settings_select/player_setup/player_profile_edit"
# the mods' screen, and its rows (_mods); the main menu's items
# (ce/main_menu.xml): MODS in Credits' place (Credits is left out:
# tools/ce_menus.py's LEFT_OUT), Quit a row below it (its CHILD_OFFSETS)
MODS = "main_menu/mods"
MOD_ROWS = 11
MODS_ITEM_PLACE = (192, 391)
QUIT_ITEM_PLACE = (192, 427)
# update.channel's help line (port/linux/src/update.h's UPDATE_CHANNEL_HELP,
# which the setup screen shows: the two must agree)
UPDATE_CHANNEL_HELP = "Testing gets new features first and may have bugs. Going back waits for the next release."
YES_NO = [("YES", "true"), ("NO", "false")]
ON_OFF = [("ON", "true"), ("OFF", "false")]
# the multiplayer armor colors, in the profile's order (player_profile.c)
SHIELD_COLORS = ["white", "black", "red", "blue", "gray", "yellow", "green", "pink", "purple", "cyan", "cobalt",
                 "orange", "teal", "sage", "brown", "tan", "maroon", "salmon"]
SENSITIVITIES = [(f"{value:g}", f"{value:g}") for value in (0.1, 0.15, 0.25, 0.4, 0.5, 0.75, 1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4)]
VOLUMES = [(str(step), f"{step / 10:g}") for step in range(11)]
# the platforms a row can be for (the menus' platform attribute,
# port/linux/src/menu_files.c): this fork's browser build is "web"; the
# consoles are ChupathingyCE's, packed by _layout's places as the others
# (their _console_places is not used here)
PLATFORMS = ("desktop", "android", "web", "switch", "console")
# how fast a zoomed view turns, on top of the zoom's own slowing
# (5% steps, #1422; a value set by hand between them shows as the nearest)
ZOOM_SENSITIVITIES = [(f"{percent}%", f"{percent / 100:g}") for percent in range(25, 205, 5)]
RETICLE_SIZES = [(f"{round(value * 100)}%", f"{value:g}") for value in (0.5, 0.75, 1, 1.25, 1.5, 2)]

# A row that does something rather than set a setting (A runs its function,
# port/linux/game/menu_functions.c's), with a value its function shows in
# place of a spinner: Network Setup's INSTALL UPDATE. It stands in a list of
# rows as a setting's row does, (label, None, function, help, platform, key),
# and menu_functions.c shows or hides it.
class Action(tuple):
    def __new__(cls, label, key, run, help_text, platform):
        return super().__new__(cls, (label, None, run, help_text, platform, key))


# update.h's UPDATER_GAMESCOPE_WHERE names the page: Settings > Network Setup >
# Updates (the two must agree)
INSTALL_UPDATE = Action("INSTALL UPDATE:", "install_update", "port update install",
                        "Download the new version. Chupathingy restarts.", "desktop")

# A row's platform: None for every platform, else the names it is on,
# separated by spaces (port/linux/src/menu_files.c): "desktop", "android",
# "switch", and "console" for the Xbox 360 and the Wii U, which show the
# Chupathingy menus without the desktop's extras. A row the consoles leave
# out (a setting they do not have, or one the console decides) is on
# NOT_CONSOLE. The consoles' rows are packed with no gaps where the others'
# would be (_console_places).
CONSOLE = "console"
NOT_CONSOLE = "desktop android web switch"

# a row that opens a screen of its own (SCREENS' folder) in place of a
# setting: its setting is SCREEN_LINK and the folder, its key the folder's
# last name (_row_key), as OpenCE's categories' rows are named (op_<name>)
SCREEN_LINK = "screen:"


def _screen_link(label: str, folder: str, help_text: str, platform=None) -> tuple:
    return (label, f"{SCREEN_LINK}{folder}", None, help_text, platform)


# the rows of no values whose text is long (a master server's address and
# its account: Discord Account's): a short label, the value in the small font
WIDE_VALUES = {"link_master_1", "link_master_2", "link_master_3", "link_master_4"}

# OpenCE's BUTTON REMAPPING screen (_controller_screen), its rows its own
CONTROLLER_REMAPPING = "controller_remapping"

# each screen: its folder below PE, its screen's widget (the name the profile
# menu opens), its header (widget, bitmap), the row spacing, its rows:
# (label, setting, [(shown, value)], help, platform[, key]): platform is None
# for every platform, else the platforms the row is for, separated by spaces
# (PLATFORMS); key names the row's widgets where two rows set one setting
# (one for each platform), else the setting's name does; and its VIEWS,
# nested lists of more rows: (name, the label of the row that opens it, its
# help, its rows[, the platforms the row is for]). A screen's "inputs" are
# its list's own functions run as it is drawn, besides "port settings help";
# "help_height" the help's height; "dynamic_help" a help its screen's
# function writes (no string list)
SCREENS = {
    "video_settings": {
        "screen": "video_settings_screen",
        "header": ("header_profile_video_settings", f"{PE}/video_settings/header_profile_video_settings"),
        # (close together, for the twelve rows of INTERFACE to fit above the
        # help line, which is lower)
        "spacing": 24,
        "help_top": 368,
        # (nested lists of more rows than fit above the help line, which
        # menu_functions.c scrolls: views_scroll; this fork: the main list
        # too, on the desktop, whose fork rows (RESOLUTION SCALING,
        # WIDESCREEN LOADING, VIEWMODELS, EXTRA EFFECTS) take it past the
        # help line)
        "scrolls": ["main", "interface"],
        # (rows in the place of the row before them: Window Size in
        # Resolution's, port/linux/game/menu_functions.c showing the one the
        # display mode chosen uses; Android's resolution and anti-aliasing in
        # the desktop's; the consoles' frame rate in the others')
        "same_place": ["display.window_size", "resolution_android", "anti_aliasing_android", "max_fps_console"],
        "rows": [
            ("DISPLAY MODE:", "display.mode",
             [("FULLSCREEN", "fullscreen"), ("BORDERLESS", "borderless"), ("WINDOWED", "windowed")],
             "Fullscreen, borderless or a window. F11 switches.",
             "desktop"),
            # (port/linux/game/menu_tags.c adds the display's resolutions)
            ("RESOLUTION:", "display.resolution", [("NATIVE", "native")],
             "The resolution for fullscreen and borderless.",
             "desktop"),
            # (port/linux/game/menu_tags.c puts the sizes that fit the desktop
            # in place of this one)
            ("WINDOW SIZE:", "display.window_size", [("1280 x 960", "1280x960")],
             "The size of the window.", "desktop"),
            # (the lines Android draws at, no more than the display has:
            # port/linux/src/d3d8_gl.c)
            ("RESOLUTION:", "display.resolution_limit",
             [("480 (XBOX)", "480"), ("720", "720"), ("900", "900"), ("1080", "1080"), ("NATIVE", "native")],
             "Higher is sharper, but uses more battery.",
             "android", "resolution_android"),
            # (OpenCE's platforms, Android's too: the part of the resolution
            # drawn each way, d3d8_gl.c)
            ("RESOLUTION SCALING:", "display.resolution_scaling",
             [("NATIVE", "native"), ("75%", "75%"), ("50%", "50%"), ("25%", "25%"), ("ORIGINAL", "original")],
             "Native draws at the resolution, 75% to 25% that\npart each way; Original, the Xbox's 480 lines.",
             "desktop android web"),
            # (display.vsync and tuning.present_mode as one row:
            # port/linux/game/menu_functions.c's setting_text and setting_write,
            # port_config.c's config_vsync_shown; ADAPTIVE, the last, left out
            # where the build has no tuning.present_mode, the Mac's: setting_load)
            ("V-SYNC:", "display.vsync", ON_OFF + [("ADAPTIVE", "adaptive")],
             "Sync frames to the display.", NOT_CONSOLE),
            # (display.vrr: sdl_platform.c's platform_vrr, port/linux/src/vrr.h)
            ("VARIABLE REFRESH:", "display.vrr", [("OFF", "off"), ("ON", "on"), ("AUTO", "auto")],
             "For G-SYNC or FreeSync displays.\nAuto follows the system.",
             "desktop"),
            # (30 draws the game's own frames, the others smooth motion:
            # port_config.c's config_interpolation, with an older file's
            # display.interpolation while display.max_fps isn't set. Android's
            # has the rates its displays have (OpenCE's FRAME RATE LIMIT there). Instant
            # Aim, display.direct_camera, is in config.toml alone)
            ("FRAME RATE:", "display.max_fps",
             [("30 (XBOX)", "30"), ("60", "60"), ("120", "120"), ("144", "144"), ("165", "165"), ("240", "240"),
              ("DISPLAY", "0"), ("UNLIMITED", "-1")],
             "30 is the Xbox's. The others are smoothed.",
             "desktop web switch"),
            ("FRAME RATE:", "display.max_fps",
             [("30 (XBOX)", "30"), ("60", "60"), ("120", "120"), ("DISPLAY", "0"), ("UNLIMITED", "-1")],
             "30 is the Xbox's. The others are smoothed.",
             "android", "max_fps_android"),
            # (the Xbox 360 and the Wii U always wait for the TV and have no
            # limiter: there a number above the TV's rate is the same as AUTO,
            # #1675)
            ("FRAME RATE:", "display.max_fps", [("30 (XBOX)", "30"), ("DISPLAY", "0")],
             "30 is the Xbox's. Display is the TV's, smoothed.",
             CONSOLE, "max_fps_console"),
            ("WIDESCREEN LOADING:", "display.widescreen_loading", ON_OFF,
             "Widen the original loading screen, keeping its\nstock sweep and glow trails.", None),
            ("ANTI-ALIASING:", "display.anti_aliasing",
             [("OFF", "off"), ("FXAA", "fxaa"), ("SMAA", "smaa"), ("SSAA 2X", "ssaa2x"), ("MSAA 2X", "msaa2x"),
              ("MSAA 4X", "msaa4x"), ("MSAA 8X", "msaa8x")],
             "Smooth jagged edges.",
             "desktop"),
            ("ANTI-ALIASING:", "display.anti_aliasing",
             [("OFF", "off"), ("FXAA", "fxaa"), ("MSAA 2X", "msaa2x"), ("MSAA 4X", "msaa4x")],
             "Smooth jagged edges.",
             "android web", "anti_aliasing_android"),
            # (display.preset: port_config.c's config_presets_apply sets the
            # shadows, lights, HUD, scoreboard and performance rows again;
            # CUSTOM shows once one is the player's own, and choosing it
            # keeps them: menu_functions.c's setting_text and setting_write)
            ("PRESET:", "display.preset",
             [("XBOX", "xbox"), ("CHUPATHINGY", "chupathingy"), ("PERFORMANCE", "performance"), ("CUSTOM", "custom")],
             "Xbox looks like the original game.\nPerformance draws less for a higher frame rate.", None),
            # (display.lighting: port_config.c's config_lighting_apply sets
            # the light effects, the doors, per-pixel lighting and the glow
            # again; CUSTOM shows once one is the player's own, set in
            # config.toml, and choosing it keeps them: menu_functions.c's
            # setting_text and setting_write. The glow's strength,
            # display.glow_intensity, is in config.toml alone)
            ("LIGHTING:", "display.lighting",
             [("XBOX", "xbox"), ("ENHANCED", "enhanced"), ("MAX", "max"), ("CUSTOM", "custom")],
             "Xbox looks like the original.", None),
        ],
        # (rows that open a nested list in the same screen: VIEWS)
        "views": [
            # (ChupathingyCE's field of view, main.c: in and out of vehicles,
            # the weapon's, and the reticle sized to it)
            ("view", "VIEW", "The field of view, the weapon and the reticle.", [
                ("FIELD OF VIEW:", "display.field_of_view",
                 [(f"{value}" + (" (XBOX)" if value == 70 else ""), f"{value}")
                  for value in (60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110, 120)],
                 "Adjust the field of view.",
                 None),
                ("VEHICLE FOV:", "display.vehicle_field_of_view",
                 [("SAME", "0")] + [(f"{value}", f"{value}") for value in (60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 110, 120)],
                 "The field of view in vehicles.\nSame keeps it as before.", None),
                ("VIEWMODEL FOV:", "display.viewmodel_field_of_view",
                 [("SAME", "0")] + [(f"{value}", f"{value}") for value in (50, 55, 60, 65, 70, 75, 80, 85, 90)],
                 "How wide your weapon is drawn.\nSame follows the view.", None),
                ("RETICLE FOLLOWS FOV:", "display.reticle_scales_with_fov", ON_OFF,
                 "Size the reticle to the field of view.", None),
                ("WEAPON MODEL:", "display.first_person_weapon", ON_OFF,
                 "Draw your weapon and arms. Off hides them.", None),
            ]),
            ("advanced", "ADVANCED", "Shadows, lighting and detail.", [
                ("SHADOW RESOLUTION:", "display.shadow_resolution",
                 [("128", "128"), ("256", "256"), ("512", "512"), ("1024", "1024")],
                 "The detail of object shadows.",
                 None),
                ("SOFT SHADOWS:", "display.shadow_filtering", ON_OFF,
                 "Soften the edges of object shadows.\nOff draws them sharp.", None),
                ("CAMO WEAPON FIX:", "display.camo_weapon_fix", ON_OFF,
                 "Walls never cut your camouflaged weapon.\nOff looks like the Xbox.", None),
                ("PLASMA SPARKS:", "display.plasma_sparks", ON_OFF,
                 "Sparks off a live plasma grenade.\nOff looks like the Xbox.", None),
                ("FULL MODEL DETAIL:", "display.full_model_detail", ON_OFF,
                 "Always draw models at their highest detail.", None),
                ("MODEL DETAIL:", "display.model_detail",
                 [("STOCK", "stock"), ("NATIVE", "native"), ("HIGHEST", "highest")],
                 "Stock picks models' detail by the Xbox's 480 lines;\nnative by this display's; highest, always the best.",
                 None),
                ("ANISOTROPIC FILTERING:", "display.anisotropic_filtering",
                 [("OFF", "0"), ("2X", "2"), ("4X", "4"), ("8X", "8"), ("16X", "16")],
                 "Sharper textures seen at an angle.", None),
                ("FAR CLIP:", "display.far_clip_distance",
                 [("1024 (XBOX)", "1024"), ("2048", "2048"), ("4096", "4096"), ("8192", "8192"), ("10000", "10000")],
                 "How far the world is drawn.", None),
                # (port/linux/game/ragdolls.c: the builds with Jolt Physics,
                # HALO_PORT_RAGDOLLS)
                ("RAGDOLLS:", "display.ragdolls", ON_OFF,
                 "Dead bodies fall limp and come to rest.\nOff looks like the Xbox.", "desktop"),
            ]),
            # (the first person's: port/linux/game/view_fov.c and the rest)
            ("viewmodels", "VIEWMODELS", "Your weapon, arms and legs in first person.", [
                ("VIEWMODELS:", "display.viewmodel_visible", ON_OFF,
                 "Draw first-person weapons, hands and attached\nvisuals. Gameplay and sound continue when off.", None),
                ("PASSENGER THIRD PERSON:", "display.passenger_third_person", ON_OFF,
                 "Third-person Warthog and Scorpion passengers in\nthe campaign and co-op. Weapon zoom is disabled.",
                 None),
                ("ARM SHIELDS:", "display.viewmodel_shield", ON_OFF,
                 "The energy shield's flare on your first-person\narms too, as on your body.", None),
                ("LEGS:", "display.first_person_legs", ON_OFF,
                 "Your legs in first person, seen looking down,\nmoving as you run. Your body as others see it.", None),
                ("SHIELD COLOR:", "display.shield_color",
                 [("DEFAULT", "default")] + [(color.upper(), color) for color in SHIELD_COLORS],
                 "Your shield's flare in an armor color, whatever\nyour armor. Only you see it. Default: its own.", None),
            ]),
            # (the visual modifiers the stock game has not)
            ("extra_effects", "EXTRA EFFECTS", "Effects the stock game does not have, such as\nthe shield glow.", [
                ("OVERSHIELD:", "display.overshield_effect", ON_OFF,
                 "The overshield rises up the body and stays lit,\nin its own color. Online: the host's choice.", None),
                ("SHIELD GLOW:", "display.shield_glow", ON_OFF,
                 "Shields light their surroundings as they flare.\nOnline: the host's choice.", None),
                ("GLOW INTENSITY:", "display.shield_glow_intensity",
                 [("DEFAULT", "default"), ("LIGHT SHOW", "light_show")],
                 "Light Show: three times as far, at full from a\nthird of the flare. Online: the host's choice.", None),
            ]),
            # (the menus, text, buttons, HUD and scoreboard in one list:
            # more rows than fit above the help line, so it scrolls:
            # menu_functions.c's views_scroll, "scrolls" below)
            ("interface", "INTERFACE", "The menus, text, buttons, HUD and scoreboard.", [
                # (read when the game starts: menu_tags.c)
                ("MENU STYLE:", "display.menus",
                 [("CHUPATHINGY", "chupathingy"), ("XBOX", "xbox"), ("GEARBOX", "gearbox")],
                 "The menus' look. Takes effect on restart.", NOT_CONSOLE),
                ("TITLE FONT:", "display.title_font", [("CLASSIC", "classic"), ("CYBORG", "cyborg"), ("HALO", "halo")],
                 "Classic looks like Halo's titles. Cyborg matches\nthe text. Halo makes them from your own Halo files.",
                 # (not on the consoles, the Switch included, which have the
                 # classic titles only: HALO_CONSOLE_NO_TITLE_CHOICE)
                 "desktop android"),
                ("HIGH-RES TEXT:", "display.high_res_text", ON_OFF,
                 "Draw text and titles in high resolution.", NOT_CONSOLE),
                # (the game's own counter, main.c's main_framerate_render,
                # which display.show_fps turns on: frame_rate_display.c.
                # BUTTON STYLE is ChupathingyCE's, below)
                ("SHOW FRAMES:", "display.show_fps", ON_OFF,
                 "Draw the frame rate at the bottom right of a game,\ncounted over half a second.", None),
                # (display.hud_safe_zone: hud_draw.c's hud_safe_zone_bounds;
                # two numbers are in config.toml alone)
                ("SAFE ZONES:", "display.hud_safe_zone",
                 [("ON", "xbox"), ("SINGLE SCREEN", "auto"), ("OFF", "pc")],
                 "Keep the HUD in from the edges, as on the Xbox.\nSingle Screen skips it in split screen.", None),
                # (MCC maps' corners and edge centers in that frame too:
                # mcc_hud_draw.c's mcc_hud_anchor_point; no MCC maps on consoles)
                ("MCC SAFE ZONES:", "display.mcc_hud_safe_zone", ON_OFF,
                 "Keep MCC maps' HUDs inside the safe zones too.", "desktop android"),
                # (the ~ key's console: terminal.c's drop-down one, or the
                # Xbox's lines at the bottom)
                ("CONSOLE:", "display.console_style", [("DROP-DOWN", "dropdown"), ("CLASSIC", "classic")],
                 "Drop-down slides down from the top.\nClassic is the Xbox's.", NOT_CONSOLE),
                # (ChupathingyCE's prompts' buttons: input.button_style, DKrumpp's
                # HD buttons. AUTO follows the controller used last; OpenCE's
                # BUTTON APPEARANCE is left out in its favour, its HUD art
                # following this style: controller_buttons.c)
                ("BUTTON STYLE:", "input.button_style",
                 [("AUTO", "auto"), ("DUKE", "duke"), ("XBOX", "xbox"), ("PLAYSTATION", "playstation"),
                  ("SWITCH", "switch")],
                 "The buttons in prompts. Auto follows the controller\nyou use.", "desktop android switch"),
                ("MENU BUTTONS:", "input.button_look", [("GEM", "gem"), ("FLAT", "flat")],
                 "The buttons in menus and the Guide.", "desktop android switch"),
                ("HUD BUTTONS:", "input.hud_buttons", [("CLASSIC", "classic"), ("HD", "hd")],
                 "The buttons in a game's prompts. Classic is\nthe map's own, HD the flat ones.", "desktop android switch"),
                # (OpenCE's DualSense rows, its BUTTON APPEARANCE page's, here
                # with the fork's button rows: dualsense.c, dualsense_game.c)
                ("ADAPTIVE TRIGGERS:", "input.adaptive_triggers", ON_OFF,
                 "Feel weapon, grenade and zoom effects on a\nPS5 DualSense's triggers.", "desktop"),
                ("TRIGGER STRENGTH:", "input.trigger_strength",
                 [("LIGHT", "light"), ("NORMAL", "normal"), ("STRONG", "strong")],
                 "How much resistance the DualSense's triggers\ngive when adaptive triggers are on.", "desktop"),
                ("LIGHTBAR:", "input.lightbar", [("OFF", "off"), ("PLAYER COLOR", "player_color")],
                 "A DualSense's lightbar in your team or armor\ncolor, its player lights your number.", "desktop"),
                ("PLAYER NAMES:", "display.player_names",
                 [("NONE", "none"), ("ALL", "all"), ("ALLIES", "allies"), ("ENEMIES", "enemies")],
                 "Names above players, where the host allows them.", NOT_CONSOLE),
                ("PLAYER NAME SIZE:", "display.player_name_scale",
                 [(f"{value:g}x", f"{value:g}") for value in (0.5, 0.75, 1, 1.25, 1.5, 2)],
                 "Adjust the size of player names.", NOT_CONSOLE),
                ("SCOREBOARD LAYOUT:", "display.scoreboard_team_layout", [("TEAMS", "teams"), ("BY SCORE", "score")],
                 "Show team games by team, or all players by score.", None),
                ("SCOREBOARD PANEL:", "display.scoreboard_background", ON_OFF,
                 "Draw a panel behind the scoreboard.", None),
                ("SCOREBOARD ICONS:", "display.scoreboard_icons", ON_OFF,
                 "Platform logos and the Delta mark beside names.\nOff shows just names and scores.", None),
                ("POWERUP TIMERS:", "display.powerup_timers", ON_OFF,
                 "Show the time left on your powerups.", None),
                ("MATCH TIMER:", "display.match_timer",
                 [("OFF", "off"), ("REMAINING", "remaining"), ("ELAPSED", "elapsed")],
                 "Show the time left, or the time played, in multiplayer.", None),
                # (OpenCE's Halo PC countdown of a time limit's end in the
                # HUD's messages: game_engine.c's game_engine_update_time_remaining)
                ("TIME REMAINING:", "display.time_remaining", ON_OFF,
                 "Count down a time limit's end in the HUD's\nmessages, as Halo PC does.", None),
                # (OpenCE's talking timer: the multiplayer clock called aloud,
                # talking_timer.c; its HUD page's rows, here and in the game's
                # MULTIPLAYER HUD, _hud_settings)
                ("TALKING TIMER:", "audio.talking_timer", ON_OFF,
                 "Call the game clock aloud in multiplayer: the\nseconds left, a countdown, and each new minute.", None),
                ("TIMER VOLUME:", "audio.timer_volume", VOLUMES,
                 "The talking timer's voice: 8 plays it as\nrecorded, 10 is 25% louder.", None),
                ("FOLLOW CAMERA:", "display.follow_camera",
                 [("OFF", "off"), ("LONG WAITS", "long_waits"), ("ALWAYS", "always")],
                 "While dead, follow a player's view,\nif the host allows it.", None),
                ("RETICLE SIZE:", "display.reticle_scale", RETICLE_SIZES,
                 "The reticle's size. 100% is the Xbox's.", None),
                # (ChupathingyCE's: the loading screen while joining, browser_screen.c)
                ("JOIN SCREEN:", "display.join_screen", ON_OFF,
                 "Show the loading screen while joining a game.", "desktop android"),
            ]),
            ("hdr", "HDR SETUP", "HDR, the HDR display, tone mapping and brightness.", [
                ("HDR:", "display.hdr", ON_OFF,
                 "Keep the light of explosions, plasma and glows past\nwhite, and roll it off instead of clipping.", "desktop"),
                ("HDR DISPLAY:", "display.hdr_output", ON_OFF,
                 "With HDR, on an HDR display, show that light\nbrighter than white. From the next start.", "desktop"),
                ("TONE MAPPING:", "display.hdr_tone_mapping",
                 [("NEUTRAL", "neutral"), ("ACES", "aces"), ("REINHARD", "reinhard")],
                 "Neutral keeps the picture and rolls off only the\nbrightest parts. ACES is filmic, Reinhard softer.", "desktop"),
                ("EXPOSURE:", "display.hdr_exposure",
                 [(f"{value:g}", f"{value:g}") for value in (0.5, 0.75, 1, 1.25, 1.5, 2)],
                 "The view's brightness before tone mapping.", "desktop"),
                ("HDR BRIGHTNESS:", "display.hdr_paper_white",
                 [("AUTO", "0")] + [(f"{value}", f"{value}") for value in (80, 100, 120, 160, 200, 250, 300, 400, 500)],
                 "How bright white is on an HDR display, in nits.\nAuto is the display's own.", "desktop"),
                ("HDR PEAK:", "display.hdr_peak",
                 [("AUTO", "0")] + [(f"{value}", f"{value}") for value in (400, 600, 800, 1000, 1500, 2000, 4000)],
                 "The brightest highlight on an HDR display,\nin nits. Auto asks the display.", "desktop"),
                ("HUD BRIGHTNESS:", "display.hdr_ui_nits",
                 [("SAME", "0")] + [(f"{value}", f"{value}") for value in (80, 100, 120, 160, 200, 250, 300, 400, 500)],
                 "The HUD's and menus' white on an HDR display,\nin nits.", "desktop"),
            ]),
            # (port/linux/src/modern_lighting.c's ray tracing, live, no
            # restart: parked until bgfx draws it, so menu_functions.c hides
            # its row in the main list. Its row shows what is on
            # (VALUED_LINKS, menu_functions.c's lighting_link_show); a GPU
            # without ray tracing, or a renderer not OpenGL, shows NOT
            # SUPPORTED: menu_tags.c's spinner_split)
            ("lighting", "MODERN LIGHTING", "Ray tracing. Off looks like the Xbox.", [
                ("RAY TRACING:", "display.ray_tracing",
                 [("OFF", "off"), ("SHADOWS", "shadows"), ("SHADOWS + AO", "ao")],
                 "Ray-traced sun shadows of characters and vehicles,\nand AO. Off looks like the Xbox.", "desktop"),
                ("RT QUALITY:", "display.ray_tracing_quality",
                 [("AUTO", "auto"), ("LOW", "low"), ("MEDIUM", "medium"), ("HIGH", "high")],
                 "How much ray tracing costs. Lower is faster and softer.\nAuto is Medium on laptops and handhelds, High elsewhere.",
                 "desktop", "rt_quality"),
            ]),
        ],
    },
    "audio_settings": {
        "screen": "audio_settings_screen",
        "header": ("header_profile_audio_settings", f"{PE}/audio_settings/header_profile_audio_settings"),
        # (the desktop's eleven rows and the VOICE CHAT link: closer together,
        # the help lower, as Display's)
        "spacing": 24,
        "help_top": 368,
        "rows": [
            ("MASTER VOLUME:", "audio.volume", VOLUMES, "Adjust the overall volume.", None),
            ("MUSIC VOLUME:", "audio.music_volume", VOLUMES, "Adjust the music volume.", None),
            ("EFFECTS VOLUME:", "audio.effects_volume", VOLUMES,
             "Adjust the effects and speech volume.", None),
            # (port/linux/game/menu_tags.c adds the devices SDL finds; a name
            # too long for the spinner scrolls while its row has the focus:
            # menu_functions.c's pc_menu_text_marquee)
            ("OUTPUT DEVICE:", "audio.output_device", [("SYSTEM DEFAULT", "default")],
             "Where the game's sound and the voices play.", "desktop"),
            ("INPUT DEVICE:", "audio.input_device", [("SYSTEM DEFAULT", "default")],
             "The microphone voice chat listens to.", "desktop"),
            # (read when the game starts: dsound_sdl.c)
            ("SPEAKERS:", "audio.channels", [("AUTO", "auto"), ("STEREO", "stereo"), ("5.1", "5.1"), ("7.1", "7.1")],
             "Stereo or surround. Takes effect on restart.", "desktop"),
            # (audio.spatial: the HRTF and the reverb as one, port_config.c's
            # config_audio_spatial_word, an older file's two while it isn't set;
            # menu_functions.c writes it with config_audio_spatial_choose)
            ("3D AUDIO:", "audio.spatial", [("OFF", "off"), ("REVERB", "reverb"), ("HEADPHONES", "headphones"),
                                       ("AUTO", "auto"), ("XBOX FILTERS", "xbox")],
             "Headphones is the Xbox's 3D sound and echo.\nReverb alone suits speakers.", None),
            ("DOPPLER:", "audio.doppler", ON_OFF,
             "Pitch shift of moving sounds, as on the Xbox.", None),
            ("STEREO DOPPLER:", "audio.stereo_doppler", ON_OFF,
             "Shift stereo sounds' pitch as they come and go,\nas 3D sounds' is. The Xbox played them flat.", None),
            # (port/linux/src/dsound_sdl.c)
            ("RESAMPLER:", "audio.resampler", [("XBOX", "xbox"), ("SINC", "sinc"), ("LINEAR", "linear")],
             "Xbox models the original sound. Sinc reduces\naliasing; linear gives a brighter sound.",
             None),
            ("HIT SOUNDS:", "audio.hit_sounds", ON_OFF,
             "A tone when your shot hits another player.", None),
            ("SOUND:", "audio.enabled", ON_OFF,
             "Turn all sound on or off. Takes effect on restart.", None),
        ],
        "views": [
            # (this machine's own: port/linux/game/network_voice.c)
            ("voice", "VOICE CHAT", "Talking to the other players, and their voices.", [
                ("VOICE CHAT:", "audio.voice_chat",
                 [("PUSH TO TALK", "push_to_talk"), ("OPEN MIC", "open_mic"), ("OFF", "off")],
                 "Talk in network games: while PUSH TO TALK is held\n(Controls), whenever you speak, or never.", None),
                ("VOICE VOLUME:", "audio.voice_volume", VOLUMES, "The other players' voices.", None),
            ]),
        ],
    },
    # (chat.quick_messages, a list of lines, is in config.toml alone. The
    # Delta profile's privacy rows, PR #382's, are its own page:
    # CHUPATHINGY_ONLY)
    "network_setup": {
        "screen": "network_settings_screen",
        "header": ("header_profile_network_settings", f"{PE}/network_setup/header_profile_network_settings"),
        # (thirteen places on the desktop: closer together, the help lower)
        "spacing": 22,
        "help_top": 368,
        # (the router, the map downloads, the clipboard, invite links and the
        # updates, which the web build has not)
        # (ChupathingyCE: its help is its own text, which menu_functions.c reads
        # from its help_strings, and sets to how INSTALL UPDATE's install goes)
        "help_text": True,
        "rows": [
            ("INTERNET PLAY:", "network.online", ON_OFF,
             "Host and join games over the internet.", "desktop android web"),
            ("UPNP PORT FORWARDING:", "network.allow_upnp", ON_OFF,
             "Ask the router to forward the game's port.", "desktop android switch"),
            ("MAP DOWNLOADS:", "network.map_downloads", [("ASK", "ask"), ("ALWAYS", "always"), ("NEVER", "never")],
             "Download missing maps, for games and playlists.", "desktop android switch"),
            ("JOIN FROM CLIPBOARD:", "network.join_from_clipboard",
             [("ASK", "ask"), ("ALWAYS", "always"), ("NEVER", "never")],
             "Join a game from an invite link on the clipboard.", "desktop android switch"),
            ("COPY INVITE LINK:", "network.copy_to_clipboard", ON_OFF,
             "Copy your game's invite link when you host.", "desktop android switch"),
            ("START WITH ONE PLAYER:", "game.start_with_one_player", ON_OFF,
             "Let a game you host start with only you.", None),
            # (port, this fork: a player's own recordings, network_recording.c)
            ("RECORD MY GAMES:", "network.record_my_games", ON_OFF,
             "Record the games you play, to watch again at\nhalo.fractumseraph.net/watch/.", None),
        ],
        "views": [
            # (update.channel's help is update.h's UPDATE_CHANNEL_HELP, as
            # the setup screen shows it, on two lines to fit the help line)
            ("updates", "UPDATES", "Update checks, and which builds you get.", [
                # (port, this fork: not the browser build's, which has no updater)
                ("CHECK FOR UPDATES:", "update.auto", ON_OFF,
                 "Check for a new version at startup.", "desktop android"),
                ("CHANNEL:", "update.channel", [("RELEASE", "release"), ("TESTING", "testing"), ("NIGHTLY", "nightly")],
                 UPDATE_CHANNEL_HELP.replace(". ", ".\n", 1), "desktop android"),
                # (shown once a newer version is found; how the install
                # goes is its value and the help line: menu_functions.c)
                INSTALL_UPDATE,
            ]),
            ("chat", "CHAT", "Text chat and the word filter.", [
                ("CHAT:", "chat.enabled", ON_OFF, "Text chat with other players.", NOT_CONSOLE),
                ("SHOW CHAT:", "chat.show", [("ALL", "all"), ("TEAM", "team"), ("OFF", "off")],
                 "Choose whose chat lines show.", NOT_CONSOLE),
                ("WORD FILTER:", "chat.filter", [("MASK", "mask"), ("HIDE", "hide"), ("SHOW", "show")],
                 "Mask, hide or show blocked words.", NOT_CONSOLE),
                ("STREAMER MODE:", "chat.streamer_mode", ON_OFF,
                 "Show players in chat by team, not by name.", NOT_CONSOLE),
                # (OpenCE's text chat, port/linux/game/network_chat.c: a game
                # an OpenCE machine hosts)
                ("OPENCE CHAT:", "display.text_chat", [("SHOW", "true"), ("HIDE", "false")],
                 "The text chat of a game an OpenCE machine hosts:\nshow it, or hide it and its keys.", None),
                ("OPENCE CHAT COLORS:", "display.chat_style", [("COLORS", "colors"), ("WHITE", "white")],
                 "Its names in their team's color, or all white, as\nCustom Edition.", None),
            ]),
            # (this machine's part in another's game: port/linux/game/map_share.c;
            # the browser's maps come from the site)
            ("map_sharing", "MAP SHARING",
             "Downloading Custom Edition maps and MCC packages\nyou do not have, and helping send them.", [
                ("DOWNLOAD MAPS:", "network.map_download", ON_OFF,
                 "Allow shared map downloads. CE uses players; MCC\nuses the host and asks before downloading.",
                 None),
                ("STEAM DISCOVERY:", "game.workshop_maps", ON_OFF,
                 "Find installed Halo CE Workshop maps on this PC.\nLocal MCC packages take precedence.", "desktop"),
                ("CAMPAIGN MISSIONS:", "game.mcc_campaigns", ON_OFF,
                 "Use MCC campaign metadata for mission order and\nprogression. Online, the host chooses the next map.", None),
                ("COLLECTION FOLDERS:", "game.mcc_collections", ON_OFF,
                 "Group installed MCC packages using the bundled\ncollection list. Works without Steam.", None),
                ("HELP SEND MAPS:", "network.map_seed", ON_OFF,
                 "In another's game, send its map to players who\njoin without it, as a torrent's peers do.", None),
                ("UPLOAD LIMIT:", "network.map_seed_upload",
                 [(f"{kb} KB/S" if kb < 1024 else f"{kb // 1024} MB/S", str(kb)) for kb in (64, 128, 256, 512, 1024,
                                                                                         2048, 4096, 8192, 10240)],
                 "The most you send of maps to other players, so\nthat the game keeps the rest of your upload.", None),
                # (OpenCE's: zlib on shared maps' blocks when both ends have
                # it, map_share.c and mcc_share.c)
                ("COMPRESS TRANSFERS:", "network.map_share_compress", ON_OFF,
                 "Compress shared CE and MCC map transfers to\nreduce download size and transfer time.", None),
                # (OpenCE's Steam Workshop, Android's: signing in with Steam
                # and downloading MCC content, a screen of its own,
                # _steam_workshop)
                _screen_link("STEAM WORKSHOP", "network_setup/steam_workshop",
                             "Sign in with Steam to download MCC's shared files\nand Halo 1 Workshop maps into mcc_maps.",
                             "android"),
            ], "desktop android"),
            # (port/linux/game/text_filter.c: words hidden in what other
            # players, maps and mods show, each group from a severity of Surge
            # AI's on, port/assets/text_filter)
            ("streamer", "STREAMER MODE", "Hide offensive words in names and text from\nother players, maps and mods.",
             "STREAMER_ROWS"),
            # (OpenCE's: menu_functions.c's lobby_browser_update. Where its
            # games come from (network.listings, master_list.c), the Filters
            # screen's settings and its order; the master servers that
            # answered, shown, not set: a row with no values, its value's
            # text, menu_functions.c's master_servers_show, with Network
            # Setup's words)
            ("server_browser", "SERVER BROWSER",
             "What the Server Browser lists and its order: the\nsame settings as its Filters screen.", [
                ("LISTS:", "network.listings",
                 [("ALL GAMES", "both"), ("DEDICATED", "masters"), ("P2P GAMES", "brokers")],
                 "The master servers' dedicated servers, the games\nplayers host (through the brokers), or all of them.",
                 None),
                ("SHOW EMPTY SERVERS:", "network.browser_show_empty", YES_NO, "List games no one is playing yet.", None),
                ("SHOW FULL SERVERS:", "network.browser_show_full", YES_NO, "List games with no room left.", None),
                ("SHOW MISSING MAPS:", "network.browser_maps",
                 [("NO", "no"), ("YES", "yes"), ("IF DOWNLOADABLE", "downloadable")],
                 "List games on maps you do not have: IF\nDOWNLOADABLE, those Map Sharing can download.", None),
                # (a column title chosen again writes the order reversed, "-players": the row shows its order's
                # word, menu_functions.c's setting_value_index, and writes it again only if another is chosen.
                # The PING column's order is the menus' own, not written)
                ("SORT BY:", "network.browser_sort",
                 [("PLAYERS", "players"), ("DEDICATED FIRST", "dedicated"), ("NAME", "name"), ("MAP", "map"),
                  ("GAME TYPE", "type"), ("LOCKED FIRST", "locked")],
                 "The list's order. Its column titles sort it too;\nchoosing one again reverses it.", None),
                ("MASTER SERVERS:", "network.masters_file", None,
                 "The master servers (masters.txt) that answered\nwhen the Server Browser last asked.", None,
                 "master_servers"),
            ]),
            ("privacy", "PRIVACY", "What stats and reports are sent.", [
                ("HOSTED GAME STATS:", "network.report_hosted_games", ON_OFF,
                 "Send stats of games you host to the game list.", NOT_CONSOLE),
                ("DELTA STATS:", "network.report_events", ON_OFF,
                 "Record games you host for Delta match pages.", NOT_CONSOLE),
                ("JOINED GAME STATS:", "network.report_joined_games", ON_OFF,
                 "Add games you join to your game list profile.", NOT_CONSOLE),
                ("CRASH REPORTS:", "crash_reports.upload", [("ASK", "ask"), ("YES", "yes"), ("NO", "no")],
                 "Send crash reports to the developers.", "desktop"),
                ("DISCORD STATUS:", "discord.presence", [("FULL", "full"), ("MINIMAL", "minimal"), ("OFF", "off")],
                 "Choose what your Discord status shows.", "desktop"),
                ("DISCORD SERVER NAME:", "discord.show_server_name", [("SHOW", "true"), ("HIDE", "false")],
                 "Show the game's name on Discord.", "desktop"),
                ("DISCORD INVITES:", "discord.show_join", ON_OFF,
                 "Let Discord friends join your public game.", "desktop"),
                # (OpenCE's Discord account at the master servers: a screen of
                # its own, network_setup/discord_account)
                _screen_link("DISCORD ACCOUNT", "network_setup/discord_account",
                             "Link a Discord account, which lets you join\nservers that block VPNs while you use one.",
                             NOT_CONSOLE),
            ]),
        ],
        # (SERVER BROWSER's MASTER SERVERS row's words: menu_functions.c's
        # master_servers_show)
        "words": ["OF", "NONE LISTED", "NOT ASKED YET", "OFF"],
    },
    # OpenCE's Gamepads' screen, which Controls Setup's controller settings
    # open (CONTROLLER_LINKS): BUTTON REMAPPING, each player's buttons
    # (_controller_screen; its rows are its own). (Its BUTTON APPEARANCE is
    # left out: ChupathingyCE's BUTTON STYLE, Interface's, in its place)
    CONTROLLER_REMAPPING: {
        "screen": "controller_remapping_screen", "spacing": 30,
        "dynamic_help": True, "help_top": 320, "help_height": 90,
        "header": ("header_profile_controller_setting", f"{PE}/controller_edit/header_profile_controller_setting"),
        "rows": [],
    },
}

# the screens a row of a list opens (_screen_link), each an ordinary
# settings screen with the same pending edits, Defaults, OK and Cancel:
# OpenCE's, which a nested list cannot be (a renderer's patterns, a screen
# of the game's own text): Network Setup's PRIVACY Discord Account.


# the controller's sticks' dead zones (port/linux/src/xinput_sdl.c's
# halo_stick_dead_range): OpenCE's screen of its own, config.toml's, for
# every profile; Controls Setup's controller settings open it
# (CONTROLLER_LINKS). The game's own, about 27%, first, then 0% to 50% in
# steps of 5.
DEAD_ZONES = [("DEFAULT", "-1")] + [(f"{percent}%", str(percent)) for percent in range(0, 51, 5)]
SCREENS["dead_zones"] = {
    "screen": "dead_zone_settings_screen", "spacing": 30,
    "header": ("header_profile_controller_setting", f"{PE}/controller_edit/header_profile_controller_setting"),
    "rows": [
        ("LEFT STICK:", "input.left_stick_dead_zone", DEAD_ZONES,
         "How far the left stick moves before you move.\nDefault: the game's own, 27%.", None),
        ("RIGHT STICK:", "input.right_stick_dead_zone", DEAD_ZONES,
         "How far the right stick moves before the view\nturns. Default: the game's own, 27%.", None),
    ],
}

# Network Setup's Discord account (port/linux/src/player_link.c): the account
# linked at the master servers (masters.txt's, up to 4), which a dedicated
# server that blocks VPNs lets in from one when it is listed by the master the
# account is linked with. A row a master: its state; LINK WITH MASTER n opens
# that master's page in the browser (on OK; the master a refusing server needs
# is chosen already), UNLINK ALL forgets the account (link.action is no
# setting of config.toml's: menu_functions.c's setting_write does it). The
# rows' text: menu_functions.c's discord_account_show, its words
SCREENS["network_setup/discord_account"] = {
    "screen": "discord_account_settings_screen", "header": SCREENS["network_setup"]["header"], "spacing": 30,
    "rows": [
        ("DISCORD ACCOUNT:", "network.link_share", None,
         "The Discord account linked to this game, and with\nhow many of the master servers.", None,
         "discord_account"),
        *[(f"MASTER {n}:", "network.masters_file", None,
           "A master server (masters.txt) and the account\nlinked with it: a server it lists lets it in.", None,
           f"link_master_{n}") for n in range(1, 5)],
        ("LINK:", "link.action",
         [("NO CHANGE", "none")] + [(f"WITH MASTER {n}", f"link_{n}") for n in range(1, 5)] +
         [("UNLINK ALL", "unlink")],
         "WITH MASTER n opens that master's page in the\nbrowser (on OK). UNLINK ALL forgets the account.", None,
         "link_action"),
        ("SHOW TO SERVERS:", "network.link_share",
         [("WHEN ASKED", "when_needed"), ("ALWAYS", "always"), ("NEVER", "never")],
         "Which servers see your Discord account: WHEN\nASKED, those that block VPNs, joined from one.", None),
    ],
    "words": ["NOT LINKED", "LINKED AS", "WAITING: CODE", "REVOKED", "EXPIRED:", "OF", "A SERVER NEEDS IT", "NONE"],
}

# streamer mode's rows (STREAMER MODE, the views' "STREAMER_ROWS"): each
# group of words hidden from a severity on
STREAMER_LEVELS = [("OFF", "off"), ("SEVERE", "severe"), ("STRONG AND WORSE", "strong"), ("MILD AND WORSE", "mild")]
STREAMER_ROWS = [
    # (a key of its own: CHAT's chat.enabled is op_enabled in the same screen)
    ("HIDE WORDS:", "streamer.enabled", ON_OFF,
     "Hide offensive words in names and text from\nother players, maps and mods, as stars.", None,
     "streamer_enabled"),
    ("CENSOR SLURS:", "streamer.slurs", STREAMER_LEVELS,
     "Slurs about race, sexuality, gender and\ndisability.", None),
    ("CENSOR SWEARING:", "streamer.swearing", STREAMER_LEVELS,
     "Swearing and sexual words (STRONG AND WORSE\nleaves the mildest showing).", None),
    ("CENSOR INSULTS:", "streamer.insults", STREAMER_LEVELS,
     "Name-calling and insults that are not slurs.", None),
]
SCREENS["network_setup"]["views"] = [view if view[3] != "STREAMER_ROWS" else (*view[:3], STREAMER_ROWS)
                                     for view in SCREENS["network_setup"]["views"]]

# Network Setup in a game (the pause menu's SETTINGS: port/linux/game/
# menu_tags.c's pause_network_patch): its nested lists alone, without the
# rows that would drop the game (internet play) or are for the main menu
# (the router, the clipboard, the updates), and the multiplayer HUD's rows
# of Video Setup's INTERFACE
_network_views = {view[0]: view for view in SCREENS["network_setup"]["views"]}
_hud_settings = ("display.player_names", "display.player_name_scale", "display.scoreboard_team_layout",
                 "display.scoreboard_background", "display.time_remaining", "audio.talking_timer",
                 "audio.timer_volume")
SCREENS["network_setup/in_game"] = {
    "screen": "in_game_network_settings_screen", "header": SCREENS["network_setup"]["header"], "spacing": 30,
    "rows": [],
    "views": [
        _network_views["chat"],
        ("multiplayer_hud", "MULTIPLAYER HUD", "Players' names above their heads, the\nscoreboard and the talking timer.",
         [row for view in SCREENS["video_settings"]["views"] for row in view[3] if row[1] in _hud_settings]),
        # (without OpenCE's Steam Workshop, which is the main menu's: its
        # sign-in and downloads are not for the middle of a game)
        (*_network_views["map_sharing"][:3],
         [row for row in _network_views["map_sharing"][3] if row[1] != f"{SCREEN_LINK}network_setup/steam_workshop"],
         *_network_views["map_sharing"][4:]),
        _network_views["streamer"],
    ],
}

# the Controls screen's device settings (CONTROLS_SCREEN): the mouse's
# (config.toml's), and the controller's (the profile's; its button layout is
# the BUTTON LAYOUT row of Controller Buttons' list, CONTROLLER_PRESETS)
MOUSE_ROWS = [
    ("HORIZONTAL SENSITIVITY:", "input.mouse_sensitivity", SENSITIVITIES,
     "Adjust the horizontal look sensitivity.", NOT_CONSOLE),
    ("VERTICAL SENSITIVITY:", "input.mouse_vertical_sensitivity", [("SAME", "0")] + SENSITIVITIES,
     "Adjust the vertical look sensitivity.", NOT_CONSOLE),
    ("INVERT VERTICAL AXIS:", "input.invert_mouse", YES_NO,
     "Moving the mouse forward looks down.", NOT_CONSOLE),
    ("AIM ASSIST:", "input.mouse_aim_assist", ON_OFF,
     "Use controller aim assist with the mouse.", NOT_CONSOLE),
    ("ZOOM SENSITIVITY:", "input.mouse_zoom_sensitivity", ZOOM_SENSITIVITIES,
     "How fast the mouse turns while zoomed in.", NOT_CONSOLE),
    # (OpenCE's Mouse Setup's: port/linux/src/sdl_platform.c's
    # menu_cursor_size; last, as the other platforms have no row in its place)
    ("MENU CURSOR:", "display.menu_cursor",
     [("OFF", "off"), ("SMALL", "small"), ("MEDIUM", "medium"), ("LARGE", "large"),
      ("EXTRA LARGE", "extra_large")],
     "The menus' blue arrow for the mouse, and its size;\nOff shows the system's pointer.", "desktop"),
]
GAMEPAD_ROWS = [
    ("LOOK SENSITIVITY:", "profile.look_sensitivity", [(str(step), str(step)) for step in range(1, 11)],
     "Adjust the look sensitivity.", None),
    ("ZOOM SENSITIVITY:", "input.stick_zoom_sensitivity", ZOOM_SENSITIVITIES,
     "How fast the stick turns while zoomed in.", None),
    ("INVERT LOOK:", "profile.invert_look", YES_NO, "Pushing the right stick up looks down.", None),
    ("INVERT FLIGHT:", "profile.flight_inversion", YES_NO,
     "Pushing up flies down in flying vehicles.", None),
    ("AUTO-CENTER LOOK:", "profile.autocenter", YES_NO,
     "Level the view while walking.", None),
    ("STICK LAYOUT:", "profile.joystick_preset",
     [("DEFAULT", "0"), ("SOUTHPAW", "1"), ("LEGACY", "2"), ("LEGACY SOUTHPAW", "3")],
     "Change the thumbstick layout.", None),
    ("VIBRATION:", "profile.vibration", ON_OFF, "Rumble the controller.", None),
    ("IN-GAME HELP:", "profile.ingame_help", ON_OFF, "Show control hints during play.", None),
]
# (after them: OpenCE's Gamepads' rows that open its screens, as its
# categories did; not on the consoles, which have neither)
CONTROLLER_LINKS = [
    _screen_link("BUTTON REMAPPING", CONTROLLER_REMAPPING,
                 "Custom button layouts for P1-P4.\nUse / Reload stays combined.", NOT_CONSOLE),
    _screen_link("STICK DEAD ZONES", "dead_zones", "How far each stick moves before it does\nanything.",
                 NOT_CONSOLE),
]

# the controller's GYRO page (gyro aiming: port/linux/src/gyro_aim.c, the
# input.gyro_* settings), the desktop's and Android's. The Switch's port has
# its own page (its tools/switch_menus.py adds GYRO to CONTROLLER_PAGES and
# its rows), so this one is left out when CONTROLLER_PAGES has GYRO already
GYRO_SENSITIVITIES = [(f"{value:g}", f"{value:g}") for value in
                      (0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3, 4, 5, 6, 7, 8, 9, 10)]
GYRO_DEADZONES = [("OFF", "0")] + [(f"{value:g}", f"{value:g}") for value in (0.25, 0.5, 0.75, 1, 1.5, 2, 3, 5, 10)]
GYRO_PLATFORMS = "desktop android"
GYRO_ROWS = [
    ("GYRO AIM:", "input.gyro_aim", ON_OFF + [("ONLY ON ZOOM", "zoom")],
     "Turn the view with the gyroscope.", GYRO_PLATFORMS),
    ("HORIZONTAL SENSITIVITY:", "input.gyro_sensitivity_horizontal", GYRO_SENSITIVITIES,
     "How far the view turns left and right.", GYRO_PLATFORMS),
    ("VERTICAL SENSITIVITY:", "input.gyro_sensitivity_vertical", GYRO_SENSITIVITIES,
     "How far the view turns up and down.", GYRO_PLATFORMS),
    ("HORIZONTAL AXIS:", "input.gyro_horizontal_axis", [("YAW", "yaw"), ("ROLL", "roll")],
     "Turn the controller, or tilt it like a wheel.", GYRO_PLATFORMS),
    ("INVERT HORIZONTAL:", "input.gyro_invert_horizontal", YES_NO,
     "Turning it right looks left.", GYRO_PLATFORMS),
    ("INVERT VERTICAL:", "input.gyro_invert_vertical", YES_NO,
     "Tilting it up looks down.", GYRO_PLATFORMS),
    ("DEADZONE:", "input.gyro_deadzone", GYRO_DEADZONES,
     "Ignore motion slower than this, in degrees a second.", GYRO_PLATFORMS),
]

# Controls Setup: the keyboard and mouse's actions, in groups (the order of
# port/linux/game/menu_functions.c's table of them: COMMUNICATION's are the
# voice and text chat's keys), then the mouse's settings (MOUSE_ROWS) in the
# same list (menu_functions.c's CONTROL_GROUP_MOUSE)
CONTROL_GROUPS = ["MOVEMENT", "WEAPONS", "ACTIONS", "COMMUNICATION", "MOUSE"]
CONTROL_ROWS = 9

# the settings whose rows have the wider spinner (a device's name, streamer
# mode's levels)
WIDE_SETTINGS = {"audio.output_device", "audio.input_device", "streamer.slurs", "streamer.swearing",
                 "streamer.insults", "network.listings", "network.browser_maps", "network.browser_sort"}

# Teamplay Options' rows of the port's (_teamplay_options_extras): the
# gametype's FORCE TEAM SPAWNS, then the host's voice chat and vote kicks;
# each row's key, its label, its choices' words (menu_functions.c's
# gametype_options give their values) and their helps
TEAMPLAY_EDIT = "main_menu/settings_select/multiplayer_setup/teamplay_options_edit"
VOICE_QUALITIES = (8, 12, 16, 24, 32, 48, 64)
# (the rows' step: closer than the PC's 30px, so that all of Server Setup's
# fit above the help text, which moves down to TEAMPLAY_HELP_TOP)
TEAMPLAY_STEP = 26
TEAMPLAY_HELP_TOP = 351
# (game_engine.c's game_engine_force_team_spawns: the gametype's own, so
# shown in Edit Gametypes' copy too, and not on Server Setup's VOICE OPTIONS)
TEAMPLAY_GAMETYPE_ROWS = [
    ("force_team_spawns", "FORCE TEAM SPAWNS:", ["OFF", "ON"], [
        "Players will spawn at any spawn point the\\ngametype allows.",
        "Players will only spawn at their own team's\\nCapture the Flag spawn points.",
    ]),
]
TEAMPLAY_ROWS = [
    # (port, this fork: ChupathingyCE's voice chat on or off, network.voice; the
    # browser build's OpenCE's, network.voice_mode: menu_functions.c)
    ("voice_mode", "VOICE CHAT:", ["ON", "OFF"], [
        "Players may talk in the game, on the channels\\nthey choose: party, team or near.",
        "No voice chat during the game.",
    ]),
    ("voice_lobby", "LOBBY VOICE CHAT:", ["ON", "OFF"], [
        "Everyone hears everyone in the lobby, before and\\nafter the game.",
        "No voice chat in the lobby.",
    ]),
    ("voice_kbps", "VOICE QUALITY:", [f"{kbps} KBPS" for kbps in VOICE_QUALITIES],
     [f"Voices at {kbps} kilobits a second, in the lobby\\nand in the game." for kbps in VOICE_QUALITIES]),
    ("voice_proximity", "VOICE NEAR DISTANCE:", ["15 M", "30 M", "45 M", "60 M", "90 M", "150 M"],
     [f"Players {metres} metres apart or less are near\\nfor voice chat." for metres in (15, 30, 45, 60, 90, 150)]),
    # (network_votekick.c)
    ("votekick", "VOTE KICK:", ["ON", "OFF"], [
        "Players can vote to kick a player, from the\\nscoreboard.",
        "Players cannot vote to kick anyone.",
    ]),
    # (network_chat.c: one row for the chat and its links, as Teamplay
    # Options has room for one more)
    ("text_chat", "TEXT CHAT:", ["ON", "WITH LINKS", "OFF"], [
        "Players can type to each other; lines with links\\nare refused.",
        "Players can type to each other, links too.",
        "No text chat in the game.",
    ]),
]
# (Teamplay Options' rows of the port's, in order)
TEAMPLAY_EXTRA_ROWS = TEAMPLAY_GAMETYPE_ROWS + TEAMPLAY_ROWS

# the profile menu's words for what its items now open
STRING_OVERRIDES = {
    f"{PE}/profile_edit_descriptions": [
        "Rename this profile.\\n\\n\\nProfile:",
        "Change the current profile's\\nfree-for-all multiplayer color.\\n\\nProfile:",
        "Change the keyboard, mouse\\nand controller settings.\\n\\nProfile:",
        "Adjust the video and\\ninterface settings.\\n\\nProfile:",
        "Adjust the audio settings.\\n\\n\\nProfile:",
        "Adjust the network, chat\\nand privacy settings.\\n\\nProfile:",
        "About Chupathingy.\\n\\n\\nProfile:",
    ],
}


def attributes(pairs: list) -> str:
    return "".join(f" {key}={quoteattr(str(value))}" for key, value in pairs if value is not None)


def _widget(name: str, pairs: list, inner: list) -> list:
    return [f"\t<widget{attributes([('name', name)] + pairs)}>", *[f"\t\t{line}" for line in inner], "\t</widget>"]


def _strings(name: str, texts: list) -> list:
    return [f"\t<strings{attributes([('name', name)])}>",
            *[f"\t\t<string{attributes([('text', text)])}/>" for text in texts], "\t</strings>"]


def _button(name: str, caption: int, handlers: list) -> list:
    pairs = [("type", "text"), ("width", 128), ("height", 24), ("bitmap", "bitmaps/text_button_background"),
             ("string_list", "strings/common_button_captions"), ("string_index", caption), ("font", "ui\\small_ui"),
             ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)]
    return _widget(name, pairs, handlers + ['<on event="left_mouse" run="mouse emit accept event"/>'])


def _screen(folder: str, spec: dict, rows: list, list_inputs: list, list_handlers: list, extra: list,
            screen_children=()) -> list:
    """a screen: its header, the list of rows (with the help line as its
    description), and the buttons"""
    base = folder if folder.startswith("main_menu/") else f"{PE}/{folder}"
    header, header_bitmap = spec["header"]
    lines = []
    lines += _widget(f"{base}/{spec['screen']}",
                     [("width", 640), ("height", 480), ("flags", "pass_unhandled_to_focused_child pause_game"),
                      ("bitmap", "bitmaps/gradient")],
                     [*_back_handlers(spec),
                      f'<child{attributes([("widget", f"{base}/{header}")])}/>',
                      f'<child{attributes([("widget", f"{base}/options_menu")])}/>', *screen_children])
    lines += _widget(f"{base}/{header}", [("controller", 1), ("left", 35), ("top", 11), ("width", 605), ("height", 59),
                                          ("bitmap", header_bitmap)], [])
    # (a help of its own text, set by its screen's function: help_text)
    lines += _widget(f"{base}/help", [("type", "text"), ("controller", 1), ("left", 68),
                                      ("top", spec.get("help_top", 350)), ("width", 482),
                                      ("height", spec.get("help_height", 60)),
                                      ("string_list", None if spec.get("help_text") or spec.get("dynamic_help")
                                       else f"{base}/help_strings"),
                                      ("font", spec.get("help_font", "ui\\large_ui")), ("color", "#FFFFFFFF")], [])
    children = [f'<data input="{name}"/>' for name in list_inputs] + list_handlers
    # (each row: its widget, platform, and the place it is in, else the next)
    for index, (row, platform, *place) in enumerate(rows):
        y = 73 + (place[0] if place else index) * spec["spacing"]
        children.append(f'<child{attributes([("widget", row), ("x", 54), ("y", y), ("platform", platform)])}/>')
    children.append(f'<child{attributes([("widget", f"{base}/button_bar"), ("y", 414)])}/>')
    lines += _widget(f"{base}/options_menu",
                     [("type", "column_list"), ("width", 640), ("height", 480),
                      ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                      ("description", f"{base}/help")], children)
    buttons = [f'<child{attributes([("widget", f"{base}/button_defaults"), ("y", 1)])}/>']
    buttons += [f'<child{attributes([("widget", f"{base}/button_ok"), ("x", 380), ("y", 1)])}/>',
                '<child widget="common_button_cancel" x="510" y="1"/>']
    lines += _widget(f"{base}/button_bar",
                     [("type", "column_list"), ("width", 640), ("height", 28),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")], buttons)
    lines += extra
    return lines


def _back_handlers(spec: dict) -> list:
    """a screen's B and Back: back, or with VIEWS out of the nested list
    first (menu_functions.c's "port settings back")"""
    if spec.get("views"):
        return ['<on event="b" run="port settings back"/>', '<on event="back" run="port settings back"/>']
    return ['<on event="b" back="true"/>', '<on event="back" back="true"/>']


# A screen's VIEWS ("views": (name, label, help, rows)) are nested lists in
# the same screen: a row of its list (op_link_<name>, its label alone) opens
# one, and B goes back out of it (port/linux/game/menu_functions.c's "port
# settings view" and "port settings back"). Each list's rows follow a mark,
# an empty widget named view_<name> (view_main for the screen's own rows);
# rows before any mark are in every list, and a mark of two names
# (view_gamepad_buttons) is in both. menu_functions.c shows the rows of the
# list open, in the places their list gives them, and hides the rest. A row
# of a list can also open a screen of its own (_screen_link: OpenCE's that a
# nested list cannot be), op_<the screen's folder's last name>, as OpenCE's
# categories' rows are named.


def _row_key(row: tuple) -> str:
    label, setting, choices, _, platform, *named = row
    if named:
        return named[0]
    if setting.startswith(SCREEN_LINK):
        return setting.rsplit("/", 1)[-1]
    return setting.split(".", 1)[1]


def _placed(platform, members: list, places: dict) -> list:
    """a row's places ((platform, place)): one for its platforms where they
    have it in the same place (the row's platform), else one for each place,
    with the platforms whose place it is (None: all of PLATFORMS)"""
    groups = {}
    for name in members:
        groups.setdefault(places[name], []).append(name)
    if len(groups) == 1:
        return [(platform, places[members[0]])]
    return [(" ".join(names) if len(names) < len(PLATFORMS) else None, place) for place, names in groups.items()]


def _layout(spec: dict) -> list:
    """the list's children in order: ("mark", view), ("row", row, key,
    places, label index) or ("link", view, key, places, label index), with
    places as _placed's; and the labels and helps by label index. Each
    platform's rows are in places of their own, so that a row for other
    platforms leaves no gap; a row of same_place is in the place of the row
    before it on the platforms that row is for"""
    entries, labels, helps = [], [], []
    same = spec.get("same_place", ())
    # (rows written but placed on no page: their strings keep their places)
    unplaced = spec.get("unplaced", ())

    def add(rows: list) -> dict:
        places = {name: -1 for name in PLATFORMS}
        previous = set()
        for row in rows:
            key = _row_key(row)
            if row[1] in unplaced:
                entries.append(("unplaced", row, key, [], len(labels)))
                labels.append(row[0])
                helps.append(row[3])
                continue
            members = row[4].split() if row[4] else list(PLATFORMS)
            shares = row[1] in same or key in same
            for name in members:
                if not shares or name not in previous:
                    places[name] += 1
            previous = previous | set(members) if shares else set(members)
            entries.append(("row", row, key, _placed(row[4], members, places), len(labels)))
            labels.append(row[0])
            helps.append(row[3])
        return places

    views = spec.get("views", [])
    if views:
        entries.append(("mark", "main"))
    places = add(spec["rows"])
    for view, label, help_text, _, *platform in views:
        members = platform[0].split() if platform else list(PLATFORMS)
        for name in members:
            places[name] += 1
        entries.append(("link", view, f"link_{view}", _placed(platform[0] if platform else None, members, places),
                        len(labels)))
        labels.append(label)
        helps.append(help_text)
    for view, _, _, rows, *_ in views:
        entries.append(("mark", view))
        add(rows)
    return entries, labels, helps


def _setting_row(base: str, row: tuple, key: str, label_index: int) -> list:
    """a setting's row: its label and its spinner (WIDE_SETTINGS', wider:
    a device's name, as Server Setup's co-op rows' are; a controller's
    button styles', wider still)"""
    label, setting, choices, _, platform, *_ = row
    if setting.startswith(SCREEN_LINK):
        return _screen_link_row(base, row, key, label_index)
    wide = setting in WIDE_SETTINGS
    # (a row with no values shows its value, set by the game: its text; a
    # wide one, WIDE_VALUES', a short label and a long value in the small
    # font)
    if choices is None:
        wide_value = key in WIDE_VALUES
        label_width, value_x, value_width = (130, 130, 382) if wide_value else (300, 286, 212)
        lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
                                             ("flags", "pass_unhandled_to_focused_child"),
                                             ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF"),
                                             ("platform", platform)],
                        [f'<child{attributes([("widget", f"{base}/{key}_label")])}/>',
                         f'<child{attributes([("widget", f"{base}/{key}_value"), ("x", value_x), ("y", 1)])}/>'])
        lines += _widget(f"{base}/{key}_label",
                         [("type", "text"), ("controller", 1), ("width", label_width), ("height", 22),
                          ("string_list", f"{base}/labels"), ("string_index", label_index), ("font", "ui\\large_ui"),
                          ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
        lines += _widget(f"{base}/{key}_value",
                         [("type", "text"), ("controller", 1), ("width", value_width), ("height", 22),
                          ("font", "ui\\small_ui" if wide_value else "ui\\large_ui"), ("color", "#FF2896FF"),
                          ("align", "left" if wide_value else "center"), ("text_y", 5 if wide_value else 1),
                          ("text_flags", "no_focus_test")], [])
        return lines
    # (a button style's or the bumpers': the widest spinner, and BUTTON
    # STYLE's label the game's own text, "BUTTON STYLE (P<n>):", with no
    # string list that would write over it; its string index still gives
    # its help: controller_button_menu.inl)
    controller_style = setting.startswith("display.hud_button_style")
    widest = controller_style or setting == "display.hud_bumper_style"
    spinner_x, spinner_width, footer = ((240, 252, "7 254 19 260") if widest else
                                        (286, 206, "7 208 19 214") if wide else (320, 147, "7 150 19 156"))
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF"),
                                         ("platform", platform)],
                    [f'<child{attributes([("widget", f"{base}/{key}_label")])}/>',
                     f'<child{attributes([("widget", f"{base}/{key}_spinner"), ("x", spinner_x), ("y", 1)])}/>'])
    lines += _widget(f"{base}/{key}_label",
                     [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                      ("string_list", None if controller_style else f"{base}/labels"), ("string_index", label_index),
                      ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    lines += _widget(f"{base}/{key}_spinner",
                     [("type", "spinner"), ("left", None if wide else 3), ("top", 2), ("width", spinner_width),
                      ("height", 20), ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                      ("strings", "|".join(shown for shown, _ in choices)), ("setting", setting),
                      ("values", "|".join(value for _, value in choices)), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4 if wide else 1),
                      ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                      ("header_bounds", "7 -13 19 -7" if wide else "7 -6 19 0"),
                      ("footer_bounds", footer)],
                     ['<on event="created" run="port setting load"/>'])
    return lines


def _screen_link_row(base: str, row: tuple, key: str, label_index: int) -> list:
    """a row that opens a screen of its own (_screen_link): its label alone,
    as a nested list's row (_link_row), A opening the screen"""
    label, setting, _, _, platform, *_ = row
    folder = setting[len(SCREEN_LINK):]
    target = f"{PE}/{folder}/{(SCREENS.get(folder) or CUSTOM_SCREENS[folder])['screen']}"
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF"),
                                         ("platform", platform)],
                    # (OpenCE's "port settings keep": the screen's changes kept
                    # while its page is open, for its OK or Cancel on the way back)
                    [f'<on event="a" run="port settings keep" open="{target}"/>',
                     f'<on event="start" run="port settings keep" open="{target}"/>',
                     '<on event="left_mouse" run="mouse emit accept event"/>',
                     f'<child{attributes([("widget", f"{base}/{key}_label")])}/>'])
    lines += _widget(f"{base}/{key}_label",
                     [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                      ("string_list", f"{base}/labels"), ("string_index", label_index), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    return lines


def _action_row(base: str, row: Action, key: str, label_index: int) -> list:
    """an Action's row: its label, and its value (a text of its own, which
    its function sets)"""
    label, _, run, _, platform, *_ = row
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF"),
                                         ("platform", platform)],
                    [f'<on event="a" run="{run}"/>', f'<on event="start" run="{run}"/>',
                     '<on event="left_mouse" run="mouse emit accept event"/>',
                     f'<child{attributes([("widget", f"{base}/{key}_label")])}/>',
                     f'<child{attributes([("widget", f"{base}/{key}_value"), ("x", 320), ("y", 1)])}/>'])
    lines += _widget(f"{base}/{key}_label",
                     [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                      ("string_list", f"{base}/labels"), ("string_index", label_index), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    lines += _widget(f"{base}/{key}_value",
                     [("type", "text"), ("controller", 1), ("width", 170), ("height", 22), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3), ("text_flags", "no_focus_test")], [])
    return lines


# the nested lists whose row shows a value beside its label, what is set in
# it (a text menu_functions.c sets: MODERN LIGHTING's, lighting_link_show)
VALUED_LINKS = {"lighting"}


def _link_row(base: str, key: str, label_index: int, platform=None, valued: bool = False) -> list:
    """a row that opens a nested list (VIEWS): its label alone, or with
    valued its value too"""
    children = [f'<child{attributes([("widget", f"{base}/{key}_label")])}/>']
    if valued:
        children.append(f'<child{attributes([("widget", f"{base}/{key}_value"), ("x", 320), ("y", 1)])}/>')
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF"),
                                         ("platform", platform)],
                    ['<on event="a" run="port settings view"/>', '<on event="start" run="port settings view"/>',
                     '<on event="left_mouse" run="mouse emit accept event"/>'] + children)
    if valued:
        lines += _widget(f"{base}/{key}_value",
                         [("type", "text"), ("controller", 1), ("width", 170), ("height", 22), ("font", "ui\\large_ui"),
                          ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3), ("text_flags", "no_focus_test")],
                         [])
    lines += _widget(f"{base}/{key}_label",
                     [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                      ("string_list", f"{base}/labels"), ("string_index", label_index), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    return lines


def _mark(base: str, view: str) -> list:
    return _widget(f"{base}/view_{view}", [("width", 1), ("height", 1)], [])


def _on_console(platform) -> bool:
    return platform is None or CONSOLE in platform.split()


def _off_console(platform) -> str:
    """the platform's names but the consoles'"""
    if platform is None:
        return NOT_CONSOLE
    return " ".join(name for name in platform.split() if name != CONSOLE)


def _console_places(rows: list) -> list:
    """a list's children ((widget, platform, place)) with the consoles'
    rows packed. A row is in the views its mark names (view_<name>[_<name>],
    the mark before it; before any mark, in every view: menu_functions.c's
    views_show). In the first view a row is in, the places its rows take
    that the consoles show none in are empty there, and a row the consoles
    show moves up by those above it, as a second child of the same widget
    on "console" (the first, then, on the other platforms alone). With no
    row left out on the consoles, the children are as they were."""
    marks = [row[0].rsplit("/", 1)[-1] for row in rows]
    # (a list without marks is one view)
    every = {view for mark in marks if mark.startswith("view_") for view in mark[5:].split("_")} or {"main"}
    views, mark = [], None
    for name in marks:
        if name.startswith("view_"):
            mark = name[5:].split("_")
        views.append(mark if mark is not None else sorted(every))
    packed = []
    for index, (widget, platform, place) in enumerate(rows):
        if marks[index].startswith("view_") or not views[index]:
            packed.append((widget, platform, place))
            continue
        view = views[index][0]
        part = [row for other, row in enumerate(rows)
                if not marks[other].startswith("view_") and view in views[other]]
        taken = {other_place for _, _, other_place in part}
        shown = {other_place for _, other_platform, other_place in part if _on_console(other_platform)}
        higher = sum(1 for empty in taken - shown if empty < place)
        if higher and _on_console(platform):
            # (a row on the consoles alone has no other child)
            if _off_console(platform):
                packed.append((widget, _off_console(platform), place))
            packed.append((widget, CONSOLE, place - higher))
        else:
            packed.append((widget, platform, place))
    return packed


def _setting_rows(base: str, spec: dict) -> tuple:
    """a settings screen's list children ((widget, platform, place)) and
    the widgets of its rows, labels and helps"""
    entries, labels, helps = _layout(spec)
    rows, extra = [], []
    for entry in entries:
        if entry[0] == "mark":
            # (a list that scrolls has its mark at the last place whose row
            # ends above the help line: the window's bottom, menu_functions.c's
            # views_scroll; the marks are not drawn)
            # (this fork: every mark, as menu_functions.c's "main" is
            # every screen's own list, which scrolls only where it is longer)
            place = (spec.get("help_top", 350) - 28 - 73) // spec["spacing"]
            rows.append((f"{base}/view_{entry[1]}", None, place))
            extra += _mark(base, entry[1])
        elif entry[0] == "link":
            _, view, key, places, label_index = entry
            platforms = [platform for view_entry in spec["views"] if view_entry[0] == view
                         for platform in view_entry[4:]]
            rows += [(f"{base}/op_{key}", platform, place) for platform, place in places]
            extra += _link_row(base, key, label_index, platforms[0] if platforms else None,
                                view in VALUED_LINKS)
        elif entry[0] == "unplaced":
            # (written, so that its strings stay, but placed on no page)
            _, row, key, _, label_index = entry
            extra += _setting_row(base, row, key, label_index)
        else:
            _, row, key, places, label_index = entry
            rows += [(f"{base}/op_{key}", platform, place) for platform, place in places]
            if isinstance(row, Action):
                extra += _action_row(base, row, key, label_index)
            else:
                extra += _setting_row(base, row, key, label_index)
    # (the help of the row whose label is string n is n + 1: the buttons' is 0)
    strings = _strings(f"{base}/labels", labels)
    strings += _strings(f"{base}/help_strings", [""] + [text.replace("\n", "\\n") for text in helps])
    # (the words the game shows in a row of no values, its screen's: "words")
    if spec.get("words"):
        strings += _strings(f"{base}/words", spec["words"])
    return rows, extra, strings


def _setting_screen(folder: str, spec: dict) -> list:
    base = folder if folder.startswith("main_menu/") else f"{PE}/{folder}"
    rows, extra, strings = _setting_rows(base, spec)
    extra += _button(f"{base}/button_defaults", 3, ['<on event="a" run="port settings defaults"/>',
                                                    '<on event="start" run="port settings defaults"/>'])
    extra += _button(f"{base}/button_ok", 1, ['<on event="a" run="port settings save" back="true"/>',
                                              '<on event="start" run="port settings save" back="true"/>'])
    handlers = ['<on event="created" run="port settings views init"/>'] if spec.get("views") else []
    return _screen(folder, spec, rows, ["port settings help", *spec.get("inputs", ())], handlers,
                   extra + strings)


# Controls Setup (CONTROLS_SCREEN): every device's controls in one list,
# chosen by its first row (DEVICE), as Halo PC's Controls Setup chose a
# device. The keyboard and mouse: SHOW chooses a group of the keys
# (menu_functions.c's controls[]) or the mouse's settings (MOUSE_ROWS). The
# controller: SHOW chooses its settings (the button layout, then
# GAMEPAD_ROWS) or its buttons: each action's button, which A sets
# ("controller begin binding": the next button pressed, swapped with the
# action that had it, confirmed with A), making the layout Custom
# (config.toml's controls.controller_layout). Its rows are VIEWS' marks'
# lists, by the two SHOWs (menu_functions.c's "port controls update", which
# writes the help line too, by the controller's own names for its buttons).
CONTROLS_SCREEN = "controls_setup"
CONTROLS_DEVICES = ["KEYBOARD/MOUSE", "GAMEPAD"]
CONTROLLER_PAGES = ["SETTINGS", "BUTTONS"]
CONTROLLER_PRESETS = ["DEFAULT", "SWAP TRIGGERS", "SWAP A, L TRIGGER", "SWAP B, L TRIGGER", "SWAP B, R STICK",
                      "BUMPER JUMPER", "CUSTOM", "FISHSTICKS", "RECON"]
# (port/linux/game/menu_functions.c's button_row_actions, in order)
CONTROLLER_ACTIONS = ["FIRE:", "GRENADE:", "MELEE:", "JUMP:", "ACTION / RELOAD:", "SWITCH WEAPON:",
                      "SWITCH GRENADE:", "FLASHLIGHT:", "CROUCH:", "ZOOM:"]
# (thirteen places, the controller's settings': 22 apart, as Server Setup's,
# puts the last above the help)
CONTROLS_SPEC = {"screen": "controls_settings_screen", "spacing": 22, "help_top": 368, "help_text": True,
                 "header": ("header_profile_controls_settings",
                            f"{PE}/controls_setup/header_profile_controls_settings")}


def _chooser(base: str, key: str, label: str, values: list) -> list:
    """a row of a label and a wide spinner of no setting (DEVICE, SHOW)"""
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                    [f'<child{attributes([("widget", f"{base}/{key}_label")])}/>',
                     f'<child{attributes([("widget", f"{base}/{key}_spinner"), ("x", 200), ("y", 1)])}/>'])
    lines += _widget(f"{base}/{key}_label",
                     [("type", "text"), ("controller", 1), ("width", 200), ("height", 22), ("text", label),
                      ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    lines += _widget(f"{base}/{key}_spinner",
                     [("type", "spinner"), ("left", 3), ("top", 2), ("width", 297), ("height", 20),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                      ("strings", "|".join(values)), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                      ("align", "center"), ("text_y", 1), ("header_bitmap", "bitmaps/arrow_sm_left"),
                      ("footer_bitmap", "bitmaps/arrow_sm_right"), ("header_bounds", "7 -6 19 0"),
                      ("footer_bounds", "7 300 19 306")], [])
    return lines


def _controls_rows() -> tuple:
    """Controls Setup's list children ((widget, platform, place)) and the
    widgets of its rows"""
    base = f"{PE}/{CONTROLS_SCREEN}"
    rows, extra, labels, helps = [], [], [], []

    def mark(view: str):
        nonlocal extra
        rows.append((f"{base}/view_{view}", None, 0))
        extra += _mark(base, view)

    def settings(setting_rows: list, first: int):
        nonlocal extra
        for place, row in enumerate(setting_rows, first):
            key = _row_key(row)
            rows.append((f"{base}/op_{key}", row[4], place))
            extra += _setting_row(base, row, key, len(labels))
            labels.append(row[0])
            helps.append(row[3])

    # (the consoles have the controller's settings alone: no keyboard or
    # mouse, and no buttons page, which HALO_CONSOLE_NO_CONTROLS leaves out;
    # menu_functions.c shows the controller's settings when the list has no
    # DEVICE. They keep BUTTON LAYOUT, the profile's presets without Custom,
    # as the Xbox's Controller Settings had: a spinner of their own,
    # layout_console_spinner, which menu_functions.c's console_layout_* read
    # and set)
    rows.append((f"{base}/op_device", NOT_CONSOLE, 0))
    extra += _chooser(base, "device", "DEVICE:", CONTROLS_DEVICES)
    # the keyboard and mouse's
    mark("keyboard_mouse")
    rows.append((f"{base}/op_group", NOT_CONSOLE, 1))
    extra += _chooser(base, "group", "SHOW:", CONTROL_GROUPS)
    mark("keyboard")
    for index in range(CONTROL_ROWS):
        row = f"{base}/op_command_{index + 1}"
        rows.append((row, NOT_CONSOLE, index + 2))
        extra += _widget(row, [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                               ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         ['<on event="a" run="controls begin binding"/>',
                          '<on event="start" run="controls begin binding"/>',
                          '<on event="left right stick_left stick_right white black" run="controls binding slot"/>',
                          f'<child{attributes([("widget", f"{base}/command_label")])}/>',
                          f'<child{attributes([("widget", f"{base}/command_binding"), ("x", 200)])}/>',
                          f'<child{attributes([("widget", f"{base}/command_binding"), ("x", 356)])}/>'])
    extra += _widget(f"{base}/command_label",
                     [("type", "text"), ("controller", 1), ("width", 200), ("height", 22), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    extra += _widget(f"{base}/command_binding",
                     [("type", "text"), ("controller", 1), ("width", 152), ("height", 22), ("font", "ui\\small_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 5), ("text_flags", "no_focus_test")],
                     [])
    mark("mouse")
    settings(MOUSE_ROWS, 2)
    # the controller's (GYRO_ROWS' page too, unless the Switch's own is
    # added: GYRO_PLATFORMS)
    gyro = "GYRO" not in CONTROLLER_PAGES
    mark("gamepad_buttons_gyro" if gyro else "gamepad_buttons")
    rows.append((f"{base}/op_page", NOT_CONSOLE, 1))
    extra += _chooser(base, "page", "SHOW:", [*CONTROLLER_PAGES, "GYRO"] if gyro else CONTROLLER_PAGES)
    mark("gamepad")
    rows.append((f"{base}/op_layout", None, 2))
    extra += _widget(f"{base}/op_layout", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                           ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                     [f'<child{attributes([("widget", f"{base}/layout_label")])}/>',
                      f'<child{attributes([("widget", f"{base}/layout_spinner"), ("x", 320), ("y", 1), ("platform", NOT_CONSOLE)])}/>',
                      f'<child{attributes([("widget", f"{base}/layout_console_spinner"), ("x", 320), ("y", 1), ("platform", CONSOLE)])}/>'])
    extra += _widget(f"{base}/layout_label",
                     [("type", "text"), ("controller", 1), ("width", 300), ("height", 22), ("text", "BUTTON LAYOUT:"),
                      ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    for name, presets in (("layout_spinner", CONTROLLER_PRESETS), ("layout_console_spinner", CONTROLLER_PRESETS[:-1])):
        extra += _widget(f"{base}/{name}",
                         [("type", "spinner"), ("left", 3), ("top", 2), ("width", 147), ("height", 20),
                          ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                          ("strings", "|".join(presets)), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                          ("align", "center"), ("text_y", 1), ("header_bitmap", "bitmaps/arrow_sm_left"),
                          ("footer_bitmap", "bitmaps/arrow_sm_right"), ("header_bounds", "7 -6 19 0"),
                          ("footer_bounds", "7 150 19 156")], [])
    settings(GAMEPAD_ROWS, 3)
    settings(CONTROLLER_LINKS, 3 + len(GAMEPAD_ROWS))
    mark("buttons")
    for index, label in enumerate(CONTROLLER_ACTIONS):
        rows.append((f"{base}/op_button_{index + 1}", NOT_CONSOLE, index + 2))
        extra += _widget(f"{base}/op_button_{index + 1}",
                         [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                          ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         ['<on event="a" run="controller begin binding"/>',
                          '<on event="start" run="controller begin binding"/>',
                          f'<child{attributes([("widget", f"{base}/button_label_{index + 1}")])}/>',
                          f'<child{attributes([("widget", f"{base}/button_value"), ("x", 323), ("y", 1)])}/>'])
        extra += _widget(f"{base}/button_label_{index + 1}",
                         [("type", "text"), ("controller", 1), ("width", 300), ("height", 22), ("text", label),
                          ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    extra += _widget(f"{base}/button_value",
                     [("type", "text"), ("controller", 1), ("width", 147), ("height", 22), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3), ("text_flags", "no_focus_test")], [])
    if gyro:
        mark("gyro")
        settings(GYRO_ROWS, 2)
    # (the settings' labels and helps, by label as the settings screens';
    # the other rows' helps are menu_functions.c's own)
    extra += _strings(f"{base}/labels", labels)
    extra += _strings(f"{base}/help_strings", [""] + helps)
    return _console_places(rows), extra


# (the list's: its rows filled in and the help written each frame; on its
# way out, the profile it began editing, if it did, let go of)
CONTROLS_LIST_INPUTS = ["port controls update"]
CONTROLS_LIST_HANDLERS = ['<on event="created" run="port controls init"/>',
                          '<on event="deleted" run="port controls closed"/>']


def _controls_screen() -> list:
    base = f"{PE}/{CONTROLS_SCREEN}"
    rows, extra = _controls_rows()
    extra += _button(f"{base}/button_defaults", 3, ['<on event="a" run="port controls defaults"/>',
                                                    '<on event="start" run="port controls defaults"/>'])
    extra += _button(f"{base}/button_ok", 1, ['<on event="a" run="port controls accept" back="true"/>',
                                              '<on event="start" run="port controls accept" back="true"/>'])
    lines = _screen(CONTROLS_SCREEN, CONTROLS_SPEC, rows, CONTROLS_LIST_INPUTS, CONTROLS_LIST_HANDLERS, extra)
    # (B cancels a key's setting first: menu_functions.c's "controls back
    # handler", which goes back otherwise)
    return [line.replace('<on event="b" back="true"/>', '<on event="b" run="controls back handler"/>')
            .replace('<on event="back" back="true"/>', '<on event="back" run="controls back handler"/>')
            for line in lines]


# the profile menu's rows (the PC style's) that open DISPLAY's and ONLINE's
# screens, laid out as the profile menu is: each the row's string of
# profile_edit_options, its top, and the screen's folder (CONTROLS' row is
# the PC version's own: WIDGET_PATCHES)
PROFILE_ROWS = {
    "display": (13, 177, "video_settings"),
    "online": (15, 243, "network_setup"),
}


def _profile_row(name: str) -> list:
    string_index, top, folder = PROFILE_ROWS[name]
    screen = f"{PE}/{folder}/{SCREENS[folder]['screen']}"
    return _widget(f"{PE}/{name}_profile_item",
                   [("type", "text"), ("left", 51), ("top", top), ("width", 232), ("height", 32),
                    ("bitmap", "bitmaps/list_item_bkd"), ("string_list", f"{PE}/profile_edit_options"),
                    ("string_index", string_index), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                    ("text_x", 13), ("text_y", 5)],
                   [f'<on event="a" open="{screen}"/>', f'<on event="start" open="{screen}"/>',
                    '<on event="left_mouse" run="mouse emit accept event"/>'])


def _controller_screen() -> list:
    """BUTTON REMAPPING (Controls Setup's controller settings open it):
    OpenCE's, each player's (P1-P4) controller's buttons for each action
    of a group, its rows written by menu_functions.c's "port controller
    update" (controller_remap_menu.inl; input.controller_p1 to _p4)"""
    folder = CONTROLLER_REMAPPING
    base = f"{PE}/{folder}"
    rows, extra = [], []
    for key, label, choices in [("player", "PLAYER:", "P1|P2|P3|P4"),
                                ("group", "SHOW:", "MOVEMENT|COMBAT|GENERAL|COMMUNICATION|DEBUG")]:
        row = f"{base}/op_{key}"
        rows.append((row, None))
        extra += _widget(row, [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                               ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<child widget="{base}/{key}_label"/>', f'<child widget="{base}/pad_{key}" x="200" y="1"/>'])
        extra += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 200),
                         ("height", 22), ("text", label), ("font", "ui\\large_ui"),
                         ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
        extra += _widget(f"{base}/pad_{key}", [("type", "spinner"), ("left", 3), ("top", 2),
                         ("width", 297), ("height", 20), ("strings", choices),
                         ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                         ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("align", "center"), ("text_y", 1),
                         ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                         ("header_bounds", "7 -6 19 0"), ("footer_bounds", "7 300 19 306")], [])
    for index in range(6):
        row = f"{base}/op_pad_{index + 1}"
        rows.append((row, None))
        extra += _widget(row, [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                               ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         ['<on event="a start" run="port controller bind"/>',
                          '<on event="x" run="port controller clear"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          '<on event="left" run="port controller left"/>',
                          '<on event="right" run="port controller right"/>',
                          f'<child widget="{base}/pad_action"/>',
                          f'<child widget="{base}/pad_binding" x="220"/>'])
    extra += _widget(f"{base}/pad_action", [("type", "text"), ("controller", 1), ("width", 220),
                     ("height", 22), ("font", "ui\\small_ui"), ("color", "#FF2896FF"),
                     ("text_x", 13), ("text_y", 4)], [])
    extra += _widget(f"{base}/pad_binding", [("type", "text"), ("controller", 1), ("width", 280),
                     ("height", 22), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                     ("align", "center"), ("text_y", 4), ("text_flags", "no_focus_test")], [])
    extra += _button(f"{base}/button_defaults", 3, ['<on event="a start" run="port controller defaults"/>'])
    extra += _button(f"{base}/button_ok", 1, ['<on event="a start" run="port controller save" back="true"/>'])
    lines = _screen(folder, SCREENS[folder], rows, ["port controller update"],
                   ['<on event="created" run="port controller init"/>',
                    '<on event="deleted" run="port controller close"/>'], extra)
    return [line.replace('<on event="b" back="true"/>', '<on event="b" run="port controller cancel" back="true"/>')
            .replace('<on event="back" back="true"/>', '<on event="back" run="port controller cancel" back="true"/>')
            for line in lines]




def settings_files() -> dict:
    """the files of the port's screens, by their names in ce/"""
    files = {}
    for folder, spec in SCREENS.items():
        files[f"{PE}/{folder}".replace("/", ".") + ".xml"] = (
            _controller_screen() if folder == CONTROLLER_REMAPPING else _setting_screen(folder, spec))
    for name, (_, _, folder) in PROFILE_ROWS.items():
        files[f"{PE}/{folder}".replace("/", ".") + ".xml"] += _profile_row(name)
    files[f"{PE}/{CONTROLS_SCREEN}".replace("/", ".") + ".xml"] = _controls_screen()
    # (OpenCE's MCC package downloads: the host download's consent, which
    # mcc_share.c opens, and the downloaded copies' list)
    files[f"{PE}/network_setup/mcc_download".replace("/", ".") + ".xml"] = _mcc_download()
    files[f"{PE}/network_setup/mcc_downloads".replace("/", ".") + ".xml"] = _mcc_downloads()
    # (OpenCE's Steam Workshop screen, Android's host: MAP SHARING's STEAM WORKSHOP opens it)
    files[STEAM_WORKSHOP.replace("/", ".") + ".xml"] = _steam_workshop()
    return {name: ['<?xml version="1.0" encoding="UTF-8"?>',
                   "<!-- The port's settings screen, in the PC version's style (tools/port_settings.py) -->",
                   "<menus>", *lines, "</menus>", ""] for name, lines in files.items()}


# ---------- the Chupathingy menus' settings pages

# (display.menus "chupathingy": port/assets/menus/chupathingy) the same rows
# and help as the screens above, laid out as the Xbox's ADVANCED CONTROLS:
# no button bar, the Xbox's prompts instead (B cancels, A accepts, Y shows the
# defaults; Controls Setup's A changes a key or button, so X accepts there)
CHUPATHINGY = "chupathingy/settings"
# (every page SCREENS has, so that a page added there is here too)
CHUPATHINGY_PAGES = [CONTROLS_SCREEN, *(folder for folder in SCREENS if folder != CONTROLLER_REMAPPING)]


# the Chupathingy menus' own pages, which the PC version's menus have not:
# Delta Profile's PRIVACY (chupathingy/delta_profile.xml opens it;
# port/linux/game/profile_screen.c has the same rows for the other menus).
# A "site." row is the profile's own setting on the site, which
# menu_functions.c reads from and writes to it. The stats sent and Discord's
# status are Network Setup's PRIVACY's: a setting has one row in the menus
# (tools/test_port_config.py's test_menus_one_home)
DELTA_PRIVACY = "delta_privacy_setup"
CHUPATHINGY_ONLY = {
    DELTA_PRIVACY: {
        "screen": "delta_privacy_settings_screen",
        # (not on the consoles, HALO_CONSOLE_NO_DELTA_PROFILE: its rows are
        # not packed for them)
        "consoles": False,
        "header": ("header_privacy", "chupathingy/delta_profile/header_privacy"),
        "spacing": 30,
        # (the help line where Network Setup's is, under its rows)
        "help_top": 376,
        "rows": [
            ("SHARE MY PROFILE:", "network.share_profile", ON_OFF,
             "Show your verified Delta name to Chupathingy players.", None),
            ("HIDE MY RECORD:", "site.hide_stats", [("NO", "false"), ("YES", "true")],
             "Hide your record from other players.", None),
            ("HIDE MY HEATMAPS:", "site.hide_heatmaps", [("NO", "false"), ("YES", "true")],
             "Hide your heatmaps from other players.", None),
            ("SHOW CLAN TAG:", "site.show_clan_tag", ON_OFF,
             "Show your clan tag to Chupathingy players.", None),
            ("SHOW PROFILE NAMES:", "display.profile_names", ON_OFF,
             "Show players by their Delta names.", None),
        ],
        # (the friends' privacy, the site's friends.py: a list of its own,
        # so every row keeps the page's spacing)
        "views": [
            ("friends", "FRIENDS", "Who can reach you and see you on Delta.", [
                ("APPEAR OFFLINE:", "site.appear_offline", [("NO", "false"), ("YES", "true")],
                 "Show as offline to your friends.", None),
                ("FRIEND REQUESTS FROM:", "site.friend_requests",
                 [("EVERYONE", "everyone"), ("FRIENDS+", "friends_of_friends"), ("NOBODY", "nobody")],
                 "FRIENDS+ means your friends' friends too.", None),
                ("WHO CAN JOIN ME:", "site.who_can_join",
                 [("FRIENDS", "friends"), ("ANYONE", "anyone"), ("INVITE ONLY", "invite")],
                 "Who can join your game from Delta.", None),
                ("SHOW MY STATUS TO:", "site.clan_presence",
                 [("FRIENDS", "friends"), ("FRIENDS+CLAN", "friends_and_clan")],
                 "Who sees when you're on and what you play.", None),
            ]),
        ],
    },
}


def _xbox_prompt(button: str, x: int, word: str, platform=None) -> list:
    """a prompt laid out as the Xbox's: its button, then its word (the
    menus' own, chupathingy/prompts.xml, which a game's map has too)"""
    return [f'<child{attributes([("widget", f"chupathingy/prompts/{button}"), ("x", x), ("y", 414), ("platform", platform)])}/>',
            f'<child{attributes([("widget", f"chupathingy/prompts/{word}"), ("x", x + 22), ("y", 414), ("platform", platform)])}/>']


def chupathingy_settings_pages() -> list:
    """the pages' file (chupathingy/settings_pages.xml)"""
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             "<!-- The Chupathingy menus' settings pages, in the Xbox's look (tools/port_settings.py) -->",
             "<menus>"]
    for folder in [*CHUPATHINGY_PAGES, *CHUPATHINGY_ONLY]:
        base = f"{PE}/{folder}"
        back = ['<on event="b" back="true"/>', '<on event="back" back="true"/>']
        if folder == CONTROLS_SCREEN:
            spec = CONTROLS_SPEC
            rows, _ = _controls_rows()
            inputs = CONTROLS_LIST_INPUTS
            # (Start accepts too, as on the other pages: unhandled, it went
            # on to the pause menu, which closed with the change dropped)
            handlers = [*CONTROLS_LIST_HANDLERS, '<on event="x" run="port controls accept" back="true"/>',
                        '<on event="start" run="port controls accept" back="true"/>',
                        '<on event="y" run="port controls defaults"/>']
            prompts = (_xbox_prompt("y", 60, "defaults") + _xbox_prompt("x", 215, "accept") +
                       _xbox_prompt("b", 350, "cancel") +
                       # (the consoles change no key or button here)
                       _xbox_prompt("a", 490, "change", NOT_CONSOLE))
        else:
            spec = SCREENS.get(folder) or CHUPATHINGY_ONLY[folder]
            rows, _, _ = _setting_rows(base, spec)
            inputs = ["port settings help", *spec.get("inputs", ())]
            prompts = _xbox_prompt("y", 60, "defaults") + _xbox_prompt("a", 490, "accept")
            if spec.get("views"):
                # (A on a row that opens a nested list opens it, else
                # accepts; B goes back out of a nested list, BACK shown
                # there in CANCEL's place: menu_functions.c)
                handlers = ['<on event="created" run="port settings views init"/>',
                            '<on event="a" run="port settings accept"/>',
                            '<on event="start" run="port settings accept"/>',
                            '<on event="y" run="port settings defaults"/>']
                back = _back_handlers(spec)
                prompts += _xbox_prompt("b", 360, "cancel") + _xbox_prompt("b", 360, "back")[1:]
            else:
                handlers = ['<on event="a" run="port settings save" back="true"/>',
                            '<on event="start" run="port settings save" back="true"/>',
                            '<on event="y" run="port settings defaults"/>']
                prompts += _xbox_prompt("b", 360, "cancel")
        header = spec["header"][0]
        lines += _widget(f"{CHUPATHINGY}/{folder}_screen",
                         [("width", 640), ("height", 480), ("flags", "pass_unhandled_to_focused_child pause_game"),
                          ("bitmap", "bitmaps/gradient")],
                         [*back,
                          f'<child{attributes([("widget", f"{base}/{header}")])}/>',
                          f'<child{attributes([("widget", f"{CHUPATHINGY}/{folder}_list")])}/>', *prompts])
        children = [f'<data input="{name}"/>' for name in inputs] + handlers
        for row, platform, place in rows:
            children.append(f'<child{attributes([("widget", row), ("x", 54), ("y", 73 + place * spec["spacing"]), ("platform", platform)])}/>')
        lines += _widget(f"{CHUPATHINGY}/{folder}_list",
                         [("type", "column_list"), ("width", 640), ("height", 480),
                          ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                          ("description", f"{base}/help")], children)
    # (the rows, labels and help of the pages the PC version's menus have not)
    for folder, spec in CHUPATHINGY_ONLY.items():
        lines += _setting_screen(folder, spec)
    return lines + ["</menus>", ""]


def replaced(folder: str) -> bool:
    """whether the PC version's folder of widgets is replaced by ours (and
    those below it: the controls' advanced screen, the video test). Mouse
    Setup's and Gamepads' are Controls Setup's now"""
    return any(folder == path or folder.startswith(f"{path}/")
               for path in [*(f"{PE}/{name}" for name in [*SCREENS, CONTROLS_SCREEN, "mouse_settings",
                                                          "gamepad_setup"]),
                            *REPLACED_FOLDERS])


# ---------- multiplayer (PLAN.md section 11)

MT = "main_menu/multiplayer_type_select"
PM = "main_menu/profile_manager"

# strings added to the PC version's lists: (at, strings) of each list. Slayer's
# kills to win goes up to 500, for big games (the Xbox editor's are
# source/interface/ui_widget.c's kills_to_win_extra_strings): the values,
# and their helps after the five of its own (its helps are the rows' values'
# in turn: menu_functions.c's gametype_option_help)
SLAYER_EDIT = "main_menu/settings_select/multiplayer_setup/playlist_edit/slayer_edit"
PLAYER_EDIT = "main_menu/settings_select/multiplayer_setup/player_options_edit"
# (its rows, the PC version's, in order: ce_menus.py moves them 27 apart)
PLAYER_OPTIONS_ROWS = ['number_of_lives', 'maximum_health', 'shields', 'respawn_time', 'respawn_time_growth', 'odd_man_out', 'invisible_players', 'suicide_penalty']
# the vehicle sets' PC set (game_engine.h's VARIANT_VEHICLE_SET_PC), between
# GUN TURRETS and CUSTOM (menu_functions.c's VEHICLE_PRESET_PC), and its help
# among the sets' (its rows' values' in turn: gametype_option_help)
VEHICLE_EDIT = "main_menu/settings_select/multiplayer_setup/vehicle_options_edit"
VEHICLE_RIDING_HELP = "Players standing on a vehicle are carried by it.\\nOff: as the original game, riders slide off."
AIM_ASSIST_HELP = [
    "Players keep their current mouse aim assist setting.",
    "Disable mouse aim assist for mouse/keyboard players.\\nController and touch aim assist are unchanged.",
]
# the host's shield effects, for every player of a network game
# (network_host_policy.c): their words, then their helps
SHIELD_EFFECTS = ['STOCK', 'GLOW', 'LIGHT SHOW', 'OVERSHIELD', 'GLOW+OVERSHIELD', 'SHOW+OVERSHIELD',
                  "PLAYERS' OWN"]
SHIELD_EFFECTS_HELP = [
    "Everyone sees the stock game's shields and\\novershield, whatever their own settings.",
    "Everyone's shields light their surroundings as\\nthey flare.",
    "Everyone's shields light their surroundings as\\nthey flare, three times as far (Light Show).",
    "For everyone, the overshield rises up the body\\nand stays lit, in its own color.",
    "For everyone, shields light their surroundings,\\nand the overshield rises and stays lit.",
    "For everyone, Light Show's shield glow, and the\\novershield rising and staying lit.",
    "Not synced: each player sees the shield effects\\nof their own Video Setup settings.",
]

# OpenCE's gametypes' options (port/linux/game/game_modes.c), a screen of the
# gametype editor's (menu_functions.c's "mp profile init opence options"): the
# mode and Hardcore, then the mode's own rows, which menu_functions.c's
# gametype_option_help shows (op_inf_ for Infection, op_gg_ for Gun Game)
# below them; a row's values are menu_functions.c's gametype_options'
PLAYLIST_EDIT = "main_menu/settings_select/multiplayer_setup/playlist_edit"
OPENCE_EDIT = "main_menu/settings_select/multiplayer_setup/opence_options_edit"
OPENCE_ROWS = [
    ("oce_mode", "MODE:", ["NONE", "SWAT", "INFECTION", "GUN GAME"], [
        "The game type's own rules.",
        "No shields, and a shot to the head kills. Slayer only.",
        "Humans killed join the zombies, who win when\\nno human is left. Team Slayer only.",
        "Each kill gives the next weapon; a kill with the\\nlast wins. Free for all Slayer only."]),
    ("oce_hardcore", "HARDCORE:", ["OFF", "ON"], [
        "The motion sensor and aim assist as the game\\ntype has them.",
        "No motion sensor, no aim assist, and a kill\\nrestores the killer's health and shields."]),
    ("inf_zombies", "FIRST ZOMBIES:", ["1", "2", "3", "4", "8", "16"],
     ["The zombies chosen when the round starts\\n(a human is always left)."] * 6),
    ("inf_speed", "ZOMBIE SPEED:", ["100%", "110%", "125%", "150%", "175%", "200%"],
     ["How fast zombies move, of a human's speed."] * 6),
    ("inf_damage", "SKULL DAMAGE:", ["100%", "150%", "200%", "250%"],
     ["The damage of a zombie's skull's melee."] * 4),
    ("inf_respawn", "ZOMBIE RESPAWN:", ["1 SECOND", "3 SECONDS", "5 SECONDS", "10 SECONDS", "15 SECONDS",
                                        "30 SECONDS"],
     ["How long a dead zombie waits to respawn."] * 6),
    ("inf_countdown", "COUNTDOWN:", ["NONE", "5 SECONDS", "10 SECONDS", "15 SECONDS", "30 SECONDS"],
     ["How long the round waits, once two players are\\nalive, before the first zombies are chosen."] * 5),
    ("inf_shields", "ZOMBIE SHIELDS:", ["OFF", "ON"],
     ["Zombies have no shields.", "Zombies have shields, as humans do."]),
    ("gg_order", "WEAPON ORDER:", ["STRONGEST FIRST", "WEAKEST FIRST", "RANDOM"], [
        "From the rocket launcher to the pistol.", "From the pistol to the rocket launcher.",
        "In an order the host draws for each game."]),
    ("gg_melee", "MELEE DEMOTES:", ["OFF", "ON"], [
        "A melee kill takes nothing from the victim.",
        "A melee kill takes the victim back a weapon."]),
]
OPENCE_ITEM = f"{PLAYLIST_EDIT}/playlist_edit_opence_item"

STRING_INSERTS = {
    # (Filters' SHOW MISSING MAPS' third value's help, after the PC version's:
    # menu_functions.c's filters_help)
    f"{MT}/join_game/filters/cap_filter_options": [(11, [
        "Show servers on maps you do not have if their\\nhost shares them: they download as you join."])],
    # (the gametype editor's OPENCE OPTIONS' words, after the PC version's:
    # menu_functions.c's playlist_edit_description)
    f"{PLAYLIST_EDIT}/playlist_edit_list_extended_dsc_text": [(8, [
        "Choose the rules of OpenCE's\\ngametypes: SWAT, Infection,\\nGun Game and Hardcore.\\nThis gametype:"])],
    f"{PLAYER_EDIT}/player_options_labels": [(8, ["AIM ASSIST:", "SHIELD EFFECTS:"])],
    f"{PLAYER_EDIT}/cap_player_options": [(28, AIM_ASSIST_HELP + SHIELD_EFFECTS_HELP)],
    # (Teamplay Options' voice chat and vote kick rows, after its own:
    # TEAMPLAY_ROWS)
    f"{TEAMPLAY_EDIT}/teamplay_options_labels": [(3, [label for _, label, *_ in TEAMPLAY_EXTRA_ROWS])],
    f"{TEAMPLAY_EDIT}/cap_teamplay_options": [(10, [text for *_, helps in TEAMPLAY_EXTRA_ROWS for text in helps])],
    f"{PE}/profile_edit_options": [(10, ["PRIVACY", "INTERFACE", "CONTROLS", "DISPLAY", "AUDIO", "ONLINE"])],
    f"{SLAYER_EDIT}/var_kills_to_win": [(5, ["75", "100", "150", "200", "250", "500"])],
    f"{VEHICLE_EDIT}/var_vehicle_set": [(8, ["PC"])],
    f"{VEHICLE_EDIT}/vehicle_options_labels": [(9, ["VEHICLE RIDING:"])],
    f"{VEHICLE_EDIT}/cap_vehicle_options": [(17, [
        "Every vehicle the map places will spawn, as in\\nHalo PC.",
    ]), (7, [VEHICLE_RIDING_HELP] * 2)],
    f"{SLAYER_EDIT}/cap_slayer": [(11, [
        "Seventy-five kills to win.",
        "A hundred kills to win.",
        "A hundred and fifty kills to win.",
        "Two hundred kills to win.",
        "Two hundred and fifty kills to win.",
        "Five hundred kills to win.",
    ]), (26, [
        # (the game modes layer's MODE, after TIME LIMIT's: docs/modes.md;
        # menu_tags.c's EDITOR_*_HELP_* for the Xbox's menus)
        "No mode. The game plays by the rules above.",
        "SWAT. No shields, and one shot to the head kills.",
    ])],
    "main_menu/settings_select/multiplayer_setup/player_options_edit/cap_player_options": [(28, [
        "The usual motion tracker and aim assist.",
        "No motion tracker and no aim assist. A kill brings\\nyour health and shields back to full.",
    ])],
}


# a custom loadout's weapons (game_engine.h's _loadout_weapon_*)
LOADOUT_WEAPONS = ["NONE", "RANDOM", "ASSAULT RIFLE", "PISTOL", "SHOTGUN", "SNIPER RIFLE", "ROCKET LAUNCHER",
                   "PLASMA PISTOL", "PLASMA RIFLE", "NEEDLER"]


def LOADOUT_HELPS(slot: str) -> list:
    """the helps of a custom loadout's weapon's values"""
    helps = [f"No {slot} weapon.", f"A random {slot} weapon each time you spawn."]
    for weapon in LOADOUT_WEAPONS[2:]:
        article = "an" if weapon[0] in "AEIOU" else "a"
        helps.append(f"Everyone spawns with {article} {weapon.lower()} as their {slot}\\nweapon.")
    return helps


STRING_OVERRIDES.update({
    f"{MT}/multiplayer_options": ["JOIN GAME", "CREATE GAME", "INTERNET", "LAN", "DIRECT LINK", "EDIT GAMETYPES",
                                  "SERVER BROWSER", "CO-OP CAMPAIGN"],
    f"{MT}/multiplayer_option_descriptions": [
        "Browse the games on the\\nInternet.",
        "Join a multiplayer game on\\nyour LAN.",
        "Join a game by its invite\\nlink.",
        "Host a game on the\\nInternet.",
        "Host a game on your LAN\\nonly.",
        "Play the campaign with a\\nfriend in split screen.",
        "Set all the attributes for your \\nmultiplayer gametypes and\\nkeep them for future use.",
    ],
    # (DIRECT IP: a game joined by its address, port/linux/game/
    # direct_join.c. The PC version's PASSWORD row is RECENT, the addresses
    # joined before: a system link join has no password)
    f"{MT}/direct_ip/cap_direct_ip_options": ["Enter the host's address or name.", "Pick a server you joined before."],
    f"{MT}/direct_ip/direct_ip_options": ["SERVER ADDRESS", "RECENT"],
    # (and the port's OPENCE: OpenCE's gametypes, port/linux/game/game_modes.c)
    "main_menu/gametype_select/var_gametype_banks": ["STANDARD", "OPENCE", "CUSTOM"],
    # (the PC's weapon sets, then the Xbox's NO GRENADES: menu_functions.c's
    # gametype_options maps them to the engine's)
    "main_menu/settings_select/multiplayer_setup/item_options_edit/item_options_labels": ["INFINITE GRENADES:", "WEAPON SET:", "VEHICLE SET:", "STARTING EQUIPMENT:",
                                  "VEHICLE RESPAWN TIME:", "LOADOUT:", "PRIMARY WEAPON:", "SECONDARY WEAPON:",
                                  "MAP WEAPONS:"],
    # (the helps of each option's values in turn: menu_functions.c's
    # gametype_option_help)
    "main_menu/settings_select/multiplayer_setup/item_options_edit/cap_item_options": [
        "Everyone has a limitless supply of grenades, which\\nmakes for loud, explosive and occasionally messy fun.",
        "Each player can only carry up to 4 grenades of each\\ntype at any given time.",
        "The map will contain whatever weapons the designers\\nplaced on it.",
        "All the weapons on the map will be replaced by\\npistols.",
        "All the weapons on the map will be replaced by\\nassault rifles and plasma rifles.",
        "All the weapons on the map will be replaced by\\nplasma weapons.",
        "The guns on the map will be replaced by weapons\\nwith sniper scopes.",
        "Sniper rifles and pistols will not appear on the map.",
        "All the weapons on the map will be replaced by\\nrocket launchers.",
        "All the weapons on the map will be replaced by\\nshotguns.",
        "All the weapons on the map are only effective at\\nshort ranges.",
        "There are no weapons on the map that were made in\\nCovenant sweat shops.",
        "Only weapons made by the Covenant will appear\\nin the map.",
        "The flamethrower and fuel rod gun will not appear\\nin the map.",
        "Only the most devastating and dangerous of weapons\\nwill appear in the map.",
        "The map's weapons, without any grenades.",
        "You will start the game with the weapon set that the \\nmap designers custom tailored for it.",
        "Use the generic starting weapons across all maps.",
        "The map's weapons appear where its designers\\nplaced them.",
        "No weapons appear on the map.",
        "The weapons follow the weapon set above.",
        "Everyone starts with the primary and secondary\\nweapons below.",
        *LOADOUT_HELPS("primary"),
        *LOADOUT_HELPS("secondary"),
    ],
    "main_menu/settings_select/multiplayer_setup/item_options_edit/var_weapon_set": [
        "NORMAL", "PISTOLS", "RIFLES", "PLASMA WEAPONS", "SNIPER", "NO SNIPING", "ROCKET LAUNCHERS", "SHOTGUNS",
        "SHORT RANGE", "HUMAN", "COVENANT", "CLASSIC", "HEAVY WEAPONS", "NO GRENADES"],
})

# which of STRING_OVERRIDES' strings say what one of the PC version's own
# says: its index in the PC version's list, or None (the port's own). A map
# in another language than English has those in its language (map=,
# menu_tags.c's map_strings); the inserted strings (STRING_INSERTS) are the
# port's own, the rest of their lists the PC version's
OVERRIDE_ORIGINALS = {
    # (Change Color's, the PC version's eighth, is the second: the rest
    # but Change Name's are the port's own)
    f"{PE}/profile_edit_descriptions": [0, 7, None, None, None, None, None],
    f"{MT}/multiplayer_options": [0, 1, 2, 3, None, 5, None, None],
    f"{MT}/multiplayer_option_descriptions": [0, 1, None, None, 4, None, 5],
    "main_menu/gametype_select/var_gametype_banks": [0, None, 2],
    "main_menu/settings_select/multiplayer_setup/item_options_edit/item_options_labels": [0, 1, 2, 3, 4] + [None] * 4,
    # (the first's note that infinite grenades work only with 4 players or
    # fewer is left out: not so here)
    "main_menu/settings_select/multiplayer_setup/item_options_edit/cap_item_options":
        [None] + list(range(1, 15)) + [None, 15, 16] + [None] * 24,
    "main_menu/settings_select/multiplayer_setup/item_options_edit/var_weapon_set": list(range(13)) + [None],
}

# the map lists' first row: SINGLEPLAYER, MULTIPLAYER, CUSTOM SINGLEPLAYER or
# CUSTOM MULTIPLAYER maps (_map_kind)
MAP_KIND_CHOOSER = "main_menu/new_select/list_item_0_map_kind"

# changes to the PC version's widgets (by our names): attributes set, all
# their handlers replaced, children added, game data inputs added
WIDGET_PATCHES = {
    # DIRECT IP's JOIN GAME (the PC version's said START GAME), and its
    # PASSWORD row as RECENT (menu_functions.c's direct_ip_*)
    f"{MT}/direct_ip/direct_ip_button_join": {"set": {"text": "JOIN GAME", "string_list": None,
                                                         "string_index": None}},
    f"{MT}/direct_ip/server_password_label": {"set": {"string_list": f"{MT}/direct_ip/direct_ip_options",
                                                        "string_index": 1}},
    # (the help line: menu_functions.c's direct_ip_update writes it, the
    # strings' first line or how the join goes)
    f"{MT}/direct_ip/direct_ip_help_text": {"set": {"string_list": None, "text_flags": "no_focus_test"}},
    # (the values drawn as Server Setup's are: menu_functions.c sets them)
    f"{MT}/direct_ip/server_address_value_label": {"set": {"controller": 1, "text_flags": "no_focus_test"}},
    f"{MT}/direct_ip/server_password_value_label": {"set": {"font": "ui\\small_ui", "controller": 1,
                                                              "text_flags": "no_focus_test"}},
    # (the rows take A themselves: the PC version's value labels had it, which
    # never have the focus here)
    **{f"{MT}/direct_ip/op_{row}": {"handlers": [
        '<on event="a" run="direct ip edit field"/>',
        '<on event="start" run="direct ip edit field"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]} for row in ("server_address", "server_password")},
    # The host returns here after a round with no menu history. Back must
    # reopen the main menu when it closes the last screen, as the lobby does.
    f"{MT}/connected/connected_map_select_wrapper": {"set": {
        "flags": "pass_unhandled_to_focused_child pause_game main_menu_if_no_history tag_controller_index force_handle_mouse",
    }},
    # (the rows in the order Change Name, Change Color, Controls, Display,
    # Audio, Online, About, 33 apart as the PC version's: each in the place
    # of the PC version's row before it ("swap"; Controls Setup's row is
    # CONTROLS, Audio Setup's AUDIO, and DISPLAY and ONLINE are
    # PROFILE_ROWS'),
    # the last two places left out; offsets from the tops each row has)
    f"{PE}/profile_edit_select_list": {
        "swap": {f"{PE}/controller_setup_profile_item": f"{PE}/color_profile_item",
                 f"{PE}/gamepads_profile_item": f"{PE}/controller_setup_profile_item",
                 f"{PE}/mouse_settings_profile_item": f"{PE}/display_profile_item",
                 f"{PE}/video_settings_profile_item": f"{PE}/online_profile_item",
                 f"{PE}/network_settings_profile_item": f"{PE}/about_item"},
        "leave_out": [f"{PE}/color_profile_item", f"{PE}/about_item"],
        "offsets": {f"{PE}/controller_setup_profile_item": (0, -166), f"{PE}/gamepads_profile_item": (0, 33),
                    f"{PE}/network_settings_profile_item": (0, -34)},
    },
    # The selected row and the preview share screen-space plasma, even when
    # focus moves to the buttons. The row's plain fill covers the filtered
    # edge one unit past the ends of its horizontal strokes.
    "main_menu/new_select/sel_list_desc_bkd": {"set": {"flags": "nifty_fx"}},
    **{f"main_menu/new_select/list_item_{index}": {"set": {"width": 383, "flags": "nifty_fx"}}
       for index in range(11)},
    f"{VEHICLE_EDIT}/vehicle_options_menu": {"insert_before": {
        f"{VEHICLE_EDIT}/op_team": [
            f'<child widget="{VEHICLE_EDIT}/op_vehicle_riding" x="54" y="100"/>']}},
    # (the main menu's MODS, before Quit: _mods)
    "main_menu/main_menu_select_list": {"insert_before": {"main_menu/main_menu_item_quit_game": [
        f'<child widget="main_menu/main_menu_item_mods" x="{MODS_ITEM_PLACE[0]}" y="{MODS_ITEM_PLACE[1]}"/>']}},
    f"{PLAYER_EDIT}/player_options_menu": {"insert_before": {
        f"{PLAYER_EDIT}/player_button_bar": [
            f'<child widget="{PLAYER_EDIT}/op_aim_assist" x="54" y="289"/>',
            f'<child widget="{PLAYER_EDIT}/op_shield_effects" x="54" y="316"/>']}},
    # (its rows 27 apart, not 30, so that ten fit above the help, which keeps
    # the three lines some have: ce_menus.py's CHILD_OFFSETS)
    f"{PLAYER_EDIT}/player_options_help": {"set": {"top": 345, "height": 60}},
    # (the gametype editor's OPENCE OPTIONS, after its own rows: _opence_options)
    f"{PLAYLIST_EDIT}/edit_playlist_select_list": {
        "insert_before": {f"{PLAYLIST_EDIT}/playlist_edit_button_bar": [f'<child widget="{OPENCE_ITEM}"/>']},
        "inputs": ["port playlist edit desc"]},
    # (SETUP beside OK and CANCEL: the way back to the setup screen, its
    # widget port/assets/menus/chupathingy/setup_entry.xml's)
    f"{PE}/profile_edit_button_bar": {"insert_before": {
        f"{PE}/profile_edit_button_ok": ['<child widget="gearbox/setup_entry" x="250" y="1"/>'],
    }},
    f"{PE}/controller_setup_profile_item": {"set": {"string_index": 12}, "handlers": [
        f'<on event="a" open="{PE}/{CONTROLS_SCREEN}/{CONTROLS_SPEC["screen"]}"/>',
        f'<on event="start" open="{PE}/{CONTROLS_SCREEN}/{CONTROLS_SPEC["screen"]}"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    # (the PC version's GAMEPADS and MOUSE rows, left out of the list: their
    # screens are Controls Setup's now)
    **{f"{PE}/{row}_profile_item": {"handlers": [
        f'<on event="a" open="{PE}/{CONTROLS_SCREEN}/{CONTROLS_SPEC["screen"]}"/>',
        f'<on event="start" open="{PE}/{CONTROLS_SCREEN}/{CONTROLS_SPEC["screen"]}"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]} for row in ("gamepads", "mouse_settings")},
    # (ABOUT: the About screen, in the Guide: menu_functions.c's about_open)
    f"{PE}/about_item": {"handlers": [
        '<on event="a" run="port about open"/>',
        '<on event="start" run="port about open"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    f"{PE}/audio_settings_profile_item": {"set": {"string_index": 14}},
    # (the profile settings' picture: on CONTROLS' row, the profile's
    # button settings, BITMAP_FRAMES; menu_functions.c's
    # profile_gamepad_layout)
    f"{PE}/profile_edit_extended_desc_pic": {"inputs": ["port gamepad layout preview"]},
    # (straight to their screens: no "checking for updates" dialog, which
    # asked the PC version's servers)
    f"{MT}/multiplayer_type_join_internet_item": {"set": {"string_index": 6}, "handlers": [
        f'<on event="a" run="mp type set mode" open="{MT}/join_game/join_game_screen"/>',
        f'<on event="start" run="mp type set mode" open="{MT}/join_game/join_game_screen"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    f"{MT}/multiplayer_type_create_internet_item": {"handlers": [
        '<on event="a" run="join controller to mp game"/>',
        f'<on event="a" run="mp type set mode" open="{MT}/connected/connected_map_select_wrapper"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    f"{MT}/multiplayer_type_join_direct_item": {"handlers": [
        f'<on event="a" run="mp type set mode" open="{MT}/join_game/join_game_screen"/>',
        f'<on event="start" run="mp type set mode" open="{MT}/join_game/join_game_screen"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    # (Co-op, after Create Game's: _coop)
    f"{MT}/multiplayer_type_select_list": {"insert_before": {
        f"{MT}/multiplayer_type_gametypes_item": [f'<child widget="{MT}/multiplayer_type_coop_item" y="309"/>'],
    }},
    # (the Map screen's and New Game's lists: SINGLEPLAYER or MULTIPLAYER
    # maps, the first row's chooser's (_map_kind); B on the Map screen goes
    # from a co-op level's difficulties back to the level, else out of the
    # screen: menu_functions.c's map list)
    f"{MT}/mp_map_select/mp_map_select_list_2": {"swap": {"main_menu/new_select/list_item_0": MAP_KIND_CHOOSER},
                                                 "handlers": [
        '<on event="created" run="mp level list initialize"/>',
        '<on event="deleted" run="mp level list dispose"/>',
        f'<on event="custom_activation" run="mp level select" open="{MT}/connected/gametype_select_screen_wrapper"/>',
        '<on event="b" run="port map list back"/>',
        '<on event="back" run="port map list back"/>',
    ]},
    "main_menu/solo_level_select/solo_level_select_list": {"swap": {"main_menu/new_select/list_item_0": MAP_KIND_CHOOSER},
                                                          "handlers": [
        '<on event="created" run="initialize sp level list solo"/>',
        '<on event="deleted" run="dispose sp level list"/>',
        '<on event="custom_activation" run="solo level set map" open="main_menu/difficulty_select/difficulty_select_list_screen"/>',
        '<on event="b" run="port mcc solo folder back"/>',
        '<on event="back" run="port mcc solo folder back"/>',
    ]},
    "main_menu/solo_level_select/solo_level_select_screen": {"handlers": [
        '<on event="b" run="port mcc solo folder back"/>',
        '<on event="back" run="port mcc solo folder back"/>',
    ]},
    f"{MT}/mp_map_select/mp_map_select_screen": {"handlers": [
        '<on event="created" run="net server defer start"/>',
        '<on event="b" run="port mcc host folder back"/>',
        '<on event="back" run="port mcc host folder back"/>',
    ]},
    # The host returns here after a round with no menu history. Back must
    # reopen the main menu when it closes the last screen, as the lobby does.
    f"{MT}/connected/connected_map_select_wrapper": {"set": {
        "flags": "pass_unhandled_to_focused_child pause_game main_menu_if_no_history tag_controller_index force_handle_mouse",
    }, "handlers": [
        '<on event="b" run="port mcc host folder back"/>',
        '<on event="back" run="port mcc host folder back"/>',
    ]},
    # (each description shows the other kind's maps too: a campaign level's
    # picture, name and words on the Map screen, a multiplayer map's on New
    # Game's)
    f"{MT}/mp_map_select/mp_map_right_item": {"children": [
        '<child widget="main_menu/new_select/mcc_folder_name"/>',
        '<child widget="main_menu/new_select/mcc_folder_help"/>',
        '<child widget="main_menu/solo_level_select/replay_level_right_name"/>',
        '<child widget="main_menu/solo_level_select/replay_level_right_pic"/>',
        '<child widget="main_menu/solo_level_select/replay_level_right_data"/>',
    ]},
    "main_menu/solo_level_select/replay_level_right_item": {"children": [
        '<child widget="main_menu/new_select/mcc_folder_name"/>',
        '<child widget="main_menu/new_select/mcc_folder_help"/>',
        f'<child widget="{MT}/mp_map_select/mp_map_right_name"/>',
        f'<child widget="{MT}/mp_map_select/mp_map_right_pic"/>',
        f'<child widget="{MT}/mp_map_select/mp_map_right_data"/>',
    ]},
    f"{MT}/join_game/header_join_game": {"children": [
        f'<child widget="{MT}/join_game/header_server_browser"/>',
        f'<child widget="{MT}/join_game/header_direct_link"/>',
    ]},
    # (the small font's line does not fit below their 4 units of offset)
    f"{MT}/join_game/ticker_player_info": {"set": {"text_y": 1}},
    # (the server browser's top-left tab: which games it lists, not Internet
    # or LAN, which are menu items of their own here; wider for its words, in
    # the small font of the counts beside it, and moved left to stay centred
    # in its tab: ce_menus.py's CHILD_OFFSETS)
    # (the tab behind it without CE's rounded box: the screen's border
    # picture already outlines the tab, and the two outlines clashed)
    f"{MT}/join_game/op_browser_mode": {"set": {"bitmap": None}},
    f"{MT}/join_game/browser_mode_spinner": {"set": {
        "string_list": None, "strings": "ALL GAMES|DEDICATED|P2P GAMES", "setting": "network.browser_source",
        "values": "all|dedicated|players", "width": 117, "footer_bounds": "7 120 19 126", "font": "ui\\small_ui",
        "text_y": 3}},
    # (the server browser's error panel: its words in a box of their own in
    # the error box's place, under its title and button; menu_functions.c's
    # lobby_browser_error hides the error box)
    f"{MT}/join_game/gamespy_error_fullscreen": {"insert_before": {"error/error_modal": [
        f'<child widget="{MT}/join_game/error_words" x="192" y="176"/>']}},
    # (wider to the left, for "SERVERS: 8 (5 dedicated)": ce_menus.py's
    # CHILD_OFFSETS keeps its right edge)
    f"{MT}/join_game/server_count_label": {"set": {"width": 210}},
    # (the page, when there is more than one: centred in the counts' panel,
    # between the players and the servers, whatever their numbers' widths;
    # menu_functions.c's lobby_browser_update places it)
    f"{MT}/join_game/page_count_label": {"set": {"align": "center"}},
    # (Filters' rows set the network.browser_* settings, as Network Setup's
    # SERVER BROWSER does: menu_functions.c's filters_show and
    # "gamespy update filter settings". SHOW MISSING MAPS has a third value,
    # those a host shares: Map Sharing downloads them)
    f"{MT}/join_game/filters/empty_servers_spinner": {"set": {
        "string_list": None, "strings": "NO|YES", "setting": "network.browser_show_empty", "values": "false|true"}},
    f"{MT}/join_game/filters/full_servers_spinner": {"set": {
        "string_list": None, "strings": "NO|YES", "setting": "network.browser_show_full", "values": "false|true"}},
    f"{MT}/join_game/filters/game_type_spinner": {"set": {
        "string_list": None, "strings": "ANY|CTF|SLAYER|ODDBALL|KING|RACE", "setting": "network.browser_gametype",
        "values": "any|ctf|slayer|oddball|king|race"}},
    f"{MT}/join_game/filters/installed_maps_spinner": {"set": {
        "string_list": None, "strings": "NO|YES|IF DOWNLOADABLE", "setting": "network.browser_maps",
        "values": "no|yes|downloadable"}},
    f"{MT}/join_game/ticker_rules_info": {"set": {"text_y": 1}},
    # (Item Options' loadout rows, over its buttons)
    "main_menu/settings_select/multiplayer_setup/item_options_edit/item_options_menu": {"insert_before": {
        "main_menu/settings_select/multiplayer_setup/item_options_edit/item_button_bar": [
            f'<child widget="main_menu/settings_select/multiplayer_setup/item_options_edit/op_map_weapons" x="54" y="163"/>',
            f'<child widget="main_menu/settings_select/multiplayer_setup/item_options_edit/op_loadout" x="54" y="193"/>',
            f'<child widget="main_menu/settings_select/multiplayer_setup/item_options_edit/op_primary_weapon" x="54" y="223"/>',
            f'<child widget="main_menu/settings_select/multiplayer_setup/item_options_edit/op_secondary_weapon" x="54" y="253"/>',
        ]}},
    # (Teamplay Options' voice chat and vote kick rows, over its buttons:
    # Server Setup's only, _teamplay_options_extras)
    f"{TEAMPLAY_EDIT}/teamplay_options_menu": {"insert_before": {
        f"{TEAMPLAY_EDIT}/teamplay_button_bar": [
            f'<child widget="{TEAMPLAY_EDIT}/op_{key}" x="54" y="{163 + TEAMPLAY_STEP * index}"/>'
            for index, (key, *_) in enumerate(TEAMPLAY_EXTRA_ROWS)]}},
    f"{TEAMPLAY_EDIT}/teamplay_options_help": {"set": {"top": TEAMPLAY_HELP_TOP,
                                                       "height": 414 - TEAMPLAY_HELP_TOP}},
    # (the PC's Vehicles row's Start opened Item Options)
    "main_menu/settings_select/multiplayer_setup/playlist_edit/playlist_edit_vehicles_list_item": {"handlers": [
        '<on event="a" open="main_menu/settings_select/multiplayer_setup/vehicle_options_edit/vehicle_options_screen"/>',
        '<on event="start" open="main_menu/settings_select/multiplayer_setup/vehicle_options_edit/vehicle_options_screen"/>',
        '<on event="left_mouse" run="mouse emit accept event"/>',
    ]},
    # (Direct Link's clipboard button in the place of the PC version's
    # Refresh, and Refresh in Get List's: the Server Browser's only, which
    # asks the public games' hosts again; "swap" puts another widget in a
    # child's place)
    f"{MT}/join_game/join_game_button_bar": {"swap": {
        f"{MT}/join_game/join_game_button_refresh": f"{MT}/join_game/button_clipboard",
        f"{MT}/join_game/join_game_button_update": f"{MT}/join_game/join_game_button_refresh",
    }},
    # (the profile's "Delta:" line under the Spartan, and DELTA, Delta
    # Profile, between DELETE and OK: their widgets are _profile_manager_extras';
    # the buttons narrower to fit five)
    f"{PM}/player_profile_extended_desc": {"children": [
        f'<child widget="{PM}/delta_line" x="428" y="296"/>',
    ]},
    f"{PM}/profile_manager_button_bar": {
        "insert_before": {f"{PM}/profile_manager_button_ok": [
            f'<child widget="{PM}/profile_manager_button_delta" x="246" y="1"/>']},
        "offsets": {f"{PM}/profile_manager_button_new": (6, 1), f"{PM}/profile_manager_button_delete": (126, 1),
                    f"{PM}/profile_manager_button_ok": (366, 1), "common_button_back": (486, 1)},
    },
    **{f"{PM}/profile_manager_button_{name}": {"set": {"width": 116}} for name in ("new", "delete", "ok")},
}

# The outer panel supplies the plasma behind these pictures and labels.
# The inset's translucent bitmap would dim a second rectangle inside it.
PREVIEW_CONTENT_WIDGETS = (
    "main_menu/campaign_select/load_level_right_item",
    "main_menu/gametype_select/gametype_right_item",
    f"{MT}/mp_map_select/mp_map_right_item",
    "main_menu/player_profiles_select/player_profile_right_item",
    f"{PE}/color_edit/color_right_item",
    "main_menu/solo_level_select/replay_level_right_item",
)
for preview in PREVIEW_CONTENT_WIDGETS:
    WIDGET_PATCHES.setdefault(preview, {}).setdefault("set", {})["bitmap"] = None


# frames added after a PC bitmap's (by our names): (the Xbox map's bitmap,
# its frame, the size drawn at, where in the widget). The profile settings'
# picture gets the Xbox's Controller Setup's pictures of its five button
# settings (its first four frames are the thumbstick settings'), which show
# 512 by 235 of their 512 by 512: drawn at 279 wide, in the middle of the
# picture's 279 by 202
XBOX_CONTROLLER_PICTURES = f"ui\\shell\\{PE.replace('/', chr(92))}\\controller_edit\\config_controller"
# the frames of a PC bitmap in another order (by our names): the frame (as
# the PC version numbers them) for each place. The profile settings' picture
# numbers its frames as the list its rows (CONTROLS shows Gamepads' picture,
# the controller; DISPLAY Video Setup's, ONLINE Network Setup's)
FRAME_ORDERS = {
    f"{PE}/profile_options": [0, 7, 2, 5, 4, 6, 8],
}
BITMAP_FRAMES = {
    f"{PE}/profile_options": [(XBOX_CONTROLLER_PICTURES, 4 + preset, 279, 279, 0, 34) for preset in range(5)],
}

# the titles this port has that the PC version has not, set as its headers
# are (port/assets/menus/port_svg): bitmap name, text
TITLES = {
    "main_menu/mods/header_mods": "MODS",
    f"{MT}/join_game/header_server_browser": "SERVER BROWSER",
    f"{MT}/join_game/header_direct_link": "DIRECT LINK",
    f"{MT}/join_game/header_password": "PASSWORD",
    f"{MT}/lobby/header_lobby": "GAME LOBBY",
    f"{MT}/coop/header_player_2": "PLAYER 2 PROFILE",
    f"{MT}/lobby/header_add_player": "ADD PLAYER",
    # (the Chupathingy menus' GAME SETUP and game type editor:
    # port/assets/menus/chupathingy/host_setup.xml; Server Setup's HOST
    # OPTIONS)
    f"{MT}/host_setup/header_game_setup": "GAME SETUP",
    f"{MT}/host_setup/header_edit_game_type": "EDIT GAME TYPE",
    f"{MT}/server_settings/header_host_options": "HOST OPTIONS",
}

# the titles of the Chupathingy menus' own screens, which their files name
# (port/assets/menus/chupathingy/delta_profile.xml): drawn as TITLES are
CHUPATHINGY_TITLES = {
    "chupathingy/delta_profile/header_delta_profile": "DELTA PROFILE",
    "chupathingy/delta_profile/header_privacy": "PRIVACY",
}


def title_backdrop(width: float) -> str:
    """a header's dark backdrop, as the PC headers' redraws have it, for text
    width units wide (the text is set over it in Cyborg Interface Gothic:
    ce_menus.py)"""
    return "\n".join([
        '<svg xmlns="http://www.w3.org/2000/svg" width="512" height="64" viewBox="0 0 512 64">',
        "  <defs>",
        '    <filter id="soft" filterUnits="userSpaceOnUse" x="-60" y="-60" width="632" height="184">',
        '      <feGaussianBlur stdDeviation="14.23 13.06"/>', "    </filter>",
        '    <mask id="cut" maskUnits="userSpaceOnUse" x="0" y="0" width="512" height="64">',
        '      <rect width="512" height="59" fill="#fff"/>', "    </mask>", "  </defs>",
        '  <g mask="url(#cut)">',
        f'    <rect x="29.08" y="28.05" width="{width + 28:.2f}" height="40.95" fill="#021931" fill-opacity="0.893" '
        'filter="url(#soft)"/>',
        "  </g>", "</svg>", ""])


# where the PC headers' text is (units of their 512x64), and its colour
TITLE_LEFT, TITLE_TOP, TITLE_CAP = 30.68, 33.5, 21.5
TITLE_COLOR = (0x29, 0x95, 0xFD, 255)


def _header(name: str, bitmap: str, platform=None) -> list:
    return _widget(name, [("controller", 1), ("left", 35), ("top", 11), ("width", 363), ("height", 59),
                          ("bitmap", bitmap), ("platform", platform)], [])


# a text field's B and Back do nothing of their own (the engine would go
# back from the field): its screen's (SCREEN_BACK) cancel the edit, else
# leave
FIELD_BACK = ['<on event="b"/>', '<on event="back"/>']
SCREEN_BACK = ['<on event="b" run="gamespy back handler"/>', '<on event="back" run="gamespy back handler"/>']


def _value_row(base: str, key: str, label_index: int, run: str) -> list:
    """a row of a label and a value the player sets (A edits it)"""
    lines = _widget(f"{base}/op_{key}", [("width", 512), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                    [f'<on event="a" run="{run}"/>', f'<on event="start" run="{run}"/>', *FIELD_BACK,
                     '<on event="left_mouse" run="mouse emit accept event"/>',
                     f'<child widget="{base}/{key}_label"/>', f'<child widget="{base}/{key}_value" x="230" y="1"/>'])
    lines += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 230), ("height", 22),
                                             ("string_list", f"{base}/labels"), ("string_index", label_index or None),
                                             ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13),
                                             ("text_y", 4)], [])
    lines += _widget(f"{base}/{key}_value", [("type", "text"), ("controller", 1), ("width", 280), ("height", 22),
                                             ("font", "ui\\small_ui"), ("color", "#FF2896FF"), ("align", "center"),
                                             ("text_y", 5), ("text_flags", "no_focus_test")], [])
    return lines


# the server browser's words (menu_functions.c's lobby_browser_update, in
# this order: its _browser_word_*): the line below the rows, the rows' status,
# the counts, and the error panel's
BROWSER_WORDS = [
    # (the chosen game's line: "12 of 16 players", and its state)
    "of", "players", "player", "under way", "full or starting",
    # (where it was listed, and what it needs)
    "Dedicated server by", "listed on", "master server", "master servers", "Dedicated server",
    "Hosted by a player (anonymous listing)", "Password required",
    "Needs the newer build: Settings > Network Setup > Check for updates",
    "Runs an older build: it can be joined once it updates",
    # (a join, as it goes: p2p_join_progress)
    "Asking the brokers for the host...", "The host answered: connecting (UDP hole punching)...",
    "Connected: joining the game...",
    "The host did not answer (offline, or its listing is stale)",
    "No route to the host: a forwarded port on either side helps",
    "The host refused: full", "The host refused: closed", "The host refused: banned",
    "The host refused: wrong password", "The host refused: another version", "The host refused: its invite changed",
    "Strict NAT: turn on UPnP, or forward a port",
    # (the list's state)
    "Internet play is off (Settings)", "The server browser is off (network.public_lobby)",
    "Looking for public games...", "Games on a newer version (update the game to join them):",
    "No public games found", "No games match the filters",
    "No master server answered: showing player-hosted games only",
    # (the counts: "SERVERS: 8 (3 dedicated)"; the rows' status)
    "dedicated", "JOINING", "NEWER", "OLDER", "FAILED", "LIVE", "CLOSED",
    # (the error panel: nothing can be listed)
    "Internet play is off:\\nSettings > Network Setup",
    "Neither the master servers\\nnor the brokers answer:\\ncheck the connection",
    # (a refusal added later, last so that the others keep their places)
    "The host refused: your player name",
    # (and a dedicated server's VPN policy's: port/linux/game/network_link.c)
    "The host blocks VPNs: link Discord in Settings > Network Setup",
    "The host refused: it allows no VPNs",
    "The host refused your Discord link: link it again",
    "The host refused: your Discord account is too new",
    "The host refused: your Discord account is in the game",
    "The host blocks VPNs: link Discord with its master (Settings > Network Setup)",
    "The host refused: too many players from your address",
    # (the line while Refresh's pings come in)
    "Refreshing...",
]


def _join_game_extras() -> list:
    """the browser's added titles, Direct Link's clipboard button, the
    password screen, and the browser's words"""
    base = f"{MT}/join_game"
    lines = _password_screen()
    lines += _strings(f"{base}/browser_words", BROWSER_WORDS)
    # (the error panel's words, in a box as the error box: its own text is
    # the game's error messages')
    lines += _widget(f"{base}/error_words", [("type", "text"), ("controller", 1), ("width", 280), ("height", 159),
                                             ("bitmap", "bitmaps/alert_bkd"), ("font", "ui\\large_ui"),
                                             ("color", "#FF2896FF"), ("text_x", 9),
                                             ("text_y", 35), ("text_flags", "no_focus_test")], [])
    lines += _header(f"{base}/header_server_browser", f"{base}/header_server_browser")
    lines += _header(f"{base}/header_direct_link", f"{base}/header_direct_link")
    lines += _widget(f"{base}/button_clipboard", [("type", "text"), ("width", 128), ("height", 24),
                                                  ("bitmap", "bitmaps/text_button_background"),
                                                  ("text", "PASTE LINK"), ("font", "ui\\small_ui"),
                                                  ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)],
                     ['<on event="a" run="direct ip connect go"/>', '<on event="start" run="direct ip connect go"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>'])
    return lines


def _password_screen() -> list:
    """the server browser's password screen: a game with a password chosen
    (menu_functions.c's lobby_browser_select), its password typed (shown as
    stars), JOIN GAME joins it if it is the game's; else its help says so"""
    base = f"{MT}/join_game/password"
    spec = {"screen": "password_screen", "spacing": 28, "help_top": 120,
            "header": ("header_password", f"{MT}/join_game/header_password")}
    extra = _value_row(base, "password", 0, "port password edit")
    extra += _button(f"{base}/button_defaults", 3, [])
    extra += _widget(f"{base}/button_ok", [("type", "text"), ("width", 128), ("height", 24),
                                           ("bitmap", "bitmaps/text_button_background"), ("text", "JOIN GAME"),
                                           ("font", "ui\\small_ui"), ("color", "#FFFFFFFF"), ("align", "center"),
                                           ("text_y", 2)],
                     ['<on event="a" run="port password join"/>', '<on event="start" run="port password join"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>'])
    extra += _strings(f"{base}/labels", ["PASSWORD:"])
    # (by its state: menu_functions.c's password_screen_update)
    extra += _strings(f"{base}/help_strings", [
        "",
        "Enter the game's password.",
        "Incorrect password.",
        "Could not join the game.",
    ])
    lines = _screen(base, spec, [(f"{base}/op_password", None)], ["port password update"],
                    ['<on event="created" run="port password init"/>'], extra)
    # (no Defaults: the bar is JOIN GAME and CANCEL; B goes back at once,
    # even while typing, which the screen starts with)
    lines = [line.replace(f'<child widget="{base}/button_defaults" y="1"/>', "") for line in lines]
    lines = [line.replace('<on event="b" back="true"/>', '<on event="b" run="port password back"/>')
             .replace('<on event="back" back="true"/>', '<on event="back" run="port password back"/>')
             for line in lines]
    return lines


def _server_settings() -> list:
    """Create Game's server settings (in the PC version's place): the game's
    name, the most players (up to the port's 128), its invite link, and
    whether the server browser lists it (PUBLIC or PRIVATE: an internet
    game's)"""
    base = f"{MT}/server_settings"
    spec = {"screen": "server_settings_screen", "spacing": 30, "help_top": 366,
            "help_height": 48, "help_font": "ui\\small_ui",
            "header": ("header_server_settings", f"{base}/header_server_settings")}
    rows, extra = [], []
    extra += _value_row(base, "server_name", 0, "ss edit server name")
    rows.append((f"{base}/op_server_name", None))
    extra += _widget(f"{base}/op_max_players", [("width", 512), ("height", 28),
                                                ("flags", "pass_unhandled_to_focused_child"),
                                                ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                     [f'<child widget="{base}/max_players_label"/>',
                      f'<child widget="{base}/max_players_spinner" x="320" y="1"/>'])
    extra += _widget(f"{base}/max_players_label", [("type", "text"), ("controller", 1), ("width", 300),
                                                   ("height", 22), ("string_list", f"{base}/labels"),
                                                   ("string_index", 1), ("font", "ui\\large_ui"),
                                                   ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    extra += _widget(f"{base}/max_players_spinner",
                     [("type", "spinner"), ("left", 3), ("top", 2), ("width", 147), ("height", 20),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                      ("strings", "|".join(str(count) for count in MAXIMUM_PLAYERS)), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 1),
                      ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                      ("header_bounds", "7 -6 19 0"), ("footer_bounds", "7 150 19 156")], [])
    rows.append((f"{base}/op_max_players", None))
    extra += _value_row(base, "invite", 2, "ss copy invite")
    rows.append((f"{base}/op_invite", None))
    # (PUBLIC or PRIVATE: menu_functions.c's server_settings_update)
    extra += _widget(f"{base}/op_listing", [("width", 512), ("height", 28),
                                            ("flags", "pass_unhandled_to_focused_child"),
                                            ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                     [f'<child widget="{base}/listing_label"/>',
                      f'<child widget="{base}/listing_spinner" x="320" y="1"/>'])
    extra += _widget(f"{base}/listing_label", [("type", "text"), ("controller", 1), ("width", 300),
                                               ("height", 22), ("string_list", f"{base}/labels"),
                                               ("string_index", 9), ("font", "ui\\large_ui"),
                                               ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    extra += _widget(f"{base}/listing_spinner",
                     [("type", "spinner"), ("left", 3), ("top", 2), ("width", 147), ("height", 20),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                      ("strings", "PUBLIC|PRIVATE"), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 1),
                      ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                      ("header_bounds", "7 -6 19 0"), ("footer_bounds", "7 150 19 156")],
                     ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
    rows.append((f"{base}/op_listing", None))
    # PASSWORD (a public internet game's: menu_functions.c's server_settings_update),
    # which players from the server browser must type
    extra += _value_row(base, "password", 10 + len(COOP_SETUP_SCREENS), "ss edit server password")
    rows.append((f"{base}/op_password", None))
    # MAP SHARING (map_share.c), a screen of its own as co-op's options are,
    # for any game: SETUP_OPTIONS_PLACE below it
    key, _, _, _ = MAP_SHARE_SETUP
    target = f"{base}/{key}/{key}_screen"
    extra += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
                                         ("flags", "pass_unhandled_to_focused_child"),
                                         ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                     [f'<on event="a" open="{target}"/>', f'<on event="start" open="{target}"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>',
                      f'<child widget="{base}/{key}_label"/>'])
    extra += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                                             ("string_list", f"{base}/labels"),
                                             ("string_index", 11 + len(COOP_SETUP_SCREENS)),
                                             ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13),
                                             ("text_y", 4)], [])
    rows.append((f"{base}/op_{key}", None, SETUP_OPTIONS_PLACE - 1))
    # co-op's options, in the place of the gametype's rows, which co-op hides
    # as multiplayer hides co-op's (menu_functions.c's server_settings_update):
    # rows opening their screens, as the gametype's options' do
    # (_setup_option_screen; COOP_SETUP_SCREENS)
    for index, (key, title, _, _) in enumerate(COOP_SETUP_SCREENS):
        target = f"{base}/{key}/{key}_screen"
        extra += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
                                             ("flags", "pass_unhandled_to_focused_child"),
                                             ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<on event="a" open="{target}"/>', f'<on event="start" open="{target}"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          f'<child widget="{base}/{key}_label"/>'])
        extra += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                                                 ("string_list", f"{base}/labels"), ("string_index", 10 + index),
                                                 ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13),
                                                 ("text_y", 4)], [])
        rows.append((f"{base}/op_{key}", None, SETUP_OPTIONS_PLACE + index))
    # the gametype's options for this game (the gametype editor's screens,
    # editing a copy of the gametype chosen: "port setup edit")
    for index, (key, screen) in enumerate(SETUP_OPTION_SCREENS):
        target = f"main_menu/settings_select/multiplayer_setup/{screen}"
        extra += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
                                             ("flags", "pass_unhandled_to_focused_child"),
                                             ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<on event="a" run="port setup edit" open="{target}"/>',
                          f'<on event="start" run="port setup edit" open="{target}"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          f'<child widget="{base}/{key}_label"/>', f'<child widget="{base}/{key}_value" x="230" y="1"/>'])
        extra += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 230), ("height", 22),
                                                 ("string_list", f"{base}/labels"), ("string_index", 3 + index),
                                                 ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13),
                                                 ("text_y", 4)], [])
        extra += _widget(f"{base}/{key}_value", [("type", "text"), ("controller", 1), ("width", 280), ("height", 22),
                                                 ("font", "ui\\small_ui"), ("color", "#FF2896FF"), ("align", "center"),
                                                 ("text_y", 5), ("text_flags", "no_focus_test")], [])
        rows.append((f"{base}/op_{key}", None, SETUP_OPTIONS_PLACE + index))
    # HOST OPTIONS: the host's rules of config.toml (HOST_OPTIONS' screen,
    # below), in co-op too
    target = f"{base}/host_options/{HOST_OPTIONS['screen']}"
    extra += _widget(f"{base}/op_host_options", [("width", 512), ("height", 28),
                                                ("flags", "pass_unhandled_to_focused_child"),
                                                ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                     [f'<on event="a" open="{target}"/>', f'<on event="start" open="{target}"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>',
                      f'<child widget="{base}/host_options_label"/>'])
    extra += _widget(f"{base}/host_options_label", [("type", "text"), ("controller", 1), ("width", 300),
                                                    ("height", 22), ("string_list", f"{base}/labels"),
                                                    ("string_index", 12 + len(COOP_SETUP_SCREENS)), ("font", "ui\\large_ui"),
                                                    ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
    rows.append((f"{base}/op_host_options", None, SETUP_OPTIONS_PLACE + len(SETUP_OPTION_SCREENS)))
    extra += _button(f"{base}/button_defaults", 3, [])
    extra += _widget(f"{base}/button_ok", [("type", "text"), ("width", 128), ("height", 24),
                                           ("bitmap", "bitmaps/text_button_background"), ("text", "START GAME"),
                                           ("font", "ui\\small_ui"), ("color", "#FFFFFFFF"), ("align", "center"),
                                           ("text_y", 2)],
                     [f'<on event="a" run="ss start game" open="{MT}/lobby/lobby_screen"/>',
                      f'<on event="start" run="ss start game" open="{MT}/lobby/lobby_screen"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>'])
    extra += _strings(f"{base}/labels", ["GAME NAME:", "MAXIMUM PLAYERS:", "INVITE LINK:", "GAME TYPE:",
                                         "PLAYER OPTIONS:", "ITEM OPTIONS:", "VEHICLE OPTIONS:", "INDICATOR OPTIONS:",
                                         "TEAMPLAY OPTIONS:", "LISTING:",
                                         *(f"{title}:" for _, title, _, _ in COOP_SETUP_SCREENS), "PASSWORD:",
                                         f"{MAP_SHARE_SETUP[1]}:", "HOST OPTIONS"])
    extra += _strings(f"{base}/help_strings", [
        "",
        "The game's name in the game list.",
        "The most players allowed in the game.",
        "Press %a-button to copy the invite link.",
        "Choose the gametype.",
        "Lives, health, shields and respawning.",
        "Weapons, grenades and starting equipment.",
        "Vehicles and their respawn time.",
        "The motion tracker and nav points.",
        "Friendly fire and team balance.",
        # (LISTING's, by its choice)
        "Anyone can join from the Server Browser.",
        "Only players with your invite link can join.",
        # (co-op's options' rows: COOP_SETUP_SCREENS)
        *(help_text for _, _, help_text, _ in COOP_SETUP_SCREENS),
        # (PASSWORD's)
        "Required to join from the Server Browser.",
        # (MAP SHARING's)
        MAP_SHARE_SETUP[2],
        # (HOST OPTIONS')
        "Team switching, chat filter, aim assist and port.",
        # (LISTING's PUBLIC, on a machine with a publisher key: menu_functions.c's
        # server_settings_update; last, its SERVER_LISTING_PUBLISHER_HELP)
        "Listed for everyone through the brokers, and on\\nthe master servers with your publisher key.",
    ])
    lines = _screen(base, spec, rows, ["server settings update"],
                    ['<on event="created" run="server settings init"/>'], extra, screen_children=[
                        '<child widget="main_menu/new_select/scroll_up_arrow" x="572" y="79"/>',
                        '<child widget="main_menu/new_select/scroll_down_arrow" x="572" y="321"/>',
                    ])
    # (co-op's options' screens, and map sharing's)
    for key, title, _, screen_rows in [*COOP_SETUP_SCREENS, MAP_SHARE_SETUP]:
        lines += _setup_option_screen(f"{base}/{key}", key, screen_rows, fit=True)
    # (no Defaults: the bar is START and CANCEL; B cancels the name's edit
    # first)
    lines = [line.replace(f'<child widget="{base}/button_defaults" y="1"/>', "") for line in lines]
    lines = [line.replace('<on event="b" back="true"/>', SCREEN_BACK[0])
             .replace('<on event="back" back="true"/>', SCREEN_BACK[1]) for line in lines]
    return lines


MAXIMUM_PLAYERS = [2, 4, 8, 12, 16, 24, 32, 48, 64, 96, 128]
# Server Setup's HOST OPTIONS: the host's rules of config.toml, as the
# Chupathingy menus' GAME SETUP has them (menu_functions.c), on a settings
# screen of their own
HOST_OPTIONS = {
    "screen": "host_options_screen",
    "header": ("header_host_options", f"{MT}/server_settings/header_host_options"),
    "spacing": 30,
    "rows": [
        ("TEAM SWITCHING:", "network.team_change", [("OFF", "off"), ("BALANCED", "balanced"), ("ALLOW", "allow")],
         "When players can change teams.",
         None),
        ("TEAM SWITCH MARGIN:", "network.team_change_margin", [(str(count), str(count)) for count in range(17)],
         "How uneven the teams can get when BALANCED.", None),
        ("CHAT FILTER:", "network.chat_filter", [("ON", "true"), ("OFF", "false")],
         "Block chat lines with blocked words.", None),
        ("MOUSE AIM ASSIST:", "network.block_mouse_aim_assist", [("ALLOWED", "false"), ("BLOCKED", "true")],
         "Allow or block aim assist for mouse players.",
         None),
        ("PLAYER NAMES:", "network.allow_player_names", [("OFF", "false"), ("ALLOWED", "true")],
         "Let players show names above heads.\nOff, as on the Xbox.", None),
        ("FOLLOW CAMERA:", "network.allow_follow_camera", [("OFF", "false"), ("ALLOWED", "true")],
         "Let players watch others while they wait to respawn.", None),
        ("PORT:", "network.tunnel_port", [("RANDOM", "0")] + [(str(port), str(port)) for port in range(2302, 2311)],
         "The UDP port for hosting. Forward it if friends can't join.",
         None),
    ],
}
# CO-OP OPTIONS' amounts of PER PLAYER (network.coop_enemies, percentages)
# and STATIC MULTIPLIER (network.coop_enemies_multiplier), as menu_functions.c's
# gametype_options have their values
COOP_ENEMIES_PERCENTAGES = [25, 50, 100, 150, 200]
COOP_ENEMIES_MULTIPLIERS = [2, 4, 8, 16, 32]
# co-op's Server Setup options, in screens of their own as the gametype's
# are (its rows: _server_settings), each its key, its title, its row's help
# and its rows (as TEAMPLAY_ROWS: each spinner's key, label, words and the
# help of each of them; menu_functions.c's gametype_options give their
# settings' values)
COOP_SETUP_SCREENS = [
    ("coop_options", "CO-OP OPTIONS", "Team wipes, friendly fire, enemies and collisions,\\nfor this game.", [
        ("coop_friendly_fire", "FRIENDLY FIRE:", ["OFF", "ON", "SHIELD ONLY", "EXPLOSIVES ONLY"], [
            "Players can not be hurt by weapons and explosives\\nfired by the other players.",
            "Players can be hurt by weapons or explosives\\nfired by the other players.",
            "Damage from the other players will only reduce\\nshields. Health will be unaffected.",
            "Players can be hurt by damage from explosives\\nfired by the other players.",
        ]),
        ("coop_extra_enemies", "EXTRA ENEMIES:", ["PER PLAYER", "STATIC MULTIPLIER", "NONE"], [
            "Enemy squads grow with the players: by the value of\\n'Per Player' for each player past the first.",
            "Enemy squads use 'Multiplier', however many players\\nthere are.",
            "Enemy squads are as the campaign has them.",
        ]),
        ("coop_extra_pickups", "EXTRA PICKUPS:", ["PER PLAYER", "STATIC MULTIPLIER", "NONE"], [
            "Pickups grow with the players: by the value of\\n'Per Player' for each player past the first.",
            "Pickups use 'Multiplier', up to eight times as many,\\nhowever many players there are.",
            "Pickups are as the campaign has them.",
        ]),
        ("coop_extra_vehicles", "EXTRA VEHICLES:", ["PER PLAYER", "STATIC MULTIPLIER", "NONE"], [
            "Vehicles respawn after a short drive. Each player past the first\\nadds two thirds of the 'Per Player' amount in extra vehicles.",
            "After a short drive, vehicles respawn with ('Multiplier' - 1) * 2/3\\nextra copies, rounded down, regardless of player count.",
            "Vehicles are as the campaign has them.",
        ]),
        ("coop_enemies_multiplier", "MULTIPLIER:", [f"{value}X" for value in COOP_ENEMIES_MULTIPLIERS],
         ["Static amounts for the options set to this mode.\\nPickups are capped at eight times as many."] * len(COOP_ENEMIES_MULTIPLIERS)),
        ("coop_enemies_per_player", "PER PLAYER:", [f"{value}%" for value in COOP_ENEMIES_PERCENTAGES],
         ["For each player past the first, options set to Per\\nPlayer get this much more (100%: as many again)."] *
         len(COOP_ENEMIES_PERCENTAGES)),
        ("coop_player_collisions", "PLAYER COLLISIONS:", ["ON", "OFF"], [
            "Players bump into each other, as in the campaign.",
            "Players walk through each other, so that no one\\nblocks a doorway. The AI's characters still block.",
        ]),
        # (network.coop_ally_friendly_fire: game_engine.c's
        # game_engine_friendly_damage)
        ("coop_ally_friendly_fire", "ALLY FRIENDLY FIRE:", ["ON", "OFF"], [
            "Players can hurt and kill their AI allies, as in\\nthe campaign.",
            "Players can not hurt their AI allies, so that no\\none can kill Keyes or the Marines a level needs.",
        ]),
        ("coop_team_wipe", "TEAM WIPE:", ["AUTO", "REVERT CHECKPOINT", "RESPAWN ONLY"], [
            "Private games revert the checkpoint; public games only respawn.\\nA changed team or missing save always uses respawn only.",
            "Revert the checkpoint after everyone dies. A changed\\nteam or missing save uses respawn only.",
            "Respawn at checkpoint positions after everyone dies.\\nThe world keeps its progress.",
        ]),
        ("coop_vehicle_riding", "VEHICLE RIDING:", ["ON", "OFF"], [VEHICLE_RIDING_HELP] * 2),
    ]),
    ("voice_options", "VOICE AND VOTING", "Voice chat, text chat and votes to kick a player,\\nfor this game.",
     TEAMPLAY_ROWS),
]
# Server Setup's map sharing (port/linux/game/map_share.c), for any game,
# laid out as co-op's options are (its key, its title, its row's help and
# its rows: menu_functions.c's gametype_options give their settings' values)
MAP_SHARE_UPLOADS = (256, 512, 1024, 2048, 4096, 8192, 16384, 20480, 51200, 102400, 256000)
MAP_SHARE_SETUP = ("map_share_options", "MAP SHARING",
                   "Sharing Custom Edition maps and MCC packages\\nwith joining players, and how fast.", [
    ("map_share", "SHARE MAPS:", ["ON", "OFF"], [
        "Share CE maps and MCC packages automatically.\\nMCC base resources must be installed locally.",
        "Players who join without the map cannot play.",
    ]),
    ("map_share_upload", "UPLOAD LIMIT:", [f"{kb} KB/S" if kb < 1024 else f"{kb // 1024} MB/S"
                                           for kb in MAP_SHARE_UPLOADS],
     ["The most you send of maps, so that the game\\nkeeps the rest of your upload."] * len(MAP_SHARE_UPLOADS)),
])
# (Server Setup's place of its options' rows, co-op's or the gametype's: after
# MAP SHARING's)
SETUP_OPTIONS_PLACE = 6
# (their screens' titles)
TITLES.update({f"{MT}/server_settings/{key}/header_{key}": title
               for key, title, _, _ in [*COOP_SETUP_SCREENS, MAP_SHARE_SETUP]})
# (the rows of a co-op options screen in one place, the one shown: PER
# PLAYER's and MULTIPLIER's, by EXTRA ENEMIES')
SETUP_OPTION_SAME_PLACE = set()


def _setup_option_screen(base: str, key: str, rows: list, fit: bool = False) -> list:
    """a screen of options laid out as the gametype's are (Teamplay
    Options'), its spinners setting config.toml's settings (menu_functions.c's
    "port setup options init" and "port setup options save", OK), each
    choice's help shown as the gametype's are ("game settings lists text
    update": the help strings, each spinner's choices' in turn)"""
    # Ten co-op rows can be visible together. Leave the full 28-unit frame on each
    # row and fit two lines of help above the button bar.
    coop = key == "coop_options"
    help_top = 356 if coop else 341
    lines = _widget(f"{base}/{key}_screen", [("width", 640), ("height", 480),
                                            ("flags", "pass_unhandled_to_focused_child"),
                                            ("bitmap", "bitmaps/gradient")],
                    [f'<child widget="{base}/header_{key}"/>', f'<child widget="{base}/{key}_menu"/>'])
    lines += _header(f"{base}/header_{key}", f"{base}/header_{key}")
    lines += _widget(f"{base}/{key}_help", [("type", "text"), ("controller", 1), ("left", 68), ("top", help_top),
                                           ("width", 482), ("height", 414 - help_top if coop else 79), ("string_list", f"{base}/cap_{key}"),
                                           ("font", "ui\\small_ui" if coop else "ui\\large_ui"), ("color", "#FFFFFFFF")], [])
    children = ['<data input="game settings lists text update"/>',
                '<on event="created" run="port setup options init"/>']
    # (30 apart; with fit, closer for longer lists, the last clear of the help
    # and the rows no taller than their spacing: Server Setup's, whose rows are all shown, as
    # OpenCE Options' are not)
    places = len([row_key for row_key, *_ in rows if row_key not in SETUP_OPTION_SAME_PLACE])
    spacing = min(30, (help_top - 1 - 73 - 28) // max(1, places - 1)) if fit else 30
    place = -1
    for row_key, *_ in rows:
        if row_key not in SETUP_OPTION_SAME_PLACE:
            place += 1
        children.append(f'<child widget="{base}/op_{row_key}" x="54" y="{73 + spacing * place}"/>')
    children.append(f'<child widget="{base}/{key}_button_bar" y="414"/>')
    lines += _widget(f"{base}/{key}_menu", [("type", "column_list"), ("width", 640), ("height", 480),
                                           ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                           ("description", f"{base}/{key}_help")], children)
    lines += _widget(f"{base}/{key}_button_bar", [("type", "column_list"), ("width", 640), ("height", 28),
                                                 ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     ['<data input="common button bar update"/>', f'<child widget="{base}/{key}_button_ok" x="380" y="1"/>',
                      '<child widget="common_button_cancel" x="510" y="1"/>'])
    lines += _button(f"{base}/{key}_button_ok", 1, ['<on event="a" run="port setup options save" back="true"/>',
                                                     '<on event="start" run="port setup options save" back="true"/>'])
    for index, (row_key, label, strings, _) in enumerate(rows):
        lines += _widget(f"{base}/op_{row_key}", [("width", 512), ("height", min(28, spacing)),
                                                 ("flags", "pass_unhandled_to_focused_child"),
                                                 ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<child widget="{base}/{row_key}_label"/>',
                          f'<child widget="{base}/{row_key}_spinner" x="286" y="1"/>'])
        lines += _widget(f"{base}/{row_key}_label", [("type", "text"), ("controller", 1), ("width", 300),
                                                     ("height", 22), ("string_list", f"{base}/{key}_labels"),
                                                     ("string_index", index), ("font", "ui\\large_ui"),
                                                     ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
        lines += _widget(f"{base}/{row_key}_spinner",
                         [("type", "spinner"), ("top", 2), ("width", 206), ("height", 20),
                          ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                          ("string_list", f"{base}/var_{row_key}"), ("font", "ui\\large_ui"),
                          ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4),
                          ("list_flags", "items_from_strings"),
                          ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                          ("header_bounds", "7 -13 19 -7"), ("footer_bounds", "7 208 19 214")],
                         ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
        lines += _strings(f"{base}/var_{row_key}", strings)
    lines += _strings(f"{base}/{key}_labels", [label for _, label, *_ in rows])
    lines += _strings(f"{base}/cap_{key}", [text for *_, helps in rows for text in helps])
    return lines
# Server Setup's rows of the gametype's options: the gametype editor's
# screens
SETUP_OPTION_SCREENS = [
    ("game_type", "playlist_edit/game_type_select/gametype_select_screen"),
    ("player_options", "player_options_edit/player_options_screen"),
    ("item_options", "item_options_edit/item_options_screen"),
    ("vehicle_options", "vehicle_options_edit/vehicle_options_screen"),
    ("indicator_options", "indicator_options_edit/indicator_options_screen"),
    ("team_options", "teamplay_options_edit/teamplay_options_screen"),
]


def _lobby() -> list:
    """the lobby the host's and the joining players wait in (the Xbox's
    pregame's functions, which need no widget of theirs): up to the port's
    128 players, scrolling; the game's map and gametype; the countdown"""
    base = f"{MT}/lobby"
    # (split screen: another controller's START joins it, its B leaves alone:
    # menu_functions.c's lobby_join. After a game it is the only screen,
    # network_game_reset_to_pregame_ui opening it in place of the Xbox's
    # pregame: leaving it goes to the main menu, as the PC version's postgame
    # screens do)
    lines = _widget(f"{base}/lobby_screen", [("width", 640), ("height", 480),
                                             ("flags", "pass_unhandled_to_focused_child main_menu_if_no_history"),
                                             ("bitmap", "bitmaps/gradient")],
                    ['<on event="created" run="port lobby open"/>',
                     '<on event="created" run="net server accept conx"/>',
                     '<on event="created" run="net server allow start"/>',
                     '<on event="b" run="port lobby leave" back="true"/>',
                     '<on event="back" run="port lobby leave" back="true"/>',
                     # (another controller's START joins, its ADD PLAYER too: both
                     # ask player 1's Y, which opens the 4-way screen as player 1's)
                     '<on event="start" run="port lobby join"/>',
                     f'<on event="y" run="port lobby add player" open="{base}/join4_screen"/>',
                     # (a dedicated server's map vote: its screen, opened as
                     # the vote begins by a posted X, and again with X while
                     # it runs: menu_functions.c's map_vote_lobby_check. Y is
                     # the 4-way join screen's)
                     f'<on event="x" run="port map vote open" open="{base}/map_vote/map_vote_screen" branch="true"/>',
                     '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                     f'<child widget="{base}/lobby_list"/>',
                     f'<child widget="{base}/header_lobby"/>',
                     f'<child widget="{base}/lobby_join_help"/>'])
    lines += _header(f"{base}/header_lobby", f"{base}/header_lobby")
    lines += _widget(f"{base}/lobby_join_help", [("type", "text"), ("controller", 1), ("left", 355), ("top", 446),
                                                 ("width", 275), ("height", 24), ("font", "ui\\small_ui"),
                                                 ("color", "#FF2896FF"), ("align", "right"), ("text_y", 5),
                                                 ("text_flags", "no_focus_test")], [])
    # (its rows: any controller's left and right switch its own player's team,
    # on the rows only, so that they move along the buttons)
    rows = [f'<child widget="{base}/list_item_{index}" x="20" y="{73 + 30 * index}"/>' for index in range(11)]
    lines += _widget(f"{base}/lobby_list", [("type", "column_list"), ("width", 640), ("height", 480),
                                            ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                            ("description", f"{base}/lobby_desc")],
                     ['<data input="net splitscreen prejoin players"/>', '<data input="port lobby update"/>',
                      *rows,
                      f'<child widget="{base}/lobby_button_bar" y="414"/>'])
    for index in range(11):
        lines += _widget(f"{base}/list_item_{index}",
                         [("width", 390), ("height", 28),
                          ("bitmap", "bitmaps/sel_list_item_bkd_top" if index == 0 else "bitmaps/sel_list_item_bkd"),
                          ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3)],
                         ['<on event="left right" run="swap player team"/>',
                          '<child widget="main_menu/new_select/list_item_text" x="25"/>',
                          '<child widget="main_menu/new_select/list_item_arrows"/>'])
    lines += _widget(f"{base}/lobby_desc", [("width", 640), ("height", 480)],
                     ['<child widget="main_menu/current_profile_name"/>',
                      f'<child widget="{base}/lobby_right_item" x="22" y="2"/>'])
    lines += _widget(f"{base}/lobby_right_item", [("controller", 1), ("left", 406), ("top", 75), ("width", 162),
                                                  ("height", 326)],
                     # (a campaign level's picture and name in place of the
                     # map's, for network co-op: menu_functions.c's
                     # lobby_map_show)
                     [f'<child widget="{base}/lobby_map_pic"/>', f'<child widget="{base}/lobby_map_name"/>',
                      '<child widget="main_menu/solo_level_select/replay_level_right_pic"/>',
                      '<child widget="main_menu/solo_level_select/replay_level_right_name"/>',
                      f'<child widget="{base}/lobby_game_data"/>'])
    lines += _widget(f"{base}/lobby_map_pic", [("controller", 1), ("left", 419), ("top", 87), ("width", 140),
                                               ("height", 114), ("bitmap", "ui\\shell\\bitmaps\\mp_map_grafix")], [])
    lines += _widget(f"{base}/lobby_map_name", [("type", "text"), ("controller", 1), ("left", 417), ("top", 204),
                                                ("width", 146), ("height", 43), ("string_list", "main_menu/mp_map_list"),
                                                ("font", "ui\\large_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/lobby_game_data", [("type", "text"), ("controller", 1), ("left", 417), ("top", 250),
                                                 ("width", 146), ("height", 144), ("font", "ui\\small_ui"),
                                                 ("color", "#FF2896FF")], [])
    # (its words: menu_functions.c's lobby_update. "<name> - dedicated": the
    # game's host is a dedicated server)
    lines += _strings(f"{base}/lobby_words", ["dedicated"])
    lines += _widget(f"{base}/lobby_button_bar", [("type", "column_list"), ("width", 640), ("height", 28),
                                                  ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     # (SWITCH TEAM first: hidden in a game without teams, which
                     # moves the focus to the first shown, START NOW; at the end
                     # it traps none)
                     [f'<child widget="{base}/lobby_button_team" x="120" y="1"/>',
                      f'<child widget="{base}/lobby_button_start" x="250" y="1"/>',
                      f'<child widget="{base}/lobby_button_add" x="380" y="1"/>',
                      f'<child widget="{base}/lobby_button_leave" x="510" y="1"/>'])
    for key, caption, handlers in (
        ("add", "ADD PLAYER", [f'<on event="a" run="port lobby add player" open="{base}/join4_screen"/>',
                               f'<on event="start" run="port lobby add player" open="{base}/join4_screen"/>']),
        ("team", "SWITCH TEAM", ['<on event="a" run="swap player team"/>', '<on event="start" run="swap player team"/>']),
        ("start", "START NOW", ['<on event="a" run="net game speed start"/>',
                                '<on event="start" run="net game speed start"/>']),
        ("leave", "LEAVE", ['<on event="a" run="mouse emit back event"/>',
                            '<on event="start" run="mouse emit back event"/>'])):
        lines += _widget(f"{base}/lobby_button_{key}", [("type", "text"), ("width", 128), ("height", 24),
                                                       ("bitmap", "bitmaps/text_button_background"),
                                                       ("text", caption), ("font", "ui\\small_ui"),
                                                       ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)],
                         handlers + ['<on event="left_mouse" run="mouse emit accept event"/>'])
    # a dedicated server's map vote (network_map_vote.c), as the lobby: its
    # choices a row each (A votes), the focused one's map at the right with the
    # time left; B (or the vote's end) goes back to the lobby
    vote = f"{base}/map_vote"
    lines += _widget(f"{vote}/map_vote_screen", [("width", 640), ("height", 480),
                                                 ("flags", "pass_unhandled_to_focused_child"),
                                                 ("bitmap", "bitmaps/gradient")],
                     ['<on event="b" back="true"/>', '<on event="back" back="true"/>',
                      '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                      f'<child widget="{vote}/map_vote_list"/>',
                      f'<child widget="{vote}/map_vote_title"/>'])
    lines += _widget(f"{vote}/map_vote_title", [("type", "text"), ("controller", 1), ("left", 30), ("top", 30),
                                                ("width", 580), ("height", 36), ("text", "VOTE FOR THE NEXT GAME"),
                                                ("font", "ui\\large_ui"), ("color", "#FFFFFFFF"),
                                                ("text_flags", "no_focus_test")], [])
    vote_rows = [f'<child widget="{vote}/list_item_{index}" x="20" y="{73 + 30 * index}"/>' for index in range(8)]
    lines += _widget(f"{vote}/map_vote_list", [("type", "column_list"), ("width", 640), ("height", 480),
                                               ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                               ("description", f"{vote}/map_vote_desc")],
                     ['<data input="port map vote update"/>', *vote_rows,
                      f'<child widget="{vote}/map_vote_button_bar" y="414"/>'])
    for index in range(8):
        lines += _widget(f"{vote}/list_item_{index}",
                         [("width", 390), ("height", 28),
                          ("bitmap", "bitmaps/sel_list_item_bkd_top" if index == 0 else "bitmaps/sel_list_item_bkd"),
                          ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3)],
                         ['<on event="a" run="port map vote choose"/>',
                          '<on event="start" run="port map vote choose"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          '<child widget="main_menu/new_select/list_item_text" x="25"/>',
                          '<child widget="main_menu/new_select/list_item_arrows"/>'])
    lines += _widget(f"{vote}/map_vote_desc", [("width", 640), ("height", 480)],
                     ['<child widget="main_menu/current_profile_name"/>',
                      f'<child widget="{base}/lobby_right_item" x="22" y="2"/>'])
    lines += _widget(f"{vote}/map_vote_button_bar", [("type", "column_list"), ("width", 640), ("height", 28),
                                                     ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     [f'<child widget="{vote}/map_vote_button_lobby" x="510" y="1"/>'])
    lines += _widget(f"{vote}/map_vote_button_lobby", [("type", "text"), ("width", 128), ("height", 24),
                                                       ("bitmap", "bitmaps/text_button_background"),
                                                       ("text", "LOBBY"), ("font", "ui\\small_ui"),
                                                       ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)],
                     ['<on event="a" run="mouse emit back event"/>', '<on event="start" run="mouse emit back event"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>'])
    # a split screen player's profile, chosen as they join the lobby (any
    # controller's presses: Co-op's rows; the host's countdown waits)
    lines += _widget(f"{base}/player_profile_screen", [("width", 640), ("height", 480),
                                                       ("flags", "pass_unhandled_to_focused_child"),
                                                       ("bitmap", "bitmaps/gradient")],
                     ['<on event="created" run="net server defer start"/>',
                      '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                      f'<child widget="{base}/player_profile_list"/>',
                      f'<child widget="{base}/header_add_player"/>',
                      f'<child widget="{base}/player_profile_help" x="20" y="416"/>'])
    lines += _header(f"{base}/header_add_player", f"{base}/header_add_player")
    lines += _widget(f"{base}/player_profile_list",
                     [("type", "column_list"), ("width", 640), ("height", 480),
                      ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                      ("description", "main_menu/profile_manager/player_profile_extended_desc")],
                     ['<data input="3wide player profile list update"/>',
                      '<on event="created" run="port lobby player list initialize"/>',
                      '<on event="deleted" run="player profile list dispose"/>',
                      '<on event="custom_activation" run="port lobby player choose" back="true" branch="true"/>',
                      *[f'<child widget="{MT}/coop/list_item_{index}" x="20" y="{73 + 30 * index}"/>'
                        for index in range(11)],
                      f'<child widget="{MT}/coop/player_2_button_bar" y="414"/>'])
    lines += _widget(f"{base}/player_profile_help", [("type", "text"), ("width", 350), ("height", 24),
                                                     ("text", "Choose the new player's profile."),
                                                     ("font", "ui\\small_ui"), ("color", "#FF2896FF"), ("text_y", 5),
                                                     ("text_flags", "no_focus_test")], [])
    # a game under way's lobby, before joining it (the browser's rows of
    # games in progress): what its advertisement tells, JOIN GAME. Split
    # screen players join here, as in the lobby, before JOIN GAME: the game
    # starts at once for the machine, with the players it brings
    lines += _widget(f"{base}/preview_screen", [("width", 640), ("height", 480),
                                                ("flags", "pass_unhandled_to_focused_child"),
                                                ("bitmap", "bitmaps/gradient")],
                     ['<on event="created" run="port lobby open"/>',
                      '<on event="b" run="port lobby preview leave" back="true"/>',
                      '<on event="back" run="port lobby preview leave" back="true"/>',
                      '<on event="start" run="port lobby preview add"/>',
                      f'<on event="y" run="port lobby add player" open="{base}/join4_screen"/>',
                      '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                      f'<child widget="{base}/preview_list"/>',
                      f'<child widget="{base}/header_lobby"/>',
                      f'<child widget="{base}/lobby_join_help"/>'])
    lines += _widget(f"{base}/preview_list", [("type", "column_list"), ("width", 640), ("height", 480),
                                              ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                              ("description", f"{base}/lobby_desc")],
                     ['<data input="port lobby preview update"/>',
                      f'<child widget="{base}/preview_status" x="30" y="75"/>',
                      f'<child widget="{base}/preview_button_bar" y="414"/>'])
    lines += _widget(f"{base}/preview_status", [("type", "text"), ("controller", 1), ("width", 360), ("height", 300),
                                                ("font", "ui\\large_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/preview_button_bar", [("type", "column_list"), ("width", 640), ("height", 28),
                                                    ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     [f'<child widget="{base}/preview_button_join" x="250" y="1"/>',
                      f'<child widget="{base}/preview_button_add" x="380" y="1"/>',
                      f'<child widget="{base}/preview_button_back" x="510" y="1"/>'])
    for key, caption, run in (("join", "JOIN GAME", "port lobby preview join"),
                              ("add", "ADD PLAYER", "port lobby add player"),
                              ("back", "BACK", "mouse emit back event")):
        opened = f' open="{base}/join4_screen"' if key == "add" else ""
        lines += _widget(f"{base}/preview_button_{key}", [("type", "text"), ("width", 128), ("height", 24),
                                                         ("bitmap", "bitmaps/text_button_background"),
                                                         ("text", caption), ("font", "ui\\small_ui"),
                                                         ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)],
                         [f'<on event="a" run="{run}"{opened}/>', f'<on event="start" run="{run}"{opened}/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>'])
    lines += _join4(base)
    return lines


def _join4(base: str) -> list:
    """ADD PLAYER's screen: the Xbox's split screen profile select (its own
    widgets and bitmaps, ui\\shell\\...\\4way_profile_select), a quarter for
    each controller. A controller not playing presses A to join, chooses its
    profile on the Xbox's spinner ("player profile list initialize": one no
    other player has) and presses A to select it; B goes back a step. A
    selected or playing quarter's A (or Enter) brings the players who
    selected theirs into the lobby, player 1's B goes back without them. The
    keyboard's SPACE makes the keyboard player 1 alone, freeing the gamepad
    it shared to join (menu_functions.c's join4). Each quarter takes its own
    controller's presses (pc_menu_screen_routes_by_controller)"""
    xbox = "ui\\shell\\main_menu\\multiplayer_type_select\\split_screen\\4way_profile_select\\"
    connected = "ui\\shell\\main_menu\\multiplayer_type_select\\connected\\4way_profile_select\\"
    quarters = [(70, 76), (328, 76), (70, 242), (328, 242)]
    lines = _widget(f"{base}/join4_screen",
                    [("width", 640), ("height", 480), ("bitmap", "ui\\shell\\bitmaps\\gradient"),
                     ("flags", "pass_unhandled_to_focused_child no_focused_child pass_unhandled_to_all_children "
                               "pass_handled_to_all_children")],
                    ['<on event="created" run="port join4 open"/>',
                     '<on event="created" run="net server defer start"/>',
                     # (player 1's B, Escape: back without them; a screen
                     # with no B of its own goes back at any controller's,
                     # before its quarters see it)
                     '<on event="b" run="port join4 back" back="true"/>',
                     '<on event="back" run="port join4 back" back="true"/>',
                     '<data input="port join4 update"/>',
                     f'<child widget="{xbox}header_select_profile"/>',
                     *[f'<child widget="{base}/join4_qtr_join" controller="{index + 1}" x="{x}" y="{y}"/>'
                       for index, (x, y) in enumerate(quarters)],
                     '<child widget="ui\\shell\\main_menu\\button_key"/>',
                     f'<child widget="{base}/join4_hint" x="30" y="419"/>'])
    # (a quarter for a controller not playing: "Press A to Join"; the screen
    # sends a player's quarter "black" (their profile) and the quarter of the
    # controller whose START opened it "white" (its spinner): join4_open. Each
    # quarter has the Xbox's plasma behind it, nifty_fx, as its own do)
    lines += _widget(f"{base}/join4_qtr_join",
                     [("width", 255), ("height", 165), ("bitmap", "ui\\shell\\bitmaps\\split_screen_bkd"),
                      ("flags", "pass_unhandled_to_focused_child nifty_fx")],
                     [f'<on event="black" run="port join4 playing" replace="{base}/join4_qtr_playing"/>',
                      f'<on event="white" run="port join4 opener" replace="{base}/join4_qtr_select"/>',
                      f'<on event="a" run="port join4 join" replace="{base}/join4_qtr_select"/>',
                      f'<on event="start" run="port join4 join" replace="{base}/join4_qtr_select"/>',
                      # (a widget with no B of its own goes back at it)
                      '<on event="b"/>', '<on event="back"/>',
                      f'<child widget="{connected}press_start_to_join" x="54" y="20"/>',
                      f'<child widget="{connected}press_start_to_join_controller"/>'])
    lines += _widget(f"{base}/join4_qtr_select",
                     [("width", 254), ("height", 164), ("bitmap", f"{xbox}4way_profile_border"),
                      ("flags", "pass_unhandled_to_focused_child nifty_fx")],
                     ['<on event="created" run="port join4 choosing"/>',
                      f'<on event="a" run="port join4 select" replace="{base}/join4_qtr_ready"/>',
                      f'<on event="start" run="port join4 select" replace="{base}/join4_qtr_ready"/>',
                      f'<on event="b" run="port join4 leave" replace="{base}/join4_qtr_join"/>',
                      '<on event="back"/>',
                      f'<child widget="{xbox}qtr_screen_profile_color_pic"/>',
                      f'<child widget="{xbox}qtr_screen_profile_desc"/>',
                      f'<child widget="{xbox}qtr_screen_profile_spinner"/>'])
    selected = [f'<child widget="{xbox}qtr_screen_profile_color_pic_selected"/>',
                f'<child widget="{xbox}qtr_screen_profile_selected_text"/>',
                f'<child widget="{xbox}qtr_screen_profile_selected_name"/>']
    lines += _widget(f"{base}/join4_qtr_ready",
                     [("width", 254), ("height", 164), ("bitmap", f"{xbox}4way_profile_border"),
                      ("flags", "nifty_fx")],
                     ['<on event="created" run="port join4 ready"/>',
                      '<on event="a" run="port join4 done" back="true"/>',
                      '<on event="start" run="port join4 done" back="true"/>',
                      f'<on event="b" run="port join4 unready" replace="{base}/join4_qtr_select"/>',
                      '<on event="back"/>',
                      *selected])
    # (a player in the game already)
    lines += _widget(f"{base}/join4_qtr_playing",
                     [("width", 254), ("height", 164), ("bitmap", f"{xbox}4way_profile_border"),
                      ("flags", "nifty_fx")],
                     ['<on event="a" run="port join4 done" back="true"/>',
                      '<on event="start" run="port join4 done" back="true"/>',
                      '<on event="b"/>', '<on event="back"/>',
                      *selected])
    lines += _widget(f"{base}/join4_hint", [("type", "text"), ("width", 345), ("height", 24),
                                            ("font", "ui\\small_ui"), ("color", "#FF2896FF"),
                                            ("text_flags", "no_focus_test")], [])
    return lines


def _coop() -> list:
    """Co-op, the campaign for two players on this machine in split screen
    (the Xbox's Cooperative Play): Multiplayer's CO-OP CAMPAIGN, then player
    2's profile, chosen with player 2's controller (its rows take any
    controller's presses, as the shared rows do only controller 1's), then
    New Game's levels and difficulty, which either player's controller uses
    (ui_widget.c's widget_takes_events_of_controller; menu_functions.c's
    coop_begin)"""
    base = f"{MT}/coop"
    lines = _widget(f"{MT}/multiplayer_type_coop_item",
                    [("type", "text"), ("left", 51), ("width", 232), ("height", 32), ("bitmap", "bitmaps/list_item_bkd"),
                     ("string_list", f"{MT}/multiplayer_options"), ("string_index", 7), ("font", "ui\\large_ui"),
                     ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 5)],
                    [f'<on event="a" run="port coop begin" open="{base}/player_2_profile_screen" branch="true"/>',
                     f'<on event="start" run="port coop begin" open="{base}/player_2_profile_screen" branch="true"/>',
                     '<on event="left_mouse" run="mouse emit accept event"/>'])
    lines += _widget(f"{base}/player_2_profile_screen", [("width", 640), ("height", 480),
                                                         ("flags", "pass_unhandled_to_focused_child"),
                                                         ("bitmap", "bitmaps/gradient")],
                     ['<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                      f'<child widget="{base}/player_2_profile_list"/>',
                      f'<child widget="{base}/header_player_2"/>',
                      f'<child widget="{base}/player_2_help" x="20" y="416"/>'])
    lines += _header(f"{base}/header_player_2", f"{base}/header_player_2")
    rows = [f'<child widget="{base}/list_item_{index}" x="20" y="{73 + 30 * index}"/>' for index in range(11)]
    lines += _widget(f"{base}/player_2_profile_list",
                     [("type", "column_list"), ("width", 640), ("height", 480),
                      ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                      ("description", "main_menu/profile_manager/player_profile_extended_desc")],
                     ['<data input="3wide player profile list update"/>',
                      '<on event="created" run="port coop player 2 list initialize"/>',
                      '<on event="deleted" run="player profile list dispose"/>',
                      '<on event="custom_activation" run="port coop player 2" '
                      'open="main_menu/solo_level_select/solo_level_select_screen" branch="true"/>',
                      *rows, f'<child widget="{base}/player_2_button_bar" y="414"/>'])
    for index in range(11):
        lines += _widget(f"{base}/list_item_{index}",
                         [("width", 390), ("height", 28),
                          ("bitmap", "bitmaps/sel_list_item_bkd_top" if index == 0 else "bitmaps/sel_list_item_bkd"),
                          ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3)],
                         ['<on event="a" run="single prev cl item activated"/>',
                          '<on event="start" run="single prev cl item activated"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          '<child widget="main_menu/new_select/list_item_text" x="25"/>',
                          '<child widget="main_menu/new_select/list_item_arrows"/>'])
    lines += _widget(f"{base}/player_2_help", [("type", "text"), ("width", 350), ("height", 24),
                                               ("text", "Player 2, choose a profile."),
                                               ("font", "ui\\small_ui"), ("color", "#FF2896FF"), ("text_y", 5),
                                               ("text_flags", "no_focus_test")], [])
    lines += _widget(f"{base}/player_2_button_bar", [("type", "column_list"), ("width", 640), ("height", 28),
                                                     ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     ['<data input="common button bar update"/>',
                      '<child widget="main_menu/profile_manager/profile_manager_button_ok" x="380" y="1"/>',
                      '<child widget="common_button_back" x="510" y="1"/>'])
    return lines


def _item_options_extras() -> list:
    """Item Options' rows of the port's: the map's weapons (YES or NO), and
    the loadout, CATEGORY (the weapon set) or CUSTOM (each player's primary
    and secondary weapons)"""
    base = "main_menu/settings_select/multiplayer_setup/item_options_edit"
    lines = []
    for key, strings, label in (("map_weapons", "var_map_weapons", 8), ("loadout", "var_loadout", 5),
                                ("primary_weapon", "var_loadout_weapon", 6),
                                ("secondary_weapon", "var_loadout_weapon", 7)):
        lines += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
                                               ("flags", "pass_unhandled_to_focused_child"),
                                               ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<child widget="{base}/{key}_label"/>',
                          f'<child widget="{base}/{key}_spinner" x="286" y="1"/>'])
        lines += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1), ("width", 300), ("height", 22),
                                                   ("string_list", f"{base}/item_options_labels"),
                                                   ("string_index", label), ("font", "ui\\large_ui"),
                                                   ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
        lines += _widget(f"{base}/{key}_spinner",
                         [("type", "spinner"), ("top", 2), ("width", 206), ("height", 20),
                          ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                          ("string_list", f"{base}/{strings}"), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                          ("align", "center"), ("text_y", 4), ("list_flags", "items_from_strings"),
                          ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                          ("header_bounds", "7 -13 19 -7"), ("footer_bounds", "7 208 19 214")],
                         ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
    lines += _strings(f"{base}/var_map_weapons", ["YES", "NO"])
    lines += _strings(f"{base}/var_loadout", ["CATEGORY", "CUSTOM"])
    lines += _strings(f"{base}/var_loadout_weapon", LOADOUT_WEAPONS)
    return lines


def _vehicle_options_extras() -> list:
    """the gametype's riding rule, a row of the vehicle options"""
    base = VEHICLE_EDIT
    lines = []
    key, label_index, words = "vehicle_riding", 9, ["ON", "OFF"]
    lines += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
        ("flags", "pass_unhandled_to_focused_child"), ("bitmap", "bitmaps/option_bkds"),
        ("color", "#FF2896FF")], [f'<child widget="{base}/{key}_label"/>',
        f'<child widget="{base}/{key}_spinner" x="286" y="1"/>'])
    lines += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1),
        ("width", 280), ("height", 22), ("string_list", f"{base}/vehicle_options_labels"),
        ("string_index", label_index), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
        ("text_x", 13), ("text_y", 4)], [])
    lines += _widget(f"{base}/{key}_spinner", [("type", "spinner"), ("top", 2),
        ("width", 206), ("height", 20), ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
        ("string_list", f"{base}/var_{key}"), ("font", "ui\\large_ui"),
        ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4),
        ("list_flags", "items_from_strings"), ("header_bitmap", "bitmaps/arrow_sm_left"),
        ("footer_bitmap", "bitmaps/arrow_sm_right"), ("header_bounds", "7 -13 19 -7"),
        ("footer_bounds", "7 208 19 214")], ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
    lines += _strings(f"{base}/var_{key}", words)
    return lines


def _player_options_extras() -> list:
    """The host's aim-assist policy and shield effects, hidden while editing
    saved gametypes."""
    base = PLAYER_EDIT
    lines = []
    for key, label_index, words in (("aim_assist", 8, ["ALLOWED", "BLOCK M+KB"]),
                                    ("shield_effects", 9, SHIELD_EFFECTS)):
        lines += _widget(f"{base}/op_{key}", [("width", 512), ("height", 28),
            ("flags", "pass_unhandled_to_focused_child"), ("bitmap", "bitmaps/option_bkds"),
            ("color", "#FF2896FF")], [f'<child widget="{base}/{key}_label"/>',
            f'<child widget="{base}/{key}_spinner" x="286" y="1"/>'])
        lines += _widget(f"{base}/{key}_label", [("type", "text"), ("controller", 1),
            ("width", 280), ("height", 22), ("string_list", f"{base}/player_options_labels"),
            ("string_index", label_index), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
            ("text_x", 13), ("text_y", 4)], [])
        lines += _widget(f"{base}/{key}_spinner", [("type", "spinner"), ("top", 2),
            ("width", 206), ("height", 20), ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
            ("string_list", f"{base}/var_{key}"), ("font", "ui\\large_ui"),
            ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4),
            ("list_flags", "items_from_strings"), ("header_bitmap", "bitmaps/arrow_sm_left"),
            ("footer_bitmap", "bitmaps/arrow_sm_right"), ("header_bounds", "7 -13 19 -7"),
            ("footer_bounds", "7 208 19 214")], ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
    return lines + _strings(f"{base}/var_aim_assist", ["ALLOWED", "BLOCK M+KB"]) + \
        _strings(f"{base}/var_shield_effects", SHIELD_EFFECTS)


def _opence_options() -> list:
    """the gametype editor's OPENCE OPTIONS: its row, after the editor's own
    (as they are laid out), and its screen, as the gametype's options' are
    (_setup_option_screen), its spinners the gametype's (menu_functions.c's
    gametype_options), its header its words (no picture of its own)"""
    lines = _setup_option_screen(OPENCE_EDIT, "opence", OPENCE_ROWS)
    lines = [line.replace("port setup options init", "mp profile init opence options")
             .replace("port setup options save", "mp profile set opence options")
             .replace(f'bitmap="{OPENCE_EDIT}/header_opence"',
                      'type="text" text="OPENCE OPTIONS" font="ui\\large_ui" color="#FFFFFFFF" text_x="13" text_y="16"')
             for line in lines]
    lines += _widget(OPENCE_ITEM, [("type", "text"), ("left", 51), ("top", 309), ("width", 232), ("height", 32),
                                   ("bitmap", "bitmaps/list_item_bkd"), ("text", "OPENCE OPTIONS"),
                                   ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 5)],
                     [f'<on event="a" open="{OPENCE_EDIT}/opence_screen"/>',
                      f'<on event="start" open="{OPENCE_EDIT}/opence_screen"/>',
                      '<on event="left_mouse" run="mouse emit accept event"/>'])
    return lines


def _teamplay_options_extras() -> list:
    """Teamplay Options' rows of the port's: the gametype's FORCE TEAM
    SPAWNS (game_engine.c), then the host's voice chat
    (port/linux/game/network_voice.c) and vote kicks (network_votekick.c),
    in Server Setup's copy only (menu_functions.c's gametype_options_init),
    kept in config.toml"""
    lines = []
    for index, (key, label, strings, _) in enumerate(TEAMPLAY_EXTRA_ROWS):
        lines += _widget(f"{TEAMPLAY_EDIT}/op_{key}", [("width", 512), ("height", 28),
                                                       ("flags", "pass_unhandled_to_focused_child"),
                                                       ("bitmap", "bitmaps/option_bkds"), ("color", "#FF2896FF")],
                         [f'<child widget="{TEAMPLAY_EDIT}/{key}_label"/>',
                          f'<child widget="{TEAMPLAY_EDIT}/{key}_spinner" x="286" y="1"/>'])
        lines += _widget(f"{TEAMPLAY_EDIT}/{key}_label", [("type", "text"), ("controller", 1), ("width", 300),
                                                          ("height", 22),
                                                          ("string_list", f"{TEAMPLAY_EDIT}/teamplay_options_labels"),
                                                          ("string_index", 3 + index), ("font", "ui\\large_ui"),
                                                          ("color", "#FF2896FF"), ("text_x", 13), ("text_y", 4)], [])
        lines += _widget(f"{TEAMPLAY_EDIT}/{key}_spinner",
                         [("type", "spinner"), ("top", 2), ("width", 206), ("height", 20),
                          ("flags", "pass_unhandled_to_focused_child left_right_tabs_items"),
                          ("string_list", f"{TEAMPLAY_EDIT}/var_{key}"), ("font", "ui\\large_ui"),
                          ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4),
                          ("list_flags", "items_from_strings"),
                          ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                          ("header_bounds", "7 -13 19 -7"), ("footer_bounds", "7 208 19 214")],
                         ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
        lines += _strings(f"{TEAMPLAY_EDIT}/var_{key}", strings)
    return lines


def _map_kind() -> list:
    """the map lists' first row (New Game's and the Map screen's), as the
    gametype list's chooser: a spinner of SINGLEPLAYER or MULTIPLAYER maps,
    or the Halo PC maps of either kind (menu_functions.c's map lists, as
    OpenCE's ce41b41d has them), for either controller (split screen co-op's
    New Game takes both)"""
    lines = _widget(MAP_KIND_CHOOSER, [("width", 256), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                                       ("bitmap", "bitmaps/option_bkds_sm"), ("font", "ui\\large_ui"),
                                       ("color", "#FF2896FF"), ("align", "center"), ("text_y", 3)],
                    [f'<child widget="{MAP_KIND_CHOOSER}_spinner" x="9" y="2"/>'])
    # (wider than the gametype chooser's, for CUSTOM SINGLEPLAYER, its
    # arrows at the row's ends)
    lines += _widget(f"{MAP_KIND_CHOOSER}_spinner",
                     [("type", "spinner"), ("width", 238), ("height", 22), ("flags", "left_right_tabs_items"),
                      ("string_list", "main_menu/new_select/var_map_kinds"), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 1), ("list_flags", "items_from_strings"),
                      ("header_bitmap", "bitmaps/arrow_sm_left"), ("footer_bitmap", "bitmaps/arrow_sm_right"),
                      ("header_bounds", "7 -6 19 0"), ("footer_bounds", "7 238 19 244")],
                     ['<on event="left_mouse" run="mouse spinner 1wide click"/>'])
    lines += _strings("main_menu/new_select/var_map_kinds",
                      ["SINGLEPLAYER", "MULTIPLAYER", "CUSTOM SINGLEPLAYER", "CUSTOM MULTIPLAYER", "MCC SINGLEPLAYER", "MCC MULTIPLAYER"])
    for name, top, height in (("name", 204, 54), ("help", 270, 124)):
        lines += _widget(f"main_menu/new_select/mcc_folder_{name}",
                         [("type", "text"), ("controller", 1), ("left", 417), ("top", top),
                          ("width", 146), ("height", height), ("font", "ui\\small_ui"),
                          ("color", "#FF2896FF")], [])
    return lines


def _profile_manager_extras() -> list:
    """the profile manager's widgets of the port's (WIDGET_PATCHES places
    them): a Halo profile's "Delta:" line (menu_functions.c), and DELTA,
    Delta Profile (port/linux/game/profile_screen.c; hidden with
    display.delta_profile or without a game list: menu_functions.c)"""
    lines = _widget(f"{PM}/delta_line", [("type", "text"), ("controller", 1), ("width", 150), ("height", 20),
                                         ("font", "ui\\small_ui"), ("color", "#FF2896FF"), ("align", "center")], [])
    lines += _widget(f"{PM}/profile_manager_button_delta",
                     [("type", "text"), ("width", 116), ("height", 24), ("bitmap", "bitmaps/text_button_background"),
                      ("text", "DELTA"), ("font", "ui\\small_ui"), ("color", "#FFFFFFFF"), ("align", "center"),
                      ("text_y", 2)],
                     ['<on event="a" run="port delta profile open"/>',
                      '<on event="start" run="port delta profile open"/>',
                      '<on event="left_mouse" run="port delta profile open"/>'])
    return lines


def multiplayer_files() -> dict:
    """the port's multiplayer widgets: the browser's additions, the server
    settings, the lobby"""
    head = ['<?xml version="1.0" encoding="UTF-8"?>',
            "<!-- The port's multiplayer screens, in the PC version's style (tools/port_settings.py) -->", "<menus>"]
    return {
        f"{MT}/join_game".replace("/", ".") + ".port.xml": head + _join_game_extras() + ["</menus>", ""],
        f"{MT}/server_settings".replace("/", ".") + ".xml": head + _server_settings() +
        _setting_screen(f"{MT}/server_settings/host_options", HOST_OPTIONS) + ["</menus>", ""],
        f"{MT}/lobby".replace("/", ".") + ".xml": head + _lobby() + ["</menus>", ""],
        f"{MT}/coop".replace("/", ".") + ".xml": head + _coop() + ["</menus>", ""],
        "main_menu/new_select".replace("/", ".") + ".port.xml": head + _map_kind() + ["</menus>", ""],
        "main_menu/settings_select/multiplayer_setup/item_options_edit".replace("/", ".") + ".port.xml": head + _item_options_extras() + ["</menus>", ""],
        PLAYER_EDIT.replace("/", ".") + ".port.xml": head + _player_options_extras() + ["</menus>", ""],
        VEHICLE_EDIT.replace("/", ".") + ".port.xml": head + _vehicle_options_extras() + ["</menus>", ""],
        TEAMPLAY_EDIT.replace("/", ".") + ".port.xml": head + _teamplay_options_extras() + ["</menus>", ""],
        OPENCE_EDIT.replace("/", ".") + ".port.xml": head + _opence_options() + ["</menus>", ""],
        MODS.replace("/", ".") + ".xml": [head[0], "<!-- The port's Mods screen, in the PC version's style "
                                          "(tools/port_settings.py) -->", head[2]] + _mods() + ["</menus>", ""],
    }


REPLACED_FOLDERS = [f"{MT}/server_settings"]


# ---------- the mods (port/linux/game/mods.c, docs/mods.md): the main menu's
# MODS, which opens the list of the mods folder's mods, in their load order,
# each turned on or off and moved up or down (menu_functions.c's "port mods"
# functions)

# the redraws' main menu items (svg/shell/main_menu/menu_*.svg): their
# letters' top and scale, and where their middle is
MENU_ITEM_TOP, MENU_ITEM_SCALE, MENU_ITEM_MIDDLE = 6.57, 0.9037, 130.0
# the space between two of the redraws' letters, in their units (their
# capitals are 21.5 high), for the pairs the port's items have: no redraw has
# these pairs, so each is the sum of a space after the first letter and one
# before the second, fitted (least squares) to the 53 pairs the redraws' items
# and headers have (D-I, of the main menu's Credits, gives D's right side)
MENU_ITEM_SPACES = {"MO": 3.17, "OD": 2.8, "DS": 2.3}
# the mods' status icons (port/assets/icons/lucide): a mod out of the order it
# asks for, and one that cannot be played (another mod says it cannot be
# played with it, or this build cannot play it): menu_functions.c's
# mods_update shows frame 1 or 2
MOD_STATUS_ICONS = [("triangle-alert", "#FFB020"), ("circle-x", "#FF4040")]


def redraw_letters(redraws: Path) -> dict:
    """the redraws' letters (their <path id="gA">s, one drawing of each
    letter in every item and header), by letter"""
    letters = {}
    for svg in sorted(redraws.rglob("*.svg")):
        if any(part.startswith("_") for part in svg.relative_to(redraws).parts):
            continue
        for letter, path in re.findall(r'<path id="g([A-Z])" d="([^"]+)"', svg.read_text()):
            if letters.setdefault(letter, path) != path:
                sys.exit(f"{svg}: the redraws draw {letter} two ways")
    return letters


def menu_item_frames(text: str, redraws: Path) -> list:
    """the frames (svg, width, height) of a main menu item of the port's: its
    text in the redraws' own letters (redraw_letters), spaced, placed and
    coloured as their items are, dim, then white with their blue glow"""
    from fontTools.pens.boundsPen import BoundsPen
    from fontTools.svgLib.path import parse_path

    letters = redraw_letters(redraws)
    widths = []
    for letter in text:
        pen = BoundsPen(None)
        parse_path(letters[letter], pen)
        widths.append(pen.bounds[2])
    spaces = [MENU_ITEM_SPACES[first + second] for first, second in zip(text, text[1:])]
    x = MENU_ITEM_MIDDLE - (sum(widths) + sum(spaces)) * MENU_ITEM_SCALE / 2
    uses = []
    for index, letter in enumerate(text):
        uses.append(f'<use href="#g{letter}" transform="translate({x:.2f},{MENU_ITEM_TOP}) scale({MENU_ITEM_SCALE})"/>')
        x += (widths[index] + (spaces[index] if index < len(spaces) else 0)) * MENU_ITEM_SCALE
    paths = [f'    <path id="g{letter}" d="{letters[letter]}"/>' for letter in sorted(set(text))]
    head = ['<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="256" '
            'height="64" viewBox="0 0 256 64">', "  <defs>", *paths]
    dim = [*head, "  </defs>", f'  <!-- "{text}" (normal state: dim blue) -->',
           '  <g id="text" fill="#2895ff" fill-opacity="0.467">', *[f"    {use}" for use in uses], "  </g>", "</svg>", ""]
    glow = [*head, '    <filter id="glow" filterUnits="userSpaceOnUse" x="0" y="0" width="256" height="64">',
            '      <feGaussianBlur stdDeviation="2.19"/>', "    </filter>", "  </defs>",
            f'  <!-- "{text}" (highlighted: white with blue glow) -->',
            '  <g fill="#2895ff" stroke="#2895ff" stroke-width="6.3" stroke-linejoin="round" opacity="0.650" '
            'filter="url(#glow)">', *[f"    {use}" for use in uses], "  </g>",
            '  <g id="text" fill="#fff">', *[f"    {use}" for use in uses], "  </g>", "</svg>", ""]
    return [("\n".join(dim), 256, 64), ("\n".join(glow), 256, 64)]


def mod_status_frames(icons: Path, size: int = 24) -> list:
    """the frames of the mods' status icon, `size` pixels square (the menus
    draw a bitmap at its size): none, out of order, incompatible"""
    blank = f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 24 24"/>\n'
    return [(blank, size, size)] + [
        ((icons / f"{icon}.svg").read_text().replace('stroke="currentColor"', f'stroke="{color}"')
         .replace('width="24"', f'width="{size}"').replace('height="24"', f'height="{size}"'), size, size)
        for icon, color in MOD_STATUS_ICONS]


def _text_button(name: str, text: str, handlers: list) -> list:
    """a button of the button bar with its own words"""
    pairs = [("type", "text"), ("width", 128), ("height", 24), ("bitmap", "bitmaps/text_button_background"),
             ("text", text), ("font", "ui\\small_ui"), ("color", "#FFFFFFFF"), ("align", "center"), ("text_y", 2)]
    return _widget(name, pairs, handlers + ['<on event="left_mouse" run="mouse emit accept event"/>'])


def _mods() -> list:
    """the main menu's MODS and its screen, laid out as the lobby is: on the
    left two thirds the mods as a resource pack list has them (the one at the
    top playing over those below it: the load order upside down), a row each
    with its status icon, name and ON or OFF; on the right third, in the
    lobby's frame, the mod chosen: its name, what is wrong with it, whether it
    is on and its priority, and what its mod.toml says. A turns the mod chosen
    on or off, left and right (and MOVE UP and MOVE DOWN, for the mouse) move
    it; OK keeps it all (load_order.toml) and plays them, Cancel forgets it
    (menu_functions.c)"""
    base = MODS
    lines = _widget("main_menu/main_menu_item_mods",
                    [("type", "text"), ("width", 256), ("height", 33), ("bitmap", "main_menu/menu_mods")],
                    [f'<on event="a" open="{base}/mods_screen"/>', f'<on event="start" open="{base}/mods_screen"/>',
                     '<on event="left_mouse" run="mouse emit accept event"/>'])
    lines += _widget(f"{base}/mods_screen", [("width", 640), ("height", 480),
                                             ("flags", "pass_unhandled_to_focused_child pause_game"),
                                             ("bitmap", "bitmaps/gradient")],
                     ['<on event="b" back="true"/>', '<on event="back" back="true"/>',
                      '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                      f'<child widget="{base}/mods_list"/>',
                      f'<child widget="{base}/header_mods"/>'])
    lines += _header(f"{base}/header_mods", f"{base}/header_mods")
    # (the lobby's rows, MOD_ROWS of them, scrolling over more mods)
    rows = [f'<child widget="{base}/op_mod_{index + 1}" x="20" y="{73 + 30 * index}"/>' for index in range(MOD_ROWS)]
    lines += _widget(f"{base}/mods_list", [("type", "column_list"), ("width", 640), ("height", 480),
                                           ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                           ("description", f"{base}/mod_details")],
                     ['<data input="port mods update"/>', '<on event="created" run="port mods init"/>',
                      '<on event="deleted" run="port mods close"/>', *rows,
                      f'<child widget="{base}/button_bar" y="414"/>'])
    for index in range(MOD_ROWS):
        lines += _widget(f"{base}/op_mod_{index + 1}",
                         [("width", 390), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                          ("bitmap", "bitmaps/sel_list_item_bkd_top" if index == 0 else "bitmaps/sel_list_item_bkd"),
                          ("color", "#FF2896FF")],
                         ['<on event="a" run="port mods toggle"/>', '<on event="start" run="port mods toggle"/>',
                          '<on event="left" run="port mods move up"/>', '<on event="right" run="port mods move down"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          f'<child widget="{base}/mod_status" x="8" y="2"/>',
                          f'<child widget="{base}/mod_name" x="34"/>',
                          f'<child widget="{base}/mod_state" x="318"/>'])
    lines += _widget(f"{base}/mod_status", [("controller", 1), ("width", 24), ("height", 24),
                                            ("bitmap", "mods/status")], [])
    lines += _widget(f"{base}/mod_name",
                     [("type", "text"), ("controller", 1), ("width", 284), ("height", 22), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_y", 4)], [])
    lines += _widget(f"{base}/mod_state",
                     [("type", "text"), ("controller", 1), ("width", 66), ("height", 22), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 4), ("text_flags", "no_focus_test")], [])
    # (in the lobby's frame, sel_list_desc_bkd's: the mod chosen's name, the
    # icon of what is wrong with it, and the rest)
    lines += _widget(f"{base}/mod_details", [("width", 640), ("height", 480)],
                     [f'<child widget="{base}/mod_details_name"/>', f'<child widget="{base}/mod_details_status"/>',
                      f'<child widget="{base}/mod_details_text"/>'])
    lines += _widget(f"{base}/mod_details_name",
                     [("type", "text"), ("controller", 1), ("left", 412), ("top", 84), ("width", 200), ("height", 44),
                      ("font", "ui\\large_ui"), ("color", "#FFFFFFFF")], [])
    lines += _widget(f"{base}/mod_details_status", [("controller", 1), ("left", 411), ("top", 132), ("width", 16),
                                                    ("height", 16), ("bitmap", "mods/status_small")], [])
    lines += _widget(f"{base}/mod_details_text",
                     [("type", "text"), ("controller", 1), ("left", 412), ("top", 130), ("width", 200),
                      ("height", 272), ("font", "ui\\small_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/button_bar",
                     [("type", "column_list"), ("width", 640), ("height", 28),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     [f'<child widget="{base}/button_up" y="1"/>', f'<child widget="{base}/button_down" x="130" y="1"/>',
                      f'<child widget="{base}/button_ok" x="380" y="1"/>',
                      '<child widget="common_button_cancel" x="510" y="1"/>'])
    lines += _text_button(f"{base}/button_up", "MOVE UP", ['<on event="a" run="port mods move up"/>',
                                                          '<on event="start" run="port mods move up"/>'])
    lines += _text_button(f"{base}/button_down", "MOVE DOWN", ['<on event="a" run="port mods move down"/>',
                                                              '<on event="start" run="port mods move down"/>'])
    lines += _button(f"{base}/button_ok", 1, ['<on event="a" run="port mods save" back="true"/>',
                                              '<on event="start" run="port mods save" back="true"/>'])
    return lines


def _mcc_download() -> list:
    """MCC-owned nonblocking consent screen: network updates continue behind it."""
    base = f"{PE}/network_setup/mcc_download"
    lines = _widget(f"{base}/screen", [("type", "column_list"), ("width", 640), ("height", 480),
                    ("bitmap", "bitmaps/gradient"),
                    ("flags", "pass_unhandled_to_focused_child up_down_tabs_children")],
                    ['<on event="b" run="port mcc share cancel"/>',
                     '<on event="back" run="port mcc share cancel"/>',
                     '<on event="deleted" run="port mcc share closed"/>',
                     '<data input="port mcc share update"/>',
                     f'<child widget="{base}/description" x="40" y="80"/>',
                     f'<child widget="{base}/download" x="150" y="300"/>',
                     f'<child widget="{base}/workshop" x="150" y="340"/>',
                     f'<child widget="{base}/browser" x="150" y="380"/>',
                     f'<child widget="{base}/cancel" x="150" y="420"/>',
                     f'<child widget="{base}/title" x="40" y="24"/>'])
    lines += _widget(f"{base}/title", [("type", "text"), ("width", 560), ("height", 40),
                     ("text", "MCC HOST DOWNLOAD"), ("font", "ui\\large_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/description", [("type", "text"), ("controller", 1),
                     ("width", 560), ("height", 200), ("font", "ui\\small_ui"),
                     ("color", "#FFFFFFFF")], ['<data input="port mcc share text"/>'])
    for name, text, action in [("download", "DOWNLOAD FROM HOST", "download"),
                               ("workshop", "OPEN IN STEAM", "workshop"),
                               ("browser", "OPEN IN BROWSER", "browser"),
                               ("cancel", "CANCEL", "cancel")]:
        lines += _widget(f"{base}/{name}", [("type", "text"), ("width", 340), ("height", 32),
                         ("text", text), ("font", "ui\\large_ui"), ("color", "#FF2896FF"),
                         ("align", "center")],
                         [f'<on event="a" run="port mcc share {action}"/>',
                          f'<on event="start" run="port mcc share {action}"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>'])
    return lines


# the screens of a category that are no settings screen (_setting_screen),
# made by a function of their own
CUSTOM_SCREENS = {"network_setup/steam_workshop": {"screen": "steam_workshop_screen"}}

# ---------- the Steam Workshop (Settings > Network Setup > STEAM WORKSHOP:
# the host's port/android/host/steam_downloads.c, menu_functions.c's "port
# steam" functions; from Halo Content Evolved's): on the left the rows (the
# sign-in, the hub, MCC's shared files, the Halo 1 Workshop's items), a row
# each with its name and state; on the right, in the lobby's frame, the row
# chosen's details and the item's preview (steam_picture: a text box, drawn
# over by menu_functions.c)
STEAM_WORKSHOP = f"{PE}/network_setup/steam_workshop"
STEAM_ROWS = 11
STEAM_PICTURE_BOUNDS = (448, 262, 128, 128)


def _steam_workshop() -> list:
    base = STEAM_WORKSHOP
    back = ['<on event="b" run="port steam back"/>', '<on event="back" run="port steam back"/>']
    lines = _widget(f"{base}/steam_workshop_screen", [("width", 640), ("height", 480),
                                                       ("flags", "pass_unhandled_to_focused_child"),
                                                       ("bitmap", "bitmaps/gradient")],
                    [*back, '<child widget="main_menu/new_select/sel_list_desc_bkd"/>',
                     f'<child widget="{base}/steam_list"/>', f'<child widget="{base}/header_steam"/>'])
    lines += _widget(f"{base}/header_steam",
                     [("type", "text"), ("controller", 1), ("left", 35), ("top", 11), ("width", 363), ("height", 59),
                      ("text", "STEAM WORKSHOP"), ("font", "ui\\large_ui"), ("color", "#FFFFFFFF"), ("text_x", 13),
                      ("text_y", 16)], [])
    rows = [f'<child widget="{base}/op_steam_{index + 1}" x="20" y="{73 + 30 * index}"/>' for index in range(STEAM_ROWS)]
    lines += _widget(f"{base}/steam_list", [("type", "column_list"), ("width", 640), ("height", 480),
                                            ("flags", "pass_unhandled_to_focused_child up_down_tabs_children"),
                                            ("description", f"{base}/steam_details")],
                     ['<data input="port steam update"/>', '<on event="created" run="port steam init"/>',
                      '<on event="deleted" run="port steam close"/>', *rows,
                      f'<child widget="{base}/button_bar" y="414"/>'])
    for index in range(STEAM_ROWS):
        lines += _widget(f"{base}/op_steam_{index + 1}",
                         [("width", 390), ("height", 28), ("flags", "pass_unhandled_to_focused_child"),
                          ("bitmap", "bitmaps/sel_list_item_bkd_top" if index == 0 else "bitmaps/sel_list_item_bkd"),
                          ("color", "#FF2896FF")],
                         ['<on event="a" run="port steam choose"/>', '<on event="start" run="port steam choose"/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>',
                          f'<child widget="{base}/steam_name" x="12"/>',
                          f'<child widget="{base}/steam_state" x="252"/>'])
    # (the name shortened to fit, steam_update: most of the row, as SIGN IN WITH
    # ACCOUNT needs; the state whole, kept to 15 characters by the host: "DOWNLOAD
    # AGAIN?", an account's name shortened)
    lines += _widget(f"{base}/steam_name",
                     [("type", "text"), ("controller", 1), ("width", 236), ("height", 28), ("font", "ui\\large_ui"),
                      ("color", "#FF2896FF"), ("text_y", 4)], [])
    lines += _widget(f"{base}/steam_state",
                     [("type", "text"), ("controller", 1), ("width", 132), ("height", 22), ("font", "ui\\small_ui"),
                      ("color", "#FF2896FF"), ("align", "center"), ("text_y", 6), ("text_flags", "no_focus_test")],
                     [])
    lines += _widget(f"{base}/steam_details", [("width", 640), ("height", 480)],
                     [f'<child widget="{base}/steam_details_name"/>', f'<child widget="{base}/steam_details_text"/>',
                      f'<child widget="{base}/steam_picture"/>'])
    lines += _widget(f"{base}/steam_details_name",
                     [("type", "text"), ("controller", 1), ("left", 412), ("top", 84), ("width", 200), ("height", 44),
                      ("font", "ui\\large_ui"), ("color", "#FFFFFFFF")], [])
    left, top, width, height = STEAM_PICTURE_BOUNDS
    lines += _widget(f"{base}/steam_details_text",
                     [("type", "text"), ("controller", 1), ("left", 412), ("top", 130), ("width", 200),
                      ("height", top - 130), ("font", "ui\\small_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/steam_picture",
                     [("type", "text"), ("controller", 1), ("left", left), ("top", top), ("width", width),
                      ("height", height), ("font", "ui\\small_ui"), ("text_flags", "no_focus_test")], [])
    lines += _widget(f"{base}/button_bar",
                     [("type", "column_list"), ("width", 640), ("height", 28),
                      ("flags", "pass_unhandled_to_focused_child left_right_tabs_items")],
                     [f'<child widget="{base}/button_back" x="510" y="1"/>'])
    lines += _text_button(f"{base}/button_back", "BACK", ['<on event="a" run="port steam back"/>',
                                                         '<on event="start" run="port steam back"/>'])
    return lines


def _mcc_downloads() -> list:
    base = f"{PE}/network_setup/mcc_downloads"
    lines = _widget(f"{base}/screen", [("type", "column_list"), ("width", 640), ("height", 480),
                    ("bitmap", "bitmaps/gradient"),
                    ("flags", "pass_unhandled_to_focused_child up_down_tabs_children")],
                    ['<on event="created" run="port mcc downloads open"/>',
                     '<on event="b" back="true"/>', '<on event="back" back="true"/>',
                     '<data input="port mcc downloads update"/>',
                     f'<child widget="{base}/description" x="40" y="80"/>',
                     f'<child widget="{base}/previous" x="40" y="300"/>',
                     f'<child widget="{base}/next" x="340" y="300"/>',
                     f'<child widget="{base}/remove" x="195" y="340"/>',
                     f'<child widget="{base}/back" x="195" y="390"/>',
                     f'<child widget="{base}/title" x="40" y="24"/>'])
    lines += _widget(f"{base}/title", [("type", "text"), ("width", 560), ("height", 40),
                     ("text", "MCC DOWNLOADS"), ("font", "ui\\large_ui"), ("color", "#FF2896FF")], [])
    lines += _widget(f"{base}/description", [("type", "text"), ("controller", 1),
                     ("width", 560), ("height", 210), ("font", "ui\\small_ui"),
                     ("color", "#FFFFFFFF")], ['<data input="port mcc downloads text"/>'])
    for name, text in [("previous", "PREVIOUS"), ("next", "NEXT"), ("remove", "REMOVE SELECTED"), ("back", "BACK")]:
        action = 'back="true"' if name == "back" else f'run="port mcc downloads {name}"'
        # The parent supplies the removal/confirmation label. Static text would
        # replace and shrink its owned buffer again in the renderer.
        label = [] if name == "remove" else [("text", text)]
        lines += _widget(f"{base}/{name}", [("type", "text"), ("width", 250), ("height", 32),
                         *label, ("font", "ui\\large_ui"), ("color", "#FF2896FF"), ("align", "center")],
                         [f'<on event="a" {action}/>', f'<on event="start" {action}/>',
                          '<on event="left_mouse" run="mouse emit accept event"/>'])
    return lines


def generated_files() -> dict:
    """every file the rows here make, by its path in port/assets/menus, as
    tools/ce_menus.py --settings writes it (the committed ones are the same)"""
    files = {f"ce/{name}": "\n".join(lines) for name, lines in [*settings_files().items(),
                                                                 *multiplayer_files().items()]}
    files["ce/main_menu.profile_manager.port.xml"] = "\n".join(
        ['<?xml version="1.0" encoding="UTF-8"?>',
         "<!-- The port's widgets of the profile manager, in the PC version's style (tools/port_settings.py) -->",
         "<menus>", *_profile_manager_extras(), "</menus>", ""])
    files["chupathingy/settings_pages.xml"] = "\n".join(chupathingy_settings_pages())
    return files
