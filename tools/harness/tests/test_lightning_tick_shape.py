"""The real lightning_submit (lightning.c) over a fake renderer: a bolt keeps its shape through the frames of a tick,
following its markers where each frame draws them, and takes a new one with the next tick, as the Xbox drew it once a
tick; the frames after a tick's first leave the local random seed as they found it; each window's bolt is its own, and
a new lightning does not take the one before it's. (ChupathingyCE's lightning_shapes, around lightning_submit_shape; the
fork's own lightning_tick_seeds were a duplicate of it, taken out.)"""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["same-shape-in-a-tick", "follows-its-markers", "seed-left-as-found", "windows-apart", "new-lightning"]
FUNCTIONS = ("lightning_offset_marker_position", "lightnings_initialize_for_new_map", "lightning_new",
             "lightning_submit", "lightning_submit_shape")

# a fault in the code and the case that must catch it
NEGATIVE_CONTROLS = {
    # a new shape each frame, as before
    "shape-each-frame": (("\t\t*seed = lightning_shapes[slot][window].seed;\n", ""), "same-shape-in-a-tick"),
    # the later frames of a tick move the seed on as the first did
    "seed-moved-on": (("\t\t*seed = before;\n", "\t\t(void)before;\n"), "seed-left-as-found"),
    # one seed for every window
    "one-seed-for-the-windows": (("short window = render.window_index;", "short window = 0;"), "windows-apart"),
    # a new lightning draws the one before it's bolt for the rest of the tick (the slot's, not the datum's own)
    "seed-of-the-one-before": (("lightning_shapes[slot][window].lightning_index == widget_index &&", "TRUE &&"),
                               "new-lightning"),
}


def generated(fault=None):
    source = read("source/objects/widgets/lightning.c")
    header = read("source/objects/widgets/lightning.h")
    # (the shapes' slots and windows, and the table: lightning_submit's)
    shapes = re.search(r"^enum\s*\{\s*LIGHTNING_SHAPE_SLOTS[^}]*\};\s*static struct\s*\{[^}]*\} lightning_shapes\[[^;]*;",
                       source, re.M)
    if not shapes:
        raise LookupError("lightning_shapes not found in the sources")
    prototype = re.search(r"^static void lightning_submit_shape\([^;{]*\);", source, re.M)
    if not prototype:
        raise LookupError("lightning_submit_shape's declaration not found in the sources")
    config = "\n".join([
        "enum { MAXIMUM_LIGHTNING_POINTS = %d };" % constant(source, "MAXIMUM_LIGHTNING_POINTS"),
        enum_with(source, "_lightning_marker_not_connected_to_next_marker_bit"),
        structure(source, "lightning_marker_definition"),
        structure(source, "lightning_definition"),
        structure(source, "intermediate_lightning_point"),
        structure(source, "lightning_vertex"),
        structure(header, "lightning_globals"),
        structure(header, "lightning_datum"),
        shapes.group(0),
    ]) + "\n"
    code = prototype.group(0) + "\n" + "\n".join(function(source, name) for name in FUNCTIONS) + "\n"
    if fault:
        code = mutated(code, *fault)
    return (("config.inc", config), ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("lightning_tick_shape", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("lightning_tick_shape", generated(fault)), case)
    assert status == CHECK_FAILED, f"the lightning with a fault ({control}) passed '{case}': the test cannot see it"
