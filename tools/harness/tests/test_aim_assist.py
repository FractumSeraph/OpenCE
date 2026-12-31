"""Host aim policy and real mouse/controller/touch selection, without assets."""
import re,sys
from pathlib import Path
import pytest
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from harness import build,read,enum_with,function,mutated,run,CHECK_FAILED

def generated(fault=None):
    enums=enum_with(read('port/linux/game/network_host_policy.h'),'_shield_effects_stock')+'\n'
    policy=enums+re.sub(r'^#include "[^"\n]+"\n','',read('port/linux/game/network_host_policy.c'),flags=re.M)
    input_source=read('port/common/input/host/xinput_sdl.c')
    # (this fork: xinput_sdl.c asks network_distributed.c's copy of the host's
    # policy, network_aim_assist_blocked, which the same message 90 sets as it
    # sets network_aim_assist.c's; here it is network_aim_assist.c's, and the
    # mouse's device test is network_rules.c's)
    # (ChupathingyCE's: a controller connected keeps a pad player's magnetism
    # until anything aims; none here, as before it)
    inp='#include <stdint.h>\nstatic int SDL_HasGamepad(void){return 0;}\n'+function(read('port/linux/game/network_rules.c'),'network_rules_mouse_is_aim_device')
    inp+='\nstatic unsigned char network_aim_assist_blocked(void){return network_aim_assist_block_mouse();}\n'
    inp+=function(input_source,'halo_linux_mouse_aiming')
    if fault=='authority': policy=mutated(policy,'machine_index != NONE ||','FALSE ||')
    if fault=='override': inp=mutated(inp,'if (network_aim_assist_blocked())','if (FALSE)')
    if fault=='controller': inp=mutated(inp,'if (gamepad_index != 0)\n\t\treturn FALSE;','if (FALSE)\n\t\treturn FALSE;')
    return (('policy.inc',policy),('input.inc',inp),('message_ids.inc',message_ids()))

@pytest.mark.parametrize('case',['allowed','devices','scope','replication','admission','reset'])
def test_case(case):
    status,output=run(build('aim_assist',generated()),case)
    assert status==0,output

@pytest.mark.parametrize('fault,case',[('authority','admission'),('override','devices')])
def test_negative(fault,case):
    status,output=run(build('aim_assist',generated(fault)),case)
    assert status==CHECK_FAILED,output

def test_menu():
    # (this fork: the Gearbox player edit page's row went with those menus,
    # ChupathingyCE #2705; the host's setup reads and writes the setting)
    source = read('port/linux/game/menu_functions.c')
    assert 'config_boolean("network.block_mouse_aim_assist")' in source
    assert 'host_write("network.block_mouse_aim_assist"' in source


def message_ids():
    """Compile the production IDs so map-sharing collisions reach the tests."""
    return re.search(r'enum\s*\{.*?_distributed_message_player_prediction.*?\};',
                     read('port/linux/game/network_distributed.h'), re.S).group(0)


def test_message_ids():
    import network_format
    messages = {name: int(value) for name, value in network_format.items().items()
                if name.startswith('enum _distributed_message_')}
    # (92 is two kinds, told apart by the mode in play: distributed_forge_edits)
    assert messages.pop('enum _distributed_message_h3_forge_edits') == messages['enum _distributed_message_client_build'] == 92
    assert len(set(messages.values())) == len(messages), messages
    assert messages['enum _distributed_message_aim_assist_policy'] == 90
    assert [messages['enum _distributed_message_map_share_' + name]
            for name in ('request', 'offer', 'sources', 'progress')] == [83, 84, 85, 86]
