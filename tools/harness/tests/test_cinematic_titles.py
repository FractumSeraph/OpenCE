"""The real cinematic_render (cinematics.c) over a fake scenario: a scenario's title is drawn in the game, not over a
menu, its time goes on under one, MCC non-wrapping titles keep their screen anchors without clipping, and an MCC
title's run of line breaks is one line (ChupathingyCE's mcc_hud_title_text, which took out the move-up to fit)."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402

CASES = ["mcc-title-bounds", "mcc-title-anchors", "mcc-title-text", "drawn-in-the-game", "not-over-a-menu", "time-goes-on-under-a-menu"]

# a fault in cinematic_render and the case that must catch it
NEGATIVE_CONTROLS = {
    "mcc-title-clipped": (("mcc_hud_title_bounds(&wide_bounds, title->justification, title->text_flags);",
                           "(void)0;"), "mcc-title-bounds"),
    "mcc-title-breaks-each-a-line": (("if (!breaking) collapsed[out++] = L'\\r';",
                                      "if (breaking || TRUE) collapsed[out++] = L'\\r';"), "mcc-title-text"),
    "mcc-title-text-not-drawn": (("mcc_hud_title_text(unicode_string_list_get_string(",
                                  "(unicode_string_list_get_string("), "mcc-title-text"),
    "drawn-over-a-menu": (("if (!ui_widgets_active())", "if (TRUE)"), "not-over-a-menu"),
    "time-stops-under-a-menu": (("active_title->time += game_time_get_paused()",
                                 "active_title->time += ui_widgets_active() || game_time_get_paused()"),
                                "time-goes-on-under-a-menu"),
}


def generated(fault=None):
    cinematics = read("source/cutscene/cinematics.c")
    header = read("source/cutscene/cinematics.h")
    config = "enum { MAXIMUM_QUEUED_CINEMATIC_TITLES = %d };\n" % constant(cinematics,
                                                                          "MAXIMUM_QUEUED_CINEMATIC_TITLES")
    for source, name in ((cinematics, "scenario_cutscene_title"), (header, "cinematic_title"),
                         (header, "cinematic_global_data")):
        config += structure(source, name) + "\n"
    # (ours shifts a title on a wide screen: that function too)
    # (ChupathingyCE's Stubbs mode times titles its own way: not on here)
    code = ("static boolean stubbs_mode_active(void) { return FALSE; }\n" +
            "\n".join(function(cinematics, name) for name in
                      ("cinematic_title_fade_out_start", "cinematic_title_holding")) + "\n" +
            function(cinematics, "cinematic_title_edge_shift") + "\n" + function(cinematics, "cinematic_render"))
    hud = read("port/linux/game/mcc_hud_draw.c")
    code = function(hud, "mcc_hud_title_bounds") + "\n" + function(hud, "mcc_hud_title_text") + "\n" + code
    if fault:
        code = mutated(code, *fault)
    return (("config.inc", config), ("under_test.inc", code + "\n"))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("cinematic_titles", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("cinematic_titles", generated(fault)), case)
    assert status == CHECK_FAILED, f"cinematics.c with a fault ({control}) passed '{case}': the test cannot see it"
