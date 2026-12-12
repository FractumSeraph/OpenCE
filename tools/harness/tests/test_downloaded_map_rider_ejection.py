"""A map's scripts may set rider_ejection and stun_enable, kept only while it is played (hs.c's hs_map_settings: any
map's, a downloaded one's too)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, mutated, CHECK_FAILED

# (port, this fork: ChupathingyCE's hs_map_settings_save/_restore, run as every
# map loads (hs_initialize_for_new_map: restore, then save) and as it is
# unloaded (hs_dispose_from_old_map: restore), took the place of OpenCE's
# downloaded maps' rider_ejection hold)


def lists_of(hs):
    start = hs.index('static char const *const hs_functions_denied_to_downloaded_maps[]')
    end = hs.index('};', hs.index('static char const *const hs_globals_denied_to_downloaded_maps[]')) + 2
    return hs[start:end]


def settings_of(hs):
    start = hs.index('static struct\n{\n\tboolean saved;')
    end = hs.index('} hs_map_settings;', start) + len('} hs_map_settings;')
    return hs[start:end]


def generated(fault=None):
    hs = read('source/hs/hs.c')
    code = '\n'.join((
        lists_of(hs),
        function(hs, 'hs_name_listed'),
        settings_of(hs),
        function(hs, 'hs_map_settings_save'),
        function(hs, 'hs_map_settings_restore'),
    ))
    if fault == 'still-denied':
        code = mutated(code, '\t"cheat_deathless_player",\n', '\t"cheat_deathless_player",\n\t"rider_ejection",\n')
    if fault == 'not-restored':
        code = mutated(code, 'rider_ejection = hs_map_settings.rider_ejection;', ';')
    if fault == 'stun-not-restored':
        code = mutated(code, 'stun_enable = hs_map_settings.stun_enable;', ';')
    if fault == 'restored-twice':
        code = mutated(code, '\ths_map_settings.saved = FALSE;\n', '')
    return (('hs_downloaded.inc', code),)


@pytest.mark.parametrize('case', ['listed', 'restored', 'during', 'held-once', 'set-before', 'not-saved', 'stun'])
def test_downloaded_map_rider_ejection(case):
    status, output = run(build('downloaded_map_rider_ejection', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('still-denied', 'listed'), ('not-restored', 'restored'),
                                        ('stun-not-restored', 'stun'), ('restored-twice', 'not-saved')])
def test_negative(fault, case):
    status, output = run(build('downloaded_map_rider_ejection', generated(fault)), case)
    assert status == CHECK_FAILED, output
