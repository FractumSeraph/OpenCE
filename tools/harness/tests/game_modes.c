#include "harness.h"
#include <wchar.h>
#include "enums.inc"
/* OpenCE's gametypes (port/linux/game/game_modes.c): a gametype's options
kept in range, the modes each game engine and teams allow, and the kinds'
names. The rules the game plays by are source/game/game_modes.c's
(tools/test_gun_game_rules.py, tools/test_infection_rules.py). */
typedef unsigned short word;
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
#define csmemset memset
#include "structures.inc"

static struct game_variant_options options;
#include "under_test.inc"

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("sanitize_defaults") {
  /* (a gametype saved before OpenCE's: every byte 0) */
  memset(&options,0,sizeof(options));
  game_modes_options_sanitize(&options);
  CHECK(options.mode==_game_mode_none&&!options.hardcore,"no mode");
  CHECK(options.infection_initial_zombies==1&&options.infection_zombie_speed==150&&
   options.infection_skull_damage==200&&options.infection_respawn_time==5,"Infection's defaults");
  CHECK(options.infection_countdown==0,"a countdown of 0 is one");
 } else CASE("options_default") {
  memset(&options,0xAA,sizeof(options));
  game_modes_options_default(&options);
  CHECK(options.mode==_game_mode_none&&!options.hardcore,"no mode, not Hardcore");
  CHECK(options.infection_countdown==10&&options.infection_zombie_shields&&options.gun_game_melee_demotes,
   "a countdown, zombies' shields, melee demotes");
  CHECK(options.time_limit==(short)0xAAAA,"the game type's own options left alone");
  CHECK(options.starting_fragmentation_grenades==_starting_grenades_game&&
   options.starting_plasma_grenades==_starting_grenades_game,"the game's own starting grenades");
  game_modes_options_sanitize(&options);
  CHECK(options.infection_countdown==10&&options.infection_zombie_speed==150,"the defaults are in range");
 } else CASE("sanitize_range") {
  /* (another machine's, or a file's, out of range) */
  memset(&options,0xFF,sizeof(options));
  game_modes_options_sanitize(&options);
  CHECK(options.mode==_game_mode_none,"an unknown mode is none");
  CHECK(options.hardcore==TRUE&&options.infection_zombie_shields==TRUE&&options.gun_game_melee_demotes==TRUE,
   "booleans are 0 or 1");
  CHECK(options.infection_initial_zombies==1&&options.infection_zombie_speed==150&&options.infection_skull_damage==200&&
   options.infection_respawn_time==5&&options.infection_countdown==10,"out of range: the defaults");
  CHECK(options.gun_game_order==_gun_game_order_strongest_first,"an unknown order");
  CHECK(options.starting_fragmentation_grenades==_starting_grenades_game&&
   options.starting_plasma_grenades==_starting_grenades_game,"unknown starting grenades: the game's own");
  for(int index=0;index<(int)sizeof(options.reserved);index++) CHECK(options.reserved[index]==0,"reserved cleared");
 } else CASE("sanitize_keeps") {
  memset(&options,0,sizeof(options));
  options.mode=_game_mode_infection;options.infection_initial_zombies=16;options.infection_zombie_speed=200;
  options.infection_skull_damage=100;options.infection_respawn_time=30;options.infection_countdown=30;
  options.gun_game_order=_gun_game_order_random;
  options.starting_fragmentation_grenades=MAXIMUM_STARTING_GRENADES+1;options.starting_plasma_grenades=1;
  game_modes_options_sanitize(&options);
  CHECK(options.starting_fragmentation_grenades==MAXIMUM_STARTING_GRENADES+1&&options.starting_plasma_grenades==1,
   "four frags and no plasma grenades kept");
  CHECK(options.mode==_game_mode_infection&&options.infection_initial_zombies==16&&options.infection_zombie_speed==200&&
   options.infection_skull_damage==100&&options.infection_respawn_time==30&&options.infection_countdown==30&&
   options.gun_game_order==_gun_game_order_random,"values in range are kept");
 } else CASE("variant_mode") {
  struct game_variant variant;
  memset(&variant,0,sizeof(variant));memset(&options,0,sizeof(options));
  variant.game_engine_index=game_engine_slayer;
  options.mode=_game_mode_swat;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_swat,"SWAT, free for all");
  variant.universal_variant.teams=TRUE;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_swat,"SWAT, teams");
  options.mode=_game_mode_infection;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_infection,"Infection on teams");
  variant.universal_variant.teams=FALSE;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"no Infection without teams");
  options.mode=_game_mode_gun_game;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_gun_game,"Gun Game, free for all");
  variant.universal_variant.teams=TRUE;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"no Gun Game on teams");
  variant.universal_variant.teams=FALSE;variant.game_engine_index=game_engine_ctf;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"Slayer's modes only");
  options.mode=_game_mode_headhunter;variant.game_engine_index=game_engine_king;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_headhunter,"Headhunter, free for all");
  variant.universal_variant.teams=TRUE;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_headhunter,"Headhunter, teams");
  variant.game_engine_index=game_engine_slayer;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"Headhunter is King's only");
  options.mode=_game_mode_swat;variant.game_engine_index=game_engine_king;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"no SWAT of King");
  options.mode=NUMBER_OF_GAME_MODES;variant.game_engine_index=game_engine_none;
  CHECK(game_modes_variant_mode(&variant,&options)==_game_mode_none,"a mode this build does not know, no engine");
  CHECK(game_modes_variant_mode(NULL,&options)==_game_mode_none&&game_modes_variant_mode(&variant,NULL)==_game_mode_none,
   "none without a gametype");
 } else CASE("kind") {
  struct game_variant variant;
  memset(&variant,0,sizeof(variant));memset(&options,0,sizeof(options));
  variant.game_engine_index=game_engine_slayer;variant.universal_variant.teams=TRUE;
  CHECK(game_modes_kind(&variant,&options)==0,"a stock gametype has no kind");
  CHECK(game_modes_kind_name(game_engine_slayer,0,TRUE)==NULL,"named by its engine");
  options.mode=_game_mode_infection;options.hardcore=TRUE;
  CHECK(game_modes_kind(&variant,&options)==(_game_mode_infection|0x80),"Infection, Hardcore");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_slayer,game_modes_kind(&variant,&options),FALSE),
   L"HARDCORE INFECTION"),"in full");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_slayer,game_modes_kind(&variant,&options),TRUE),L"HC INFECTION"),
   "abbreviated");
  options.mode=_game_mode_gun_game;
  CHECK(game_modes_kind(&variant,&options)==0x80,"a mode the teams do not allow is none");
  variant.game_engine_index=game_engine_ctf;options.mode=_game_mode_none;
  CHECK(!wcscmp(game_modes_kind_name(game_engine_ctf,game_modes_kind(&variant,&options),TRUE),L"HC CTF"),"HC CTF");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_slayer,_game_mode_swat,TRUE),L"SWAT"),"SWAT");
  variant.game_engine_index=game_engine_king;variant.universal_variant.teams=FALSE;
  options.mode=_game_mode_headhunter;options.hardcore=FALSE;
  CHECK(game_modes_kind(&variant,&options)==_game_mode_headhunter,"Headhunter");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_king,game_modes_kind(&variant,&options),FALSE),L"HEADHUNTER"),
   "Headhunter's name");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_king,_game_mode_headhunter|0x80,TRUE),L"HC HEADHUNTER"),
   "Hardcore Headhunter");
 } else CASE("kind_untrusted") {
  CHECK(game_modes_kind_name(game_engine_ctf,_game_mode_swat,TRUE)==NULL,"a mode of CTF is none");
  CHECK(!wcscmp(game_modes_kind_name(game_engine_oddball,_game_mode_infection|0x80,TRUE),L"HC ODDBALL"),
   "Hardcore kept, the mode not");
  CHECK(game_modes_kind_name(game_engine_slayer,0x7F,TRUE)==NULL,"a mode this build does not know");
  CHECK(game_modes_kind_name(game_engine_slayer,_game_mode_headhunter,TRUE)==NULL,"Headhunter of Slayer is none");
  CHECK(game_modes_kind_name(game_engine_king,_game_mode_infection,TRUE)==NULL,"Infection of King is none");
  CHECK(game_modes_kind_name(game_engine_none,0x80,TRUE)==NULL,"no engine (co-op)");
  CHECK(game_modes_kind_name(99,0x80,TRUE)==NULL,"an engine this build does not know");
 } else return 2;
 return 0;
}
