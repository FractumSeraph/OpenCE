"""Exchange pre-join datagrams without a map or an established connection."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


# OpenCE 1.1.0's (build-616) source/networking/network_client_manager.c
OPENCE_PREVIEW_TARGET = r"""
boolean network_game_client_preview_target(
	struct network_game_client *client,
	void const *advertisement,
	struct network_preview_target *target)
{
	short index;
	byte required = HALO_PORT_ADVERTISED_PREVIEW_FLAG | HALO_PORT_ADVERTISED_IN_PROGRESS_FLAG |
		HALO_PORT_ADVERTISED_CAPABILITIES_FLAG;

	if (!client || client->state != _network_game_client_state_searching || !client->connection)
		return FALSE;
	for (index = 0; index < MAXIMUM_NETWORK_ADVERTISED_GAMES; index++)
	{
		struct network_advertised_game *game = &client->available_games[index];

		if (advertisement != game)
			continue;
		if (!network_game_client_advertised_game_is_valid(game) ||
			(network_game_client_advertised_versions[index].flags & required) != required ||
			!network_game_client_advertised_versions[index].address ||
			game->maximum_player_count < 1 || game->maximum_player_count > HALO_PORT_MAXIMUM_NETWORK_PLAYERS ||
			game->engine_type < 0 || game->engine_type > game_engine_race)
			return FALSE;
		csmemset(target, 0, sizeof(*target));
		target->address = network_game_client_advertised_versions[index].address;
		csmemcpy(target->nonce, game->nonce, sizeof(target->nonce));
		target->map = game->map;
		csmemcpy(target->name, game->game_name, sizeof(target->name));
		target->engine = game->engine_type;
		target->maximum = game->maximum_player_count;
		target->score = game->unknown100;
		target->teams = game->has_teams;
		target->kind = network_game_client_advertised_versions[index].kind;
		return TRUE;
	}
	return FALSE;
}
"""


@pytest.mark.parametrize("case", ["legacy", "teams", "campaign", "malformed", "expired", "paging", "columns"])
def test_preview(case):
    source = read("port/linux/game/network_preview.c")
    manager = read("source/networking/network_client_manager.c")
    # (port, this fork: its own client asks for no preview, so its
    # network_game_client_preview_target says none; the host's answer, which
    # OpenCE 1.1.0's clients ask for, is tested with OpenCE's client half)
    assert "return FALSE;" in function(manager, "network_game_client_preview_target")
    code = OPENCE_PREVIEW_TARGET + "\n" + source[source.index("enum\n{"):]
    status, output = run(build("network_preview", (("preview.inc", code),)), case)
    assert status == 0, output
