#!/usr/bin/env python3
"""The keyboard's actions fit the 32 bits of halo_keyboard_actions, each has its setting, and the
controller vibration setting is the rumble's alone (all three were broken by merges in December 2026)."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "port/linux/include/halo_keyboard.h").read_text(encoding="utf-8")
INPUT = (ROOT / "port/common/input/host/xinput_sdl.c").read_text(encoding="utf-8")


def plain(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def actions():
    body = plain(HEADER).split("HALO_KEYBOARD_MOVE_FORWARD", 1)[1].split("NUMBER_OF_HALO_KEYBOARD_ACTIONS", 1)[0]
    held, past = body.split("NUMBER_OF_HALO_KEYBOARD_HELD_ACTIONS,", 1)
    names = lambda part: re.findall(r"^\s*(HALO_KEYBOARD_[A-Z_]+)", part, re.M)
    return ["HALO_KEYBOARD_MOVE_FORWARD", *names(held)], names(past)


def test_actions_with_a_bit_fit_32():
    held, past = actions()
    assert len(held) <= 32, f"{len(held)} actions: an unsigned long has 32 bits on Windows and in the browser"
    assert past == ["HALO_KEYBOARD_SCREENSHOT"]
    assert "action < NUMBER_OF_HALO_KEYBOARD_HELD_ACTIONS; action++" in INPUT


def test_each_action_has_its_setting():
    table = plain(INPUT.split("binding_settings[NUMBER_OF_HALO_KEYBOARD_ACTIONS] =", 1)[1].split("};", 1)[0])
    settings = re.findall(r'"controls\.([a-z_]+)"|(\bNULL\b)', table)
    held, past = actions()
    assert len(settings) == len(held) + len(past)
    for name, (setting, none) in zip([*held, *past], settings):
        if not none:
            assert name == "HALO_KEYBOARD_" + setting.upper()


def test_vibration_setting_stops_only_the_rumble():
    for part in INPUT.split('config_boolean("input.controller_vibration")')[1:]:
        assert re.match(r"\)+\s*\{?\s*(touch_input_rumble|if \(\(low)", plain(part)), part[:80]
