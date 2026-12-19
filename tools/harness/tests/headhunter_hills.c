/*
HEADHUNTER_HILLS.C (test)

King of the Hill's hill in Headhunter (ChupathingyCE's
source/game/game_engine_king.c and port/linux/game/headhunter.c): the real
king_calculate_hill_state, whose announcer says "hill controlled" after a
player holds the hill and "hill contested" when another steps in, says
neither in Headhunter, where the hill takes skulls and its time scores
nothing; the real king_engine_update moves the hill when its time is up and
tells Headhunter only when it went to another hill; the real
headhunter_hills_moved says "Destination moved!" in the chat, a host's
Headhunter alone. test_headhunter_hills.py takes the code (world.inc,
under_test.inc).
*/

#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TICKS_PER_SECOND 30
#define TICKS_PER_MINUTE (60*TICKS_PER_SECOND)
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 16
#define DATUM_INDEX_NEW(absolute, identifier) (((long)(identifier) << 16) | (absolute))

typedef struct { real x, y; } real_point2d;
struct player_datum { short team_index; };
struct data_iterator { long index; long datum_index; };

#include "world.inc"

enum { _game_mode_none, _game_mode_headhunter = 4 };

static struct player_datum players[2];
static long player_count;
static void *player_data = players;
static struct king_globals king_globals;
static boolean teams;
static short mode;
static boolean distributed_client;
static long sounds[64];
static int sound_count;
static char said[4][64];
static int said_count;
/* the hill after the one in play (a map of one hill: itself), and the goals'
markers set */
static long next_hill_id;
static int goals_set;
struct game_variant { struct { struct { boolean moving_hill; } king; } game_engine_variant; };
static struct game_variant variant = { { { TRUE } } };

static void data_iterator_new(struct data_iterator *iterator,void *data){(void)data;iterator->index=-1;}
static void *data_iterator_next(struct data_iterator *iterator)
{
 if(++iterator->index>=player_count)return NULL;
 iterator->datum_index=DATUM_INDEX_NEW(iterator->index,0x1234);
 return &players[iterator->index];
}
static boolean game_engine_has_teams(void){return teams;}
/* (headhunter.c's: King of the Hill with the gametype's mode Headhunter) */
static boolean headhunter_enabled(void){return mode==_game_mode_headhunter;}
static boolean network_game_distributed_client(void){return distributed_client;}
static void game_engine_play_multiplayer_sound(long sound){if(sound_count<64)sounds[sound_count++]=sound;}
/* (headhunter.c's line to everyone) */
static void headhunter_say(char const *text)
{if(said_count<4)snprintf(said[said_count++],sizeof(said[0]),"%s",text);}
static boolean game_engine_can_score(void){return TRUE;}
static struct game_variant const *game_engine_get_variant(void){return &variant;}
static long find_next_hill(long hill_id){(void)hill_id;return next_hill_id;}
static void find_hill(void){king_globals.hill_point_count=3;}
static void error(int level,char const *format,...){(void)level;(void)format;CHECK(0,"a hill not found");}
static void console_printf(boolean clear,char const *format,...){(void)clear;(void)format;}
static char const *headhunter_hill_nav_point(void){return "ball_blue";}
static void game_engine_set_goal_position(long goal_index,real_point3d const *position,real radius,char const *name,
 long a,long b,long c)
{(void)position;(void)radius;(void)a;(void)b;(void)c;
 CHECK(goal_index==0&&!strcmp(name,"ball_blue"),"goal %ld's marker %s",goal_index,name);goals_set++;}

#include "under_test.inc"

static void world(short game_mode,boolean team_game)
{
 memset(&king_globals,0,sizeof(king_globals));
 memset(players,0,sizeof(players));
 king_globals.hill_previous_controller=NONE;
 mode=game_mode;
 teams=team_game;
 distributed_client=FALSE;
 sound_count=0;
 said_count=0;
 goals_set=0;
}

static int sounds_of(long sound)
{
 int index,count=0;

 for(index=0;index<sound_count;index++)count+=sounds[index]==sound;
 return count;
}

/* a player on the hill for as long as "hill controlled" takes, then another
steps in (of the other team in a team game) */
static void hold_then_contest(void)
{
 int tick;

 player_count=2;
 players[1].team_index=1;
 king_globals.on_the_hill[0]=TRUE;
 for(tick=0;tick<=HILL_CONTROL_TIME+2;tick++)king_calculate_hill_state();
 king_globals.on_the_hill[1]=TRUE;
 king_calculate_hill_state();
}

/* the hill's last tick in play (no one on it), moving to next */
static void hill_time_up(long next)
{
 player_count=0;
 king_globals.hill_id=7;
 king_globals.hill_point_count=3;
 king_globals.hill_timer=1;
 next_hill_id=next;
 king_engine_update();
}

int main(int argc,char **argv)
{
 const char *case_name=argc>1?argv[1]:"";
 CASE("king_voice") {
  world(_game_mode_none,FALSE);
  hold_then_contest();
  CHECK(sounds_of(_multiplayer_sound_hill_controlled)==1,"King says hill controlled: %d",sounds_of(_multiplayer_sound_hill_controlled));
  CHECK(sounds_of(_multiplayer_sound_hill_contested)==1,"and hill contested");
  world(_game_mode_none,TRUE);
  hold_then_contest();
  CHECK(sounds_of(_multiplayer_sound_hill_controlled)==1&&sounds_of(_multiplayer_sound_hill_contested)==1,
   "so does Team King");
 } else CASE("headhunter_quiet") {
  world(_game_mode_headhunter,FALSE);
  hold_then_contest();
  CHECK(!sound_count,"Headhunter says neither: %d sounds",sound_count);
  CHECK(king_globals.hill_state==king_hill_contested,"and the hill's state goes on");
  world(_game_mode_headhunter,TRUE);
  hold_then_contest();
  CHECK(!sound_count,"nor Team Headhunter: %d sounds",sound_count);
  CHECK(king_globals.hill_state==king_hill_contested,"its state too");
 } else CASE("moved_elsewhere") {
  /* the hill moved to another: "Destination moved!" once, the hill's sound
  and its marker; a map of one hill moves it to itself: no line */
  world(_game_mode_headhunter,FALSE);
  hill_time_up(3);
  CHECK(king_globals.hill_id==3&&king_globals.hill_timer==HILL_MOVE_TIME,"hill %ld, timer %ld",
   king_globals.hill_id,king_globals.hill_timer);
  CHECK(said_count==1&&!strcmp(said[0],"Destination moved!"),"%d lines: %s",said_count,said[0]);
  CHECK(sounds_of(_multiplayer_sound_hill_move)==1&&goals_set==1,"%d hill move sounds, %d markers",
   sounds_of(_multiplayer_sound_hill_move),goals_set);
  world(_game_mode_headhunter,FALSE);
  hill_time_up(7);
  CHECK(!said_count,"the same hill kept: %s",said[0]);
  CHECK(sounds_of(_multiplayer_sound_hill_move)==1,"its sound still");
 } else CASE("moved") {
  world(_game_mode_headhunter,FALSE);
  headhunter_hills_moved();
  CHECK(said_count==1&&!strcmp(said[0],"Destination moved!"),"%d: %s",said_count,said[0]);
  world(_game_mode_none,FALSE);
  headhunter_hills_moved();
  CHECK(!said_count,"King's hills move with no line: %s",said[0]);
  world(_game_mode_headhunter,FALSE);
  distributed_client=TRUE;
  headhunter_hills_moved();
  CHECK(!said_count,"a client says nothing (the host does)");
 } else {
  fprintf(stderr,"unknown case %s\n",case_name);
  return 2;
 }
 return 0;
}
