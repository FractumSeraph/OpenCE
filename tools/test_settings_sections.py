# SPDX-License-Identifier: GPL-3.0-or-later
"""config.toml keeps each section's settings together. A section written
twice would be a second table of the same name, which TOML (and the game
reading the file back) refuses. The settings table (port/linux/src/
port_config.c) no longer keeps each section in one run (ChupathingyCE's
table splits display, network and debug, and so does this fork's since the
merge of 7e4683c6f): the new file is written a section at a time
(config_default_text, config_append_section), each gathering its settings
from the whole table, so the table's order cannot split one."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PORT_CONFIG = ROOT / "port" / "linux" / "src" / "port_config.c"


def function(text, name):
    match = re.search(r"^static [\w *]+\b" + name + r"\([^;{]*\)\s*\{", text, re.M)
    assert match, f"{name} not found"
    start = text.index("{", match.start())
    depth, end = 1, start + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[match.start():end]


def test_each_section_is_one_run():
    text = PORT_CONFIG.read_text(encoding="utf-8")
    table = text[text.index("static const struct config_setting config_settings"):]
    table = table[:table.index("\n};")]
    sections = [match.group(1) for match in re.finditer(r'^\t\{ "([a-z_0-9]+)\.', table, re.M)]
    assert sections, "no settings found"
    # (a section's settings, wherever they are in the table, are written under
    # its one header: every setting of the table, by its name's section)
    section = function(text, "config_append_section")
    assert 'snprintf(buffer, sizeof(buffer), "\\n[%s]\\n", section);' in section
    gather = section[section.index("for (index = 0; index < NUMBER_OF_CONFIG_SETTINGS; index++)"):]
    assert "!strncmp(setting->name, section, length)" in gather and "setting->name[length] == '.'" in gather
    # (the file: each listed section once, by config_sections; a section not
    # listed once, at its first setting)
    default = function(text, "config_default_text")
    assert "config_append_section(&text, config_sections[index].name" in default
    assert "if (seen)\n\t\t\t\t\t\tcontinue;" in default
    listed = text[text.index("config_sections[] ="):]
    listed = set(re.findall(r'\{ "([a-z_0-9]+)",', listed[:listed.index("\n};")]))
    # (the sections a split leaves are listed, so written once by their entry)
    runs = [name for index, name in enumerate(sections) if index == 0 or sections[index - 1] != name]
    # (Halo 2 and Halo 3 modes' own keys are unlisted: in the file only once the
    # player sets one, under a header of their own)
    split = {name for name in runs if runs.count(name) > 1} - {"controls_halo2", "controls_halo3"}
    assert split <= listed, sorted(split - listed)
