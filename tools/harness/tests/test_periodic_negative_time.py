"""Signed animation time samples the same periodic table in either direction (ChupathingyCE's fix, the fork's own a
duplicate of it: off the Xbox's maps, which keep the Xbox's blend past the samples)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['negative', 'slide-wrap', 'integer', 'positive', 'range', 'uninitialized']
ADJUST = '\t\tif (fraction < 0.0f && !map_kind_is(MAP_KIND_XBOX))\n'
# (a map that isn't the Xbox's, the fix's own; the Xbox's keeps its blend)
CONFIG = '#define HALO_CUSTOM_EDITION\n#define MAP_KIND_XBOX 1\nstatic int map_kind_xbox = 0;\n' \
    '#define map_kind_is(kind) ((kind) == MAP_KIND_XBOX && map_kind_xbox)\n'


def generated(fault=None):
    source = read('source/math/periodic_functions.c')
    enums = '\n'.join(enum_with(source, name) for name in (
        '_periodic_function_one', 'PERIODIC_FUNCTION_TABLE_SIZE', 'SLIDE_PERIODIC_FUNCTION_FLAGS'))
    code = CONFIG + function(source, 'periodic_function_evaluate')
    original = mutated(code[len(CONFIG):], ADJUST, '\t\tif (0)\n').replace('periodic_function_evaluate(', 'original_evaluate(', 1)
    if fault:
        code = mutated(code, *fault)
    return (('enums.inc', enums), ('under_test.inc', code + '\n' + original))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('periodic_negative_time', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    ((ADJUST, '\t\tif (0)\n'), 'negative'),
    (('index = (long)below;', ';'), 'negative'),
    (('fraction = (real)((double)time - below);', ';'), 'slide-wrap'),
    # (an Xbox map: the Xbox's blend, not the fix)
    (('static int map_kind_xbox = 0;', 'static int map_kind_xbox = 1;'), 'negative'),
])
def test_negative_control(fault, case):
    status, output = run(build('periodic_negative_time', generated(fault)), case)
    assert status == CHECK_FAILED, output
