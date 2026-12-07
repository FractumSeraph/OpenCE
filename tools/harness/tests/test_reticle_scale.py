"""The reticle's size (this fork: ChupathingyCE's display.reticle_scale, main.c's first_person_reticle_scale, with
display.reticle_scales_with_fov; OpenCE's own RETICLE setting is left out) and view_fov.c's render_reticle_scale, the
view's own scale alone, which the HUD's one place that scales the centre crosshair uses, so the size is not applied
twice: its multiple at any view, the field of view's scale when it follows it, its menu row."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

CASES = ["match", "split", "ratio-kept", "fixed", "follows-fov", "range", "live", "first-person-only"]
CONTROLS = {
    # the default no longer following the view
    "ratio-ignored": (("return render_fov_reticle_scale(local_player_index);", "return 1.0f;"), "match"),
    # the size setting applied in view_fov.c too: the reticle scaled twice
    "twice": (("return render_fov_reticle_scale(local_player_index);",
               "return render_fov_reticle_scale(local_player_index) * (real)config_real(\"display.reticle_scale\");"),
              "match"),
    # a multiple outside the range accepted
    "no-range": (("PIN((real)config_real(\"display.reticle_scale\"), 0.5f, 2.0f)",
                  "(real)config_real(\"display.reticle_scale\")"), "range"),
    # the setting read once, a change needing a restart
    "stale": (("if (read_at != config_changes())", "if (read_at == (unsigned long)-1)"), "live"),
    # the field of view ignored with display.reticle_scales_with_fov on
    "fov-ignored": (("return size / local_view_scales[local_player_index];", "return size;"), "follows-fov"),
    # the field of view followed with it off
    "fixed-ignored": (("if (!enabled)\n\t\treturn size;", "if (!enabled && FALSE)\n\t\treturn size;"), "fixed"),
    # another view than first person's scaled
    "any-perspective": (("director_get_perspective(local_player_index) != _director_perspective_first_person",
                         "FALSE"), "first-person-only"),
}


def state(source):
    return "\n".join(line for line in source.splitlines()
                     if line.startswith(("static real reticle_scales[", "static real authored_vertical[")))


def generated(control=None):
    source = read("port/linux/game/view_fov.c")
    code = "\n".join([state(source)] + [function(source, name) for name in
                                        ("render_fov_reticle_scale", "render_reticle_scale")]
                     + [function(read("source/main/main.c"), "first_person_reticle_scale")])
    if control:
        code = mutated(code, *CONTROLS[control][0])
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("reticle_scale", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("reticle_scale", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_hud_scales_only_the_centre_crosshair():
    draw = function(read("source/interface/hud_draw.c"), "hud_draw_bitmap_with_meter")
    assert "absolute_placement->corner == _hud_anchor_center ?" in draw
    assert "render_reticle_scale(render.local_player_index) : 1.0f" in draw
    assert "render_fov_reticle_scale" not in draw


def test_fog_keeps_the_view_ratio():
    """The fog asks whether the view is the stock one (this fork: main.c's first_person_field_of_view_widened), not
    the reticle's size."""
    fog = read("source/rasterizer/xbox/rasterizer_xbox_environment_fog.c")
    assert "first_person_field_of_view_widened(render.local_player_index)" in fog
    assert "reticle_scale" not in fog


def _rows(node, key):
    """Every menu row (label, setting, choices, ...) of the setting, anywhere in port_settings.SCREENS."""
    if isinstance(node, dict):
        return [row for value in node.values() for row in _rows(value, key)]
    if isinstance(node, (list, tuple)):
        if len(node) >= 3 and node[1] == key and isinstance(node[0], str):
            return [node]
        return [row for value in node for row in _rows(value, key)]
    return []


def test_menu_row():
    """This fork: ChupathingyCE's RETICLE SIZE row, 50% to 200% (main.c pins the setting to 0.5-2), and RETICLE
    FOLLOWS FOV."""
    import port_settings
    rows = _rows(port_settings.SCREENS, "display.reticle_scale")
    assert len(rows) == 1 and rows[0][0] == "RETICLE SIZE:"
    values = [float(value) for label, value in rows[0][2]]
    assert values == sorted(values) and values[0] == 0.5 and values[-1] == 2.0 and 1.0 in values
    assert [label for label, value in rows[0][2]] == [f"{round(value * 100)}%" for value in values]
    assert _rows(port_settings.SCREENS, "display.reticle_scales_with_fov")
    assert '{ "display.reticle_scale", _config_real, "1.0", "HALO_RETICLE_SCALE"' in \
        read("port/linux/src/port_config.c")
    assert "| `display.reticle_scale` | `1.0` | `HALO_RETICLE_SCALE` |" in read("port/linux/README.md")
    assert "PIN((real)config_real(\"display.reticle_scale\"), 0.5f, 2.0f)" in \
        function(read("source/main/main.c"), "first_person_reticle_scale")


@pytest.mark.skip(reason="this fork: OpenCE's Custom Edition video screen (custom_edition_menu_settings.inl) is left "
                         "out; the Gearbox menus' settings come from tools/port_settings.py (test_menu_row)")
def test_custom_edition_row():
    pass


def test_passenger_reticle_stays_on_projected_shot():
    geometry = function(read("source/interface/hud_draw.c"), "hud_draw_bitmap_internal")
    offset = function(read("port/linux/game/passenger_camera.c"), "passenger_camera_reticle_offset")
    status, output = run(build("reticle_geometry", (("geometry.inc", offset + geometry),)), "")
    assert status == 0, output


@pytest.mark.skip(reason="this fork: OpenCE's Custom Edition video screen (custom_edition_menu_settings.inl) is left "
                         "out, and with it its reticle spinner's load and save")
def test_custom_edition_reticle_load_save_and_defaults():
    pass
