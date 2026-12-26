# SPDX-License-Identifier: GPL-3.0-or-later
"""The Chupathingy main menu on the overlay (port/common/ui/game/menu_main.c)
draws a picture for each row of chupathingy/main_menu.xml's list, and
DELTA's (menu_tags.c puts it in the list), where the list places them: a
row it has no look for was an empty slot, and its own row spacing (36, not
this fork's 32) pushed QUIT off the screen's bottom (MODS missing on
Android's main menu, DELTA and QUIT moved down)."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN_MENU = ROOT / "port/assets/menus/chupathingy/main_menu.xml"
OVERLAY = ROOT / "port/common/ui/game/menu_main.c"


def tag_name(widget: str) -> str:
    return "pc\\" + widget.replace("/", "\\")


def list_rows() -> list:
    text = MAIN_MENU.read_text(encoding="utf-8")
    start = text.index('<widget name="chupathingy/main_menu_list"')
    body = text[start:text.index("</widget>", start)]
    return re.findall(r'<child widget="([^"]+)" x="(\d+)" y="(\d+)"/>', body)


def looks() -> set:
    text = OVERLAY.read_text(encoding="utf-8")
    table = text[text.index("row_looks[] ="):]
    table = table[:table.index("};")]
    return {tag.replace("\\\\", "\\") for tag in re.findall(r'\{ "([^"]+)", "[^"]+" \}', table)}


def test_every_row_has_a_look():
    known = looks()
    rows = [name for name, _, _ in list_rows()] + ["chupathingy/main_menu_delta"]
    for name in rows:
        assert tag_name(name) in known, name


def test_rows_stay_on_the_screen():
    rows = list_rows()
    # (DELTA goes in before QUIT, one spacing lower each from there)
    spacing = int(rows[-1][2]) - int(rows[-2][2])
    bottom = int(rows[-1][2]) + spacing + 33
    assert bottom <= 480, bottom


def test_places_are_the_lists():
    text = OVERLAY.read_text(encoding="utf-8")
    assert "ui_widget_port_screen_row_places" in text
    assert "ROW_SPACING" not in text and "ROWS_Y" not in text
    assert "short ui_widget_port_screen_row_places(" in (ROOT / "source/interface/ui_widget.c").read_text(
        encoding="utf-8")
