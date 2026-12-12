"""An actor whose unit is dead without unit_died (a region that forces death) dies with it, so its encounter's count
falls: a feigned death and a player's unit are left alone (ChupathingyCE's actors_port_unit_dead_without_dying, the
fork's own actor_port_unit_dead a duplicate of it; not on the Xbox's own maps, which play as retail)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['dead', 'braindead', 'alive', 'feigning', 'player', 'other-actor', 'swarm', 'erase']
# (a map that isn't the Xbox's; unit_try_and_get as the driver's unit_get)
CONFIG = '#define MAP_KIND_XBOX 1\nstatic int map_kind_xbox = 0;\n' \
    '#define map_kind_is(kind) ((kind) == MAP_KIND_XBOX && map_kind_xbox)\n' \
    '#define unit_try_and_get(index) unit_get(index)\n'


def generated(fault=None):
    actors = read('source/ai/actors.c')
    config = enum_with(read('source/objects/objects.h'), '_object_dead_bit') + '\n'
    config += enum_with(actors, '_actor_mode_braindead') + '\n'
    code = CONFIG + '\n'.join([function(actors, 'actors_port_unit_dead_without_dying'),
                                function(actors, 'actors_update')])
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('ai_dead_unit_actors', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    ('dead', ('else if (actors_port_unit_dead_without_dying(iterator.index, actor))', 'else if (FALSE)')),
    ('feigning', (' &&\n\t\tunit->unit.feign_death_timer <= 0', '')),
    ('player', (' &&\n\t\tunit->unit.player_index == NONE', '')),
    ('other-actor', (' &&\n\t\tunit->unit.actor_index == actor_index', '')),
    ('swarm', (' || actor->meta.swarm', '')),
    # (an Xbox map: as retail, the actor kept)
    ('dead', ('static int map_kind_xbox = 0;', 'static int map_kind_xbox = 1;')),
])
def test_negative_control(case, fault):
    status, output = run(build('ai_dead_unit_actors', generated(fault)), case)
    assert status == CHECK_FAILED, output
