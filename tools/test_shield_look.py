"""The player shield's look (port/linux/game/shield_look.c, shield_arcs.inl):
Classic by default, Enhanced only where the host allows it (its own
network.allow_shield_look, a dedicated server's allow_shield_look, OpenCE's
message 113 to a client). This fork draws OpenCE's own look (chester's, #939),
the first-person arms' with it; tools/harness/tests/test_shield_look.py runs it."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


LOOK = read("port/linux/game/shield_look.c")


def function(source, name):
    match = re.search(r"^(?:static )?[a-z][^;\n]*\b" + name + r"\((?:[^;{]*?)\)\s*\n\{", source, re.M | re.S)
    assert match, name
    return source[match.start():source.index("\n}\n", match.end()) + 3]


def test_classic_by_default_and_for_xbox_and_shadowrun():
    config = read("port/linux/src/port_config.c")
    assert re.search(r'\{ "display\.shield_look", _config_string, "\\"classic\\""', config)
    assert re.search(r'\{ "network\.allow_shield_look", _config_boolean, "false"', config)
    # (the Xbox look and Shadowrun's session draw the Classic look)
    assert '{ "display.shield_look", "shield_look", { NULL, "classic" } },' in config
    assert '{ "display.shield_look", "classic" },' in config
    # (OpenCE's word for it, in older settings files, becomes ours)
    assert '{ "display.shield_look", "classic_with_sprinkles", "enhanced",' in config
    assert '!strcmp(config_string("display.shield_look"), "enhanced")' in function(LOOK, "shield_look_update")
    rows = read("port/linux/src/settings_rows.c")
    assert '"SHIELD LOOK", "display.shield_look", _kind_choices, shield_look_choices' in rows
    assert '{ "classic", "enhanced", NULL }' in rows
    assert '"ALLOW SHIELD LOOK"' in rows
    # (this fork's draws on OpenGL as on bgfx)
    assert '!strcmp(key, "display.shield_look")' not in rows


def test_the_host_decides():
    update = function(LOOK, "shield_look_update")
    assert "enabled = requested && network_shield_look_allowed();" in update
    assert "opence_wire_shield_look_allowed()" in \
        function(read("port/linux/game/network_host_policy.c"), "network_shield_look_allowed")
    wire = read("source/networking/opence_wire_game.c")
    allowed = function(wire, "opence_wire_shield_look_allowed")
    # (co-op always; a host by its own permission; a client by its host's 113)
    assert allowed.index("network_coop_active()") < allowed.index("_game_connection_network_server")
    assert "return network_distributed_host_allows_shield_look();" in allowed
    assert "return opence_wire_shield_look.allowed;" in allowed
    distributed = read("port/linux/game/network_distributed.c")
    host = function(distributed, "network_distributed_host_allows_shield_look")
    assert "network_coop_active()" in host and 'config_boolean("network.allow_shield_look")' in host
    # (113 only to the machines that joined with the lobby bit: OpenCE 46's and ours)
    send = function(distributed, "distributed_send_shield_look_to")
    assert "if (!opence_wire_host_machine_reads_shield_look(machine_index))\n\t\treturn;" in send
    reads = function(wire, "opence_wire_host_machine_reads_shield_look")
    assert "opence_wire_host_machine_features(machine_index) & HALO_PORT_JOIN_LOBBY" in reads
    assert "network_rules_shield_look_write(" in send
    # (told when a client has loaded, on a change, and from a new game)
    assert "distributed_tell_shield_look(machine_index);" in distributed
    assert "distributed_tell_shield_look(NONE);" in distributed
    assert "distributed_shield_look_sent = NONE;" in distributed
    server = read("port/common/server/host/server_config.c")
    assert '{ "allow_shield_look", SERVER_FIELD_BOOLEAN, 0, 1, "HALO_DEDICATED_ALLOW_SHIELD_LOOK",' in server
    assert "network_distributed_set_shield_look_allowed(allowed);" in read("port/common/server/host/dedicated.c")


def test_hooks():
    objects = read("source/render/render_objects.c")
    assert "shield_look_apply(object_index, definition->object.model.index," in objects
    assert "shield_look_update();" in read("source/render/render.c")
    lights = read("source/objects/object_lights.c")
    assert lights.count("shield_look_reset();") == 3
