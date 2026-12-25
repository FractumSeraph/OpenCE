"""The port's own textures (the sharp text's atlas, the menus' art, the
high-res HUD's sheets) are made whichever renderer draws: what makes them
asks xgpu_textures_ready, not xgpu_gl_ready, which is false under bgfx (the
64-bit builds' default) and left their menus and HUD without text."""

import re
from pathlib import Path

SOURCES = Path(__file__).resolve().parent.parent / "port" / "linux" / "src"


def body(name: str, function: str) -> str:
    text = (SOURCES / name).read_text(encoding="utf-8")
    bodies = re.findall(rf"^[a-z][^\n;]*\b{function}\([^;{{]*\)\n\{{\n(.*?)^\}}", text, re.M | re.S)
    assert len(bodies) == 1, (name, function, len(bodies))
    return bodies[0]


def test_textures_are_made_under_every_renderer() -> None:
    for name, function in (("text_hires.c", "text_hires_atlas_texture"),
                           ("hud_hires.c", "png_pixels_texture"),
                           ("hud_hires.c", "hud_hires_override_texture")):
        code = body(name, function)
        assert "xgpu_textures_ready()" in code, (name, function)
        assert "xgpu_gl_ready()" not in code, (name, function)


def test_no_opengl_before_the_renderer_is_asked() -> None:
    code = body("hud_hires.c", "png_pixels_texture")
    assert code.count("glGenTextures") == 1
    assert code.index("xgpu_bgfx_texture_create") < code.index("glGenTextures")
