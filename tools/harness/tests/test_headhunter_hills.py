"""King of the Hill's hill in Headhunter (ChupathingyCE's): the announcer says neither "hill controlled" nor "hill
contested", as the hill takes skulls and its time scores nothing (source/game/game_engine_king.c's
king_calculate_hill_state); when the hill's time is up and it goes to another hill, and only then, a host's Headhunter
says "Destination moved!" in the chat (king_engine_update, port/linux/game/headhunter.c's headhunter_hills_moved)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ['king_voice', 'headhunter_quiet', 'moved_elsewhere', 'moved']


def generated(fault=None):
    king = read('source/game/game_engine_king.c')
    header = read('source/game/game_engine_king.h')
    hunter = read('port/linux/game/headhunter.c')
    world = '\n'.join([enum_with(king, 'HILL_CONTROL_TIME = '), enum_with(king, '_multiplayer_sound_hill_controlled,'),
                       enum_with(header, 'king_hill_uncontrolled = 0'), structure(header, 'king_globals')]) + '\n'
    code = '\n'.join([function(hunter, 'headhunter_hills_moved'), function(king, 'king_calculate_hill_state'),
                      function(king, 'king_engine_update')]) + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('world.inc', world), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('headhunter_hills', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('if (king_globals.hill_controlled_count == HILL_CONTROL_TIME && !headhunter_enabled())',
      'if (king_globals.hill_controlled_count == HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    (('/* port: (nor here) */\n\t\t\tif (king_globals.hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())',
      '/* port: (nor here) */\n\t\t\tif (king_globals.hill_controlled_count > HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    (('scores nothing) */\n\t\t\t\tif (king_globals.hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())',
      'scores nothing) */\n\t\t\t\tif (king_globals.hill_controlled_count > HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    # (a line when the hill stayed where it was)
    (('if (king_globals.hill_id != previous_hill_id)\n', 'if (TRUE)\n'), 'moved_elsewhere'),
    # (no line when it went elsewhere)
    (('if (king_globals.hill_id != previous_hill_id)\n', 'if (FALSE)\n'), 'moved_elsewhere'),
    (('if (headhunter_enabled() && !network_game_distributed_client())', 'if (TRUE)'), 'moved'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter_hills', generated(fault)), case)
    assert status == CHECK_FAILED, output
