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
# a switch whose OFF draws as the Xbox did (settings_rows.c's xbox_values)
ON_OFF_XBOX = [("ON", "true"), ("OFF (XBOX)", "false")]
# the mouse's: 0.1 to 4 in steps of 0.05 (port/linux/src/settings_rows.c)
SENSITIVITIES = [(f"{step / 20:g}", f"{step / 20:g}") for step in range(2, 81)]
VOLUMES = [(str(step), f"{step / 10:g}") for step in range(11)]
# (the voices' volume goes to 2, as settings_rows.c's VOICE VOLUME and network_voice.c take it)
VOICE_VOLUMES = [(str(step), f"{step / 10:g}") for step in range(21)]
# the platforms a row can be for (the menus' platform attribute,
# port/common/ui/host/menu_files.c): this fork's browser build is "web"; the
# consoles are ChupathingyCE's. The settings screens' rows are packed for
# each by _layout's places, the controls' by _packed_places, whose children
# for the platforms are written in this order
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
                        "Download the new version. Fractum Halo restarts.", "desktop")

# A row's platform: None for every platform, else the names it is on,
# separated by spaces (port/common/ui/host/menu_files.c): "desktop", "android",
# "switch", and "console" for the Xbox 360 and the Wii U, which show the
# Chupathingy menus without the desktop's extras. A row the consoles leave
# out (a setting they do not have, or one the console decides) is on
# NOT_CONSOLE. Each platform's rows are packed with no gaps where another's
# would be (_packed_places).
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
        # (the help widget a little higher, room for two lines above the
        # bar: the main list ends at 341)
        "help_widget_top": 364,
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
        "same_place": ["display.window_size", "resolution_android", "anti_aliasing_android", "max_fps_console", "max_fps_android"],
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
            # (Android's: a handheld's 40 and 45, and the 90 and 120 Hz
            # panels'; the display's refresh rate follows the one chosen,
            # port/android/native64/android64_handheld.c)
            ("FRAME RATE:", "display.max_fps",
             [("30 (XBOX)", "30"), ("40", "40"), ("45", "45"), ("60", "60"), ("90", "90"), ("120", "120"),
              ("144", "144"), ("DISPLAY", "0"), ("UNLIMITED", "-1")],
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
            # (the view's own rows, the field of view first: a page of their
            # own, so that the main list and ADVANCED sit 24 apart)
            ("view", "VIEW", "The field of view, the weapon, the legs, the reticle and the follow camera.", [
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
                # (port/linux/game/first_person_body.c: off by default, and
                # off by itself on maps that draw their own, SPV3's)
                ("FIRST-PERSON LEGS:", "display.first_person_legs", ON_OFF,
                 "See your own legs when you look down.\nMaps with their own (SPV3) keep theirs.", None),
                ("FOLLOW CAMERA:", "display.follow_camera",
                 [("OFF", "off"), ("LONG WAITS", "long_waits"), ("ALWAYS", "always")],
                 "While dead, follow a player's view,\nif the host allows it.", None),
            ]),
            ("advanced", "ADVANCED", "Shadows, lighting and detail.", [
                ("SHADOW RESOLUTION:", "display.shadow_resolution",
                 [("128", "128"), ("256", "256"), ("512", "512"), ("1024", "1024")],
                 "The detail of object shadows.",
                 None),
                ("SOFT SHADOWS:", "display.shadow_filtering", ON_OFF,
                 "Soften the edges of object shadows.\nOff draws them sharp.", None),
                ("CAMO WEAPON FIX:", "display.camo_weapon_fix", ON_OFF_XBOX,
                 "Walls never cut your camouflaged weapon.", None),
                ("PLASMA SPARKS:", "display.plasma_sparks", ON_OFF_XBOX,
                 "Sparks off a live plasma grenade.", None),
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
                # (port/common/modes/ragdolls/game/ragdolls.c: the builds with Jolt Physics,
                # HALO_PORT_RAGDOLLS)
                ("RAGDOLLS:", "display.ragdolls", ON_OFF_XBOX,
                 "Dead bodies fall limp and come to rest.", "desktop"),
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
                ("SHIELD LOOK:", "display.shield_look",
                 [("CLASSIC", "classic"), ("ENHANCED", "enhanced")],
                 "Enhanced adds arcs and a recharge flare to\nstock shields. Custom shields keep their look.", None),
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
                 "Classic looks like Halo's titles. Cyborg matches\nthe text. Halo uses your own Halo files.",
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
                 [("AUTO", "auto"), ("DUKE", "duke"), ("XBOX", "xbox"), ("XBOX 360", "xbox_360"),
                  ("XBOX SLIM", "xbox_slim"), ("PLAYSTATION", "playstation"), ("SWITCH", "switch")],
                 "The buttons in prompts. Auto follows the controller\nyou use.", "desktop android switch"),
                ("MENU BUTTONS:", "input.button_look", [("GEM", "gem"), ("FLAT", "flat"), ("DARK GEMS", "dark_gems")],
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
                ("CO-OP KILLS AND DEATHS:", "display.coop_scoreboard_stats", ON_OFF,
                 "Show kills and deaths on the co-op scoreboard.", None),
                ("KILL FEED:", "display.kill_feed", ON_OFF,
                 "Show every player's death in multiplayer, as Halo PC does,\nif the host allows it.", None),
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
                # (FOLLOW CAMERA: in VIEW since ChupathingyCE's 217c4f9eb)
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
                 "Neutral only rolls off the brightest parts.\nACES is filmic, Reinhard softer.", "desktop"),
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
            # (menu_functions.c names ray tracing in its help where it runs)
            ("lighting", "MODERN LIGHTING", "Glow. Off looks like the Xbox.", [
                ("RAY TRACING:", "display.ray_tracing",
                 [("OFF (XBOX)", "off"), ("SHADOWS", "shadows"), ("SHADOWS + AO", "ao")],
                 "Ray-traced sun shadows of characters and vehicles,\nand AO.", "desktop"),
                ("RT QUALITY:", "display.ray_tracing_quality",
                 [("AUTO", "auto"), ("LOW", "low"), ("MEDIUM", "medium"), ("HIGH", "high")],
                 "Lower is faster and softer.\nAuto is Medium on laptops and handhelds, else High.",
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
        # (room for two lines of help above the bar: the rows end at 338)
        "help_widget_top": 364,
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
                ("VOICE VOLUME:", "audio.voice_volume", VOICE_VOLUMES, "The other players' voices.", None),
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


# the controller's sticks' dead zones (port/common/input/host/xinput_sdl.c's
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

# the controller's GYRO page (gyro aiming: port/common/input/host/gyro_aim.c, the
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
                                      ("top", spec.get("help_widget_top", spec.get("help_top", 350))), ("width", 482),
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


def _platforms(platform) -> list:
    """the platforms a row is on"""
    return list(PLATFORMS) if platform is None else [name for name in PLATFORMS if name in platform.split()]


def _on_console(platform) -> bool:
    return platform is None or CONSOLE in platform.split()


def _packed_places(rows: list) -> list:
    """a list's children ((widget, platform, place)) with each platform's
    rows packed. A row is in the views its mark names (view_<name>[_<name>],
    the mark before it; before any mark, in every view: menu_functions.c's
    views_show). In the first view a row is in, the places its rows take
    that a platform shows none in are empty there, and a row on that
    platform moves up by those above it, as another child of the same widget
    for the platforms it moves the same for (the first child, the places as
    they were, for the platforms it does not move on). With no row left out
    on any platform, the children are as they were."""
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
        moves = {}
        for name in _platforms(platform):
            shown = {other_place for _, other_platform, other_place in part if name in _platforms(other_platform)}
            moves.setdefault(sum(1 for empty in taken - shown if empty < place), []).append(name)
        if list(moves) == [0]:
            packed.append((widget, platform, place))
            continue
        for higher, names in sorted(moves.items()):
            packed.append((widget, " ".join(names), place - higher))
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
    return _packed_places(rows), extra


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
                ("MY GAME ON MY PAGE:", "site.page_presence",
                 [("FRIENDS", "friends"), ("EVERYONE", "everyone")],
                 "Who sees your game on your profile page.", None),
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
               for path in (f"{PE}/{name}" for name in [*SCREENS, CONTROLS_SCREEN, "mouse_settings", "gamepad_setup"]))


# ---------- multiplayer (PLAN.md section 11)

MT = "main_menu/multiplayer_type_select"

# strings added to the PC version's lists: (at, strings) of each list
STRING_INSERTS = {
    f"{PE}/profile_edit_options": [(10, ["PRIVACY", "INTERFACE", "CONTROLS SETUP", "VIDEO SETUP", "AUDIO SETUP", "NETWORK SETUP"])],
}


STRING_OVERRIDES.update({
    # (DIRECT IP: a game joined by its address, port/linux/game/
    # direct_join.c. The PC version's PASSWORD row is RECENT, the addresses
    # joined before: a system link join has no password)
    f"{MT}/direct_ip/cap_direct_ip_options": ["Enter the host's address or name.", "Pick a server you joined before."],
    f"{MT}/direct_ip/direct_ip_options": ["SERVER ADDRESS", "RECENT"],
})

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
}

# The outer panel supplies the plasma behind these pictures and labels.
# The inset's translucent bitmap would dim a second rectangle inside it.
# (The map, level, game type and profile lists' panels went with the Gearbox
# screens, ChupathingyCE #2705: the color editor's is left)
PREVIEW_CONTENT_WIDGETS = (
    f"{PE}/color_edit/color_right_item",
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
    # (the Chupathingy menus' GAME SETUP and game type editor:
    # port/assets/menus/chupathingy/host_setup.xml)
    f"{MT}/host_setup/header_game_setup": "GAME SETUP",
    f"{MT}/host_setup/header_edit_game_type": "EDIT GAME TYPE",
}

# the titles of the Chupathingy menus' own screens, which their files name
# (port/assets/menus/chupathingy/delta_profile.xml): drawn as TITLES are
CHUPATHINGY_TITLES = {
    "chupathingy/delta_profile/header_delta_profile": "DELTA PROFILE",
    "chupathingy/delta_profile/header_privacy": "PRIVACY",
    # (GAME SETUP's HOST RULES: port/assets/menus/chupathingy/host_setup.xml)
    "chupathingy/host/header_host_rules": "HOST RULES",
    "chupathingy/host/header_bots": "BOTS",
}


def title_backdrop(width: float) -> str:
    """a header's dark backdrop, as the PC headers' redraws have it, for text
    width units wide (the text is set over it in Cyborg Interface Gothic:
    ce_menus.py)"""
    return "\n".join([
        '<svg xmlns="http://www.w3.org/2000/svg" width="512" height="64" viewBox="0 0 512 64">',
        "  <defs>",
        # Blurring this dark blue in 8-bit linear RGB leaves visible bands around the title.
        '    <filter id="soft" color-interpolation-filters="sRGB" filterUnits="userSpaceOnUse" '
        'x="-60" y="-60" width="632" height="184">',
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


def multiplayer_files() -> dict:
    """this fork's screens in the PC version's style that the Chupathingy menus
    open: the main menu's Mods (the Gearbox menus' multiplayer screens were
    retired with them, ChupathingyCE #2705)"""
    head = ['<?xml version="1.0" encoding="UTF-8"?>',
            "<!-- The port's Mods screen, in the PC version's style (tools/port_settings.py) -->", "<menus>"]
    return {MODS.replace("/", ".") + ".xml": head + _mods() + ["</menus>", ""]}


# ---------- the mods (port/common/content/game/mods.c, docs/mods.md): the main menu's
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


def _header(name: str, bitmap: str, platform=None) -> list:
    return _widget(name, [("controller", 1), ("left", 35), ("top", 11), ("width", 363), ("height", 59),
                          ("bitmap", bitmap), ("platform", platform)], [])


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
    files = {f"ce/{name}": "\n".join(lines) for name, lines in settings_files().items()}
    files["chupathingy/settings_pages.xml"] = "\n".join(chupathingy_settings_pages())
    return files
