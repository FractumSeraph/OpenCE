"""The real observer_apply_rotational_displacement and observer_rotational_displacement (observer.c,
ChupathingyCE's small-turn fix, which the fork's own observer_rotation_vector_from_matrices was a duplicate of): the
observer turns the camera a step a frame and measures the turn left; normalize3d's cutoff made a step of less than
0.0001 none and measured a turn of less than 0.0002 as none, so at thousands of frames a second the main menu's camera
moved but never turned. In a frame shorter than a tick (observer_port_frame_within_tick: here 60 frames a second)
turns however small are made and measured; at a tick a frame, the Xbox's steps."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, inline, mutated, read, run, structure  # noqa: E402

CASES = ["small step", "large step", "small turn left", "large turn left", "no turn", "agree"]

NEGATIVE_CONTROLS = {
    # the game's: normalize3d's cutoff on the step
    "step-cutoff": (("observer_port_frame_within_tick() ? magnitude3d(&axis) : normalize3d(&axis)",
                     "normalize3d(&axis)"), "small step"),
    # the game's: vector_from_matrices4x3's measure (quaternion_to_angle_and_vector)
    "measure-cutoff": (("\t\tlength = magnitude3d(rotation);\n",
                        "\t\tlength = magnitude3d(rotation);\n\t\tif (length < 0.0001f) length = 0.f;\n"),
                       "small turn left"),
    # the longer way round
    "long-way": (("\t\t\tif (angle > _pi)\n", "\t\t\tif (0)\n"), "large turn left"),
    # every frame a tick long: the Xbox's cutoff, so the small step is dropped
    "tick-frames": (("return observer_globals.dtime > 0.001f", "return 0 && observer_globals.dtime > 0.001f"),
                    "small step"),
}


def generated(fault=None):
    maths = read("source/math/real_math.h").replace("\r\n", "\n")
    matrices = read("source/math/matrix_math.c").replace("\r\n", "\n")
    observer = read("source/camera/observer.c").replace("\r\n", "\n")
    real_math = read("source/math/real_math.c").replace("\r\n", "\n")
    config = "\n".join([
        "#define _real_epsilon 0.0001f",
        "#define _pi ((real)3.14159265358979323846f)",
        "typedef struct { real n[3]; } unused_vector;",
        structure(maths, "real_matrix4x3"),
        "typedef struct real_matrix4x3 real_matrix4x3;",
        structure(maths, "real_quaternion"),
        "typedef struct real_quaternion real_quaternion;",
        "static real_vector3d const zero_vector = { 0.f, 0.f, 0.f };",
        "static real_vector3d const *global_zero_vector3d = &zero_vector;",
        "static short matrix4x3_next[3] = { 1, 2, 0 };",
        # (a frame of 60 a second: shorter than a tick)
        "static struct { real dtime; } observer_globals = { 1.f / 60.f };",
        "#define match_assert_valid_real_vector3d_axes2(file, line, forward, up) ((void)0)",
        # (the Xbox's measure, taken only at a tick a frame: not here)
        "static real_vector3d *vector_from_matrices4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, "
        "real_vector3d *rotation) { (void)a; (void)b; rotation->i = rotation->j = rotation->k = 1000.f; "
        "return rotation; }",
    ]) + "\n"
    code = "\n".join(
        [inline(maths, name) for name in ["square_root", "arctangent", "dot_product3d", "magnitude_squared3d",
                                          "magnitude3d", "scale_vector3d", "normalize3d", "cross_product3d",
                                          "negate_vector3d", "set_real_point3d"]] +
        [function(real_math, "rotate_vector_about_axis")] +
        [function(matrices, name) for name in ["matrix4x3_inverse", "matrix4x3_multiply",
                                               "matrix4x3_rotation_to_quaternion", "matrix4x3_rotation_from_vectors"]] +
        [function(observer, name) for name in ["observer_port_frame_within_tick",
                                               "observer_apply_rotational_displacement",
                                               "observer_rotational_displacement"]] +
        # (the turn between two cameras' matrices, as the test measures it:
        # observer_rotational_displacement takes their forward and up)
        ["static void observer_rotation_vector_from_matrices(real_matrix4x3 const *matrix0, "
         "real_matrix4x3 const *matrix1, real_vector3d *rotation)\n{\n"
         "\tobserver_rotational_displacement(&matrix0->forward, &matrix0->up, &matrix1->forward, &matrix1->up, "
         "rotation);\n}\n"]) + "\n"
    if fault:
        code = mutated(code, *fault)
    return (("config.inc", config), ("under_test.inc", code))


def test_the_observer_uses_them():
    """The observer measures the turn left with observer_rotational_displacement, by its own measure in a frame
    shorter than a tick."""
    observer = read("source/camera/observer.c").replace("\r\n", "\n")
    displacement = function(observer, "observer_rotational_displacement")
    assert "if (!observer_port_frame_within_tick())\n\t\tvector_from_matrices4x3(" in displacement
    assert "matrix4x3_rotation_to_quaternion(&relative, &quaternion);" in displacement


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("observer_small_turns", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("observer_small_turns", generated(fault)), case)
    assert status == CHECK_FAILED, output
