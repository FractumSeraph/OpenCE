"""A contrail point added since the points last aged (on a frame between ticks,
or by a projectile's hit) has no state yet: it is drawn in the contrail's first
state, not state -1, which halted a debug build in a network co-op game
("#-1 is not a valid index in [#0,#2)", from render_contrails_normal), and not
on its way to the next (ChupathingyCE's fix in render_contrails_normal's loop,
the fork's own contrail_point_state_get a duplicate of it: the test takes that
loop's lines as a function)."""
import pytest
from tools.harness import build, mutated, read, run

START = "\t\t\t\tpoint_state_index = (signed char)point->state_index;\n"
END = "\t\t\t\t\tstruct contrail_point_state);\n"


def code():
    source = read("source/render/render_contrails.c").replace("\r\n", "\n")
    start = source.index(START)
    body = source[start:source.index(END, start) + len(END)]
    return ("static struct contrail_point_state *contrail_point_state_get(\n"
            "\tstruct contrail_definition *definition,\n"
            "\tstruct contrail_point_datum const *point,\n"
            "\tboolean *transitioning)\n{\n"
            "\tshort point_state_index;\n\tboolean point_transitioning;\n"
            "\tstruct contrail_point_state *state;\n\n"
            + body +
            "\t*transitioning = point_transitioning;\n\treturn state;\n}\n")


def execute(source, case):
    return run(build("contrail_point_state", (("under_test.inc", source),)), case)


@pytest.mark.parametrize("case", ["new", "aged"])
def test_contrail_point_state(case):
    status, output = execute(code(), case)
    assert status == 0, output


@pytest.mark.parametrize("fault", [
    ("\t\t\t\t\tpoint_state_index = 0;\n", ""),
    ("\t\t\t\t\tpoint_transitioning = FALSE;\n", ""),
])
def test_negative_control(fault):
    source = mutated(code(), *fault)
    status, output = execute(source, "new")
    assert status == 1 and "check failed" in output, output
