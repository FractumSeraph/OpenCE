"""OpenCE's gametypes: options' defaults and range, the modes a gametype allows (Headhunter's King's) and the kinds'
names (port/linux/game/game_modes.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    engine = read('source/game/game_engine.h')
    enums = '\n'.join([
        enum_with(engine, 'game_engine_none = 0'), enum_with(engine, '_loadout_weapon_none = 0'),
        enum_with(engine, '_variant_vehicle_warthog = 0'), enum_with(engine, '_game_mode_none = 0'),
        enum_with(engine, '_gun_game_order_strongest_first = 0'), enum_with(engine, '_starting_grenades_game = 0')]) + '\n'
    structures = '\n'.join([
        structure(engine, 'universal_variant'), 'union game_engine_variant { long data[6]; };',
        structure(engine, 'game_variant').replace('wchar_t', 'unsigned short'),
        structure(engine, 'game_variant_options')]) + '\n'
    modes = read('port/linux/game/game_modes.c')
    defaults = re.search(r'/\* Infection\'s options when a gametype has none.*?\};', modes, re.S).group(0)
    code = '\n'.join([
        defaults, function(modes, 'game_modes_option'), function(modes, 'game_modes_options_default'),
        function(modes, 'game_modes_options_sanitize'),
        function(modes, 'game_modes_mode_engine'), function(modes, 'game_modes_variant_mode'),
        '#define GAME_MODES_KIND_HARDCORE 0x80',
        function(modes, 'game_modes_kind'), function(modes, 'game_modes_kind_name')])
    if fault:
        code = mutated(code, *fault)
    return (('enums.inc', enums), ('structures.inc', structures), ('under_test.inc', code))


CASES = ['options_default', 'sanitize_defaults', 'sanitize_range', 'sanitize_keeps', 'variant_mode', 'kind',
         'kind_untrusted']


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('game_modes', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('!= FALSE;\n\tcsmemset(options->reserved, 0,', '!= FALSE;\n\tcsmemset(options->reserved, 1,'), 'sanitize_range'),
    (('options->starting_plasma_grenades >= NUMBER_OF_STARTING_GRENADES_VALUES',
      'options->starting_plasma_grenades > 255'), 'sanitize_range'),
    (('\toptions->starting_fragmentation_grenades = _starting_grenades_game;\n\toptions->starting_plasma',
      '\toptions->starting_plasma'), 'options_default'),
    (('return variant->universal_variant.teams ? _game_mode_infection', 'return 1 ? _game_mode_infection'),
     'variant_mode'),
    (('NUMBER_OF_GAME_MODES && game_engine_index == game_modes_mode_engine(mode)', 'NUMBER_OF_GAME_MODES'),
     'kind_untrusted'),
    (('case _game_mode_headhunter:\n\t\treturn game_engine_king;', 'case _game_mode_headhunter:\n\t\treturn NONE;'),
     'variant_mode'),
    (('if (!hardcore || game_engine_index', 'if (game_engine_index'), 'kind_untrusted'),
])
def test_negative_control(fault, case):
    status, output = run(build('game_modes', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_headhunter_one_moving_hill():
    """Headhunter's built-in gametypes play one hill, which moves each minute (King's moving hill): this fork plays
    ChupathingyCE's Headhunter and hosts no Multi-Hill (an OpenCE host's other hills still show)."""
    source = read('port/linux/game/game_modes.c')
    assert 'HEADHUNTER_HILLS_AT_ONCE' not in source and 'multi_hill' not in source
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'king.moving_hill = TRUE;' in case, case


def test_headhunter_respawns_in_5_seconds():
    """Headhunter's built-in gametypes, free for all and on teams, respawn players after 5 seconds (Team King's
    respawn is 10): the Headhunter case sets it from HEADHUNTER_RESPAWN_SECONDS."""
    source = read('port/linux/game/game_modes.c')
    assert re.search(r'HEADHUNTER_RESPAWN_SECONDS = (\d+)', source).group(1) == '5'
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'respawn_time = HEADHUNTER_RESPAWN_SECONDS * TICKS_PER_SECOND;' in case, case



def test_headhunter_starts_with_assault_rifle_and_pistol():
    """Headhunter's built-in gametypes start everyone with an assault rifle and a pistol, not the map's King of the
    Hill weapons: a custom loadout, as SWAT's, whose first weapon is the assault rifle."""
    source = read('port/linux/game/game_modes.c')
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'options->loadout = _loadout_custom;' in case, case
    assert 'options->primary_weapon = _loadout_weapon_assault_rifle;' in case, case
    assert 'options->secondary_weapon = _loadout_weapon_pistol;' in case, case
    assert 'no_map_weapons' not in case, case

def test_headhunter_goal_radar_is_nav_point_in_view():
    """Headhunter's built-in gametypes show the hills' nav points in view only: their goal_radar is game_engine.c's
    _radar_nav_point_in_view, which server_rotation.c names nav_point_in_view."""
    radar = re.search(r'enum goal_radar\s*\{(.*?)\};', read('source/game/game_engine.c'), re.S).group(1)
    radar = re.sub(r'/\*.*?\*/', '', radar, flags=re.S)
    names = [name.split('=')[0].strip() for name in radar.split(',') if name.strip()]
    value = re.search(r'HEADHUNTER_GOAL_RADAR = (\d+)', read('port/linux/game/game_modes.c')).group(1)
    assert names.index('_radar_nav_point_in_view') == int(value), names
    words = re.search(r'goal_radar_words\[\] = \{([^}]*)\}', read('port/linux/src/server_rotation.c')).group(1)
    assert re.findall(r'"(\w+)"', words).index('nav_point_in_view') == int(value), words
