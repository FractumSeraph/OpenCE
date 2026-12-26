# SPDX-License-Identifier: GPL-3.0-or-later
"""Each network game joined by code closes the overlay's menu screens
(menu_screens_close_all) where it opens the pregame screen: a screen left up
over it (QUIT, SETTINGS) took the frames, the pregame screen asked for none
of the machine's players, and a game in progress dropped the playerless
machine (the cross-play test's rejoin into OpenCE 1.0.9's game)."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

JOINS = {
    "source/interface/ui_widget.c": "network_game_client_direct_join_lobby_take()",
    "port/linux/game/direct_join.c": "static void joined(void)",
    "port/linux/game/browser_screen.c": "network_game_client_join_invite_host(browser_screen.connecting_invite)",
    "port/linux/game/network_test.c": "!network_test.joined && network_test_join_game()",
}


def test_each_join_closes_the_overlay():
    for name, anchor in JOINS.items():
        text = (ROOT / name).read_text(encoding="utf-8")
        start = text.index(anchor)
        after = text[start:start + 900]
        closes = after.index("ui_widgets_close_all();")
        assert re.search(r"#ifdef HALO_GUIDE\n(\s*/\*.*?\*/\n)?\s*menu_screens_close_all\(\);\n#endif",
                         after[closes:], re.S), name
        assert after.index("menu_screens_close_all();") < after.index("connected_pregame_screen"), name


def test_close_all_forgets_every_screen():
    text = (ROOT / "port/common/ui/game/menu_screens.c").read_text(encoding="utf-8")
    body = text[text.index("void menu_screens_close_all("):]
    body = body[:body.index("\n}\n")]
    for field in ("active = FALSE", "class = NULL", "return_count = 0", "suspended = NULL"):
        assert f"menu_screens.{field};" in body, field
    assert "void menu_screens_close_all(void);" in (ROOT / "port/linux/include/halo_menu_screens.h").read_text()
