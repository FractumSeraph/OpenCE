#include "harness.h"
#include "enums.inc"
/* The shield effects of a network game (port/linux/game/network_host_policy.c):
the host's choice for every machine, read from network.shield_effects, or
"players", each machine's own settings; the host's message a client takes,
checked whole. */
typedef unsigned short word;
typedef word message_header;
#define GET_MESSAGE_TYPE(message) (((message) >> 2) & 3)
enum { _distributed_to_clients_reliably };
struct distributed_message_header { message_header header; byte type; byte count; long game_time; };
struct distributed_riding_latched { real damage_speed, teleport_step, moved_alone, air_grip; word look_carry, cabin_grace; };
static char const *setting = "stock";
static unsigned long changes = 1;
static short connection = _game_connection_local;
static boolean unreliable;
static boolean coop;
static boolean network_coop_active(void){return coop;}
static int look_setting;
int config_boolean(char const *name){(void)name;return FALSE;}
char const *config_string(char const *name){(void)name;return setting;}
unsigned long config_changes(void){return changes;}
static short game_connection(void){return connection;}
/* (source/networking/opence_wire_game.c: a client's, as message 113 said; a
host's own setting, network_distributed.c) */
static struct { boolean heard, allowed; } opence_wire_shield_look;
static boolean network_distributed_host_allows_shield_look(void){return look_setting!=0;}
#include "look.inc"
static boolean game_in_progress(void){return TRUE;}
static boolean main_menu_is_active(void){return FALSE;}
static boolean network_connection_last_read_was_unreliable(void){return unreliable;}
/* the host's network version and its layout's largest shield effects value
(network_rules.c: 6 built in, a signed legacy table's past 38) */
#define NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM 6
#define NETWORK_RULES_SHIELD_EFFECTS_LIMIT 15
struct network_rules_layout { unsigned version; int settings_size, options_size, shield_effects_maximum; };
static unsigned host_version = 38;
static int table_maximum = 6;
static unsigned int network_game_client_host_network_version(void){return host_version;}
static void network_rules_layout(unsigned version,struct network_rules_layout *layout)
{
 memset(layout,0,sizeof(*layout));layout->version=version;
 layout->shield_effects_maximum=version>38&&version!=0xFFFF?table_maximum:6;
}
static short vehicle_riding_map(void){return NONE;}
static void vehicle_riding_map_received(short map){(void)map;}
static void vehicle_riding_latched_get(struct distributed_riding_latched *out){memset(out,0,sizeof(*out));}
static void vehicle_riding_latched_received(struct distributed_riding_latched const *in){(void)in;}
static void vehicle_riding_latched_forget(void){}
static void distributed_send(void *data,byte type,int count,word size,int destination){(void)data;(void)type;(void)count;(void)size;(void)destination;}
static void distributed_send_to_machine_reliably(long machine,void *data,byte type,int count,word size){(void)machine;(void)data;(void)type;(void)count;(void)size;}
#include "under_test.inc"

/* the host's message, as host_policy_send_word makes it, from the host's stream */
static struct host_policy_word_message message_of(word effects)
{
 struct host_policy_word_message message;
 memset(&message,0,sizeof(message));
 message.header.header=2<<2;message.header.type=_distributed_message_shield_effects;message.header.count=1;
 message.value=effects;
 return message;
}

static void take(struct host_policy_word_message message)
{
 network_host_policy_handle_message(NONE,(word const *)&message,sizeof(message));
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("offline") {
  setting="light_show";changes++;
  CHECK(network_shield_effects()==NONE,"offline: each player's own settings");
 } else CASE("host") {
  connection=_game_connection_network_server;
  setting="stock";changes++;
  CHECK(network_shield_effects()==_shield_effects_stock,"the default: stock, for everyone");
  setting="light_show_overshield";changes++;
  CHECK(network_shield_effects()==_shield_effects_light_show_overshield,"the host's choice");
  setting="players";changes++;
  CHECK(network_shield_effects()==NONE,"players: the host draws its own settings'");
  setting="nonsense";changes++;
  CHECK(network_shield_effects()==_shield_effects_stock,"an unknown value: stock");
 } else CASE("client") {
  connection=_game_connection_network_client;
  network_host_policy_reset();
  CHECK(network_shield_effects()==_shield_effects_stock,"stock until the host's choice arrives");
  take(message_of(_shield_effects_glow));
  CHECK(network_shield_effects()==_shield_effects_glow,"the host's choice");
  take(message_of(_shield_effects_players));
  CHECK(network_shield_effects()==NONE,"players: the client draws its own settings'");
 } else CASE("client_untrusted") {
  struct host_policy_word_message message;
  connection=_game_connection_network_client;
  network_host_policy_reset();
  take(message_of(_shield_effects_glow));
  take(message_of(NUMBER_OF_SHIELD_EFFECTS));
  CHECK(network_shield_effects()==_shield_effects_glow,"a value past the last refused");
  message=message_of(_shield_effects_players);message.reserved=1;take(message);
  CHECK(network_shield_effects()==_shield_effects_glow,"reserved bytes set refused");
  unreliable=TRUE;take(message_of(_shield_effects_players));unreliable=FALSE;
  CHECK(network_shield_effects()==_shield_effects_glow,"an unreliable read refused");
  message=message_of(_shield_effects_players);
  network_host_policy_handle_message(3,(word const *)&message,sizeof(message));
  CHECK(network_shield_effects()==_shield_effects_glow,"another machine than the host refused");
 } else CASE("client_newer_host") {
  connection=_game_connection_network_client;
  network_host_policy_reset();
  take(message_of(_shield_effects_glow));
  host_version=39;table_maximum=9;
  take(message_of(10));
  CHECK(network_shield_effects()==_shield_effects_glow,"a value past the newer host's layout refused");
  take(message_of(16));
  CHECK(network_shield_effects()==_shield_effects_glow,"a value past the limit refused");
  take(message_of(9));
  CHECK(network_shield_effects()==_shield_effects_stock,"a value of the newer host's layout this build has no look for: stock");
  take(message_of(_shield_effects_light_show));
  CHECK(network_shield_effects()==_shield_effects_light_show,"and one it has");
 } else CASE("coop") {
  /* an online co-op game: each player's own, whatever the host chose */
  connection=_game_connection_network_server;
  setting="light_show_overshield";changes++;
  coop=TRUE;
  CHECK(network_shield_effects()==NONE,"co-op host: each player's own");
  connection=_game_connection_network_client;
  network_host_policy_reset();
  take(message_of(_shield_effects_glow));
  CHECK(network_shield_effects()==NONE,"co-op client: each player's own");
  coop=FALSE;
  CHECK(network_shield_effects()==_shield_effects_glow,"not co-op: the host's choice");
 } else CASE("look") {
  /* each player's own shield look: offline and in co-op always; a host's own
  setting; a client's as its host's message said */
  CHECK(network_shield_look_allowed(),"offline: the player's own");
  connection=_game_connection_network_server;
  CHECK(!network_shield_look_allowed(),"a host that has not allowed it: classic");
  look_setting=1;changes++;
  CHECK(network_shield_look_allowed(),"a host that has: each player's own");
  connection=_game_connection_network_client;
  CHECK(!network_shield_look_allowed(),"a client that has heard nothing: classic, whatever its own setting");
  opence_wire_shield_look.allowed=TRUE;
  CHECK(network_shield_look_allowed(),"and one whose host allows it");
  opence_wire_shield_look.allowed=FALSE;coop=TRUE;
  CHECK(network_shield_look_allowed(),"co-op client: its own");
 } else return 2;
 return 0;
}
