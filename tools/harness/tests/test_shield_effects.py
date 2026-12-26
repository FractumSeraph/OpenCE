"""The shield effects of a network game: the host's choice for every machine, or "players", each machine's own;
the host's message a client takes (port/linux/game/network_host_policy.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run


def generated(fault=None, look_fault=None):
    header = read('port/linux/game/network_host_policy.h')
    enums = '\n'.join([enum_with(header, '_shield_effects_stock'),
                       enum_with(read('source/game/game.h'), '_game_connection_local = 0'),
                       enum_with(read('port/linux/game/network_distributed.h'),
                                 '_distributed_message_shield_effects')]) + '\n'
    code = re.sub(r'^#include .*$', '', read('port/linux/game/network_host_policy.c'), flags=re.M)
    if fault:
        code = mutated(code, *fault)
    look = function(read('source/networking/opence_wire_game.c'), 'opence_wire_shield_look_allowed')
    if look_fault:
        look = mutated(look, *look_fault)
    return (('enums.inc', enums), ('look.inc', look), ('under_test.inc', code))


@pytest.mark.parametrize('case', ['offline', 'host', 'client', 'client_untrusted', 'client_newer_host', 'coop', 'look'])
def test_case(case):
    status, output = run(build('shield_effects', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('return effects == _shield_effects_players ? NONE : effects;', 'return effects;'), 'host'),
    (('return effects == _shield_effects_players ? NONE : effects;', 'return effects;'), 'client'),
    (('(message.value < NUMBER_OF_SHIELD_EFFECTS ||', '(message.value <= NUMBER_OF_SHIELD_EFFECTS ||'),
     'client_untrusted'),
    (('message.value <= layout.shield_effects_maximum &&', 'message.value <= 99 &&'), 'client_newer_host'),
    (('(short)message.value : _shield_effects_stock', '(short)message.value : _shield_effects_glow'),
     'client_newer_host'),
    (('"light_show_overshield", "players"', '"light_show_overshield", "own"'), 'host'),
    (('if (network_coop_active())\n\t\treturn NONE;', 'if (0) return NONE;'), 'coop'),
    (('return opence_wire_shield_look_allowed() != 0;', 'return TRUE;'), 'look'),
])
def test_negative_control(fault, case):
    status, output = run(build('shield_effects', generated(fault)), case)
    assert status == CHECK_FAILED, output


@pytest.mark.parametrize('fault', [
    ('if (network_coop_active())\n\t\treturn TRUE;', ''),
    ('return network_distributed_host_allows_shield_look();', 'return TRUE;'),
    ('return opence_wire_shield_look.allowed;', 'return TRUE;'),
])
def test_look_negative_control(fault):
    status, output = run(build('shield_effects', generated(None, fault)), 'look')
    assert status == CHECK_FAILED, output
