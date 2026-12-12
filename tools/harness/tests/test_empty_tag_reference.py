"""tag_loaded answers NONE for an empty tag reference's NULL name, not _stricmp through it (#2063)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure

CASES = ['empty', 'empty-with-index', 'found', 'missing', 'unloaded']
CONTROLS = [
    # the name compared as it is: _stricmp of NULL
    ('if (!name)\n\t\treturn NONE;', ';', 'empty'),
    # (tag_loaded_near, which verify_tag_reference asks: the tag at the index compared with a NULL name)
    ('if (name && instance_name && ', 'if (instance_name && ', 'empty-with-index'),
]


def generated(fault=None):
    cache_files = read('source/cache/cache_files.c')
    # (verify_tag_reference asks tag_loaded_near, which falls through to tag_loaded)
    loaded = function(cache_files, 'tag_loaded') + '\n' + function(cache_files, 'tag_loaded_near')
    if fault:
        loaded = mutated(loaded, *fault)
    config = structure(read('source/tag_files/tag_groups.h'), 'tag_reference') + '\n'
    stricmp = function(read('port/linux/src/msvc_crt.c'), '_stricmp')
    code = loaded + '\n' + function(read('source/tag_files/tag_groups.c'), 'verify_tag_reference')
    return (('config.inc', config), ('stricmp.inc', '#include <ctype.h>\n' + stricmp), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('empty_tag_reference', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('before,after,case', CONTROLS)
def test_negative_control(before, after, case):
    status, output = run(build('empty_tag_reference', generated((before, after))), case)
    assert status == CHECK_FAILED, output
