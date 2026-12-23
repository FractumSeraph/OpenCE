# SPDX-License-Identifier: GPL-3.0-or-later
"""cseries.h makes malloc, realloc and free the game's own heap, but not
calloc, which stays the C library's: a file that has cseries.h's free must
not give it memory from calloc. shield_look.c did, and the game ended the
first time an enhanced shield was drawn."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def freed_callocs(text):
    """The names a file fills from calloc and gives to free, when its free
    is cseries.h's."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    if not re.search(r'#include "(cseries/)?cseries\.h"', text):
        return set()
    if re.search(r"#undef free\b|#define calloc\b", text) or '"h2_build_heap.h"' in text:
        return set()
    made = set(re.findall(r"([\w.>\-]+)\s*=\s*(?:\([^()]*\)\s*)?calloc\s*\(", text))
    return made & set(re.findall(r"\bfree\s*\(\s*([\w.>\-]+)\s*\)", text))


def test_it_is_found():
    source = '#include "cseries.h"\nvoid f(void) { p = calloc(1, 2); free(p); }\n'
    assert freed_callocs(source) == {"p"}
    assert not freed_callocs(source.replace("calloc(1, 2)", "malloc(2)"))
    assert not freed_callocs(source.replace("void f", "#undef free\nvoid f"))


def test_no_file_frees_calloc_memory_on_the_game_heap():
    wrong = {}
    for folder in ("source", "port/linux/game"):
        for path in sorted((ROOT / folder).rglob("*.c")):
            names = freed_callocs(path.read_text(encoding="latin-1"))
            if names:
                wrong[str(path.relative_to(ROOT))] = sorted(names)
    assert not wrong
