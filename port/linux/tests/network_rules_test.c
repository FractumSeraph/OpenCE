/*
NETWORK_RULES_TEST.C

Tests of the rules of network versions 30 to 36 (port/linux/game/
network_rules.c): the bytes of the aim assist policy message and of a
player's input entry, the window of a datagram's stamp, what a client does
with the host's word on its player on an elevator, who rides one, the
policy's reach, and 33 to 36's settings record sizes, further gametype
options, shield effects message and static target reach, the layouts a
signed legacy table's facts extend (sizes, dropped kinds, the shield effects'
largest value, within the limits), and (port, this fork) the records a host
makes from its own of 35's layout, older and newer, and a client folds into
it. The expected values are those of the network's documented behavior.
tools/test_network_rules.py builds and runs them.
*/

#include "../game/network_rules.h"
#include "../include/delta.h"

#include <stdio.h>
#include <string.h>

static int failures;

/* (ChupathingyCE removed these two, d8bb8e3d2, which nothing in the game
called: their bodies here, over the functions that remain) */
static void network_rules_settings_fold_options(uint8_t *record, uint8_t *extended)
{
	network_rules_settings_fold(record, NETWORK_RULES_SETTINGS_EXTENDED_SIZE, NETWORK_RULES_OPTIONS_EXTENDED_SIZE,
		extended);
}

static unsigned network_rules_client_noted_version(unsigned joined, int hosting, unsigned at_least)
{
	return !hosting && joined == NETWORK_RULES_VERSION_UNKNOWN ? at_least : joined;
}

#define CHECK(condition) \
	do \
	{ \
		if (!(condition)) \
		{ \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			failures++; \
		} \
	} while (0)

static void test_aim_assist_message(void)
{
	uint8_t message[NETWORK_RULES_AIM_ASSIST_SIZE];
	static const uint8_t blocked[16] = { 0x08, 0x01, 90, 1, 0x04, 0x03, 0x02, 0x01, 0, 0, 0, 0,
		0x01, 0x00, 0x00, 0x00 };
	static const uint8_t allowed[16] = { 0x08, 0x01, 90, 1, 0x04, 0x03, 0x02, 0x01, 0, 0, 0, 0,
		0x00, 0x00, 0x00, 0x00 };
	uint8_t bad[16];
	int block = -1;

	/* sixteen bytes: the header word (size 16 in bits 4 to 15, the data type
	2 in bits 2 and 3), the kind 90, one entry, the sender's tick, the
	checkpoint epoch (network version 42; the sender's header fills it), then
	01 00 00 00 for blocked and 00 00 00 00 for allowed */
	CHECK(NETWORK_RULES_AIM_ASSIST_SIZE == 16 && NETWORK_RULES_AIM_ASSIST_KIND == 90);
	network_rules_aim_assist_write(message, 1, 0x01020304);
	CHECK(!memcmp(message, blocked, sizeof(message)));
	network_rules_aim_assist_write(message, 0, 0x01020304);
	CHECK(!memcmp(message, allowed, sizeof(message)));
	/* (a value other than 0 is 1) */
	network_rules_aim_assist_write(message, 7, 0x01020304);
	CHECK(!memcmp(message, blocked, sizeof(message)));

	/* a client takes what it wrote, from the stream, whatever the epoch */
	CHECK(network_rules_aim_assist_read(blocked, 16, 0, &block) && block == 1);
	CHECK(network_rules_aim_assist_read(allowed, 16, 0, &block) && block == 0);
	memcpy(bad, blocked, 16);
	bad[8] = 7;
	CHECK(network_rules_aim_assist_read(bad, 16, 0, &block) && block == 1);

	/* and drops, with the policy unchanged: a value of 2 */
	block = -1;
	memcpy(bad, allowed, 16);
	bad[12] = 2;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block) && block == -1);
	bad[12] = 0;
	bad[13] = 1;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	/* ... the reserved bits not 0 */
	memcpy(bad, allowed, 16);
	bad[14] = 1;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	memcpy(bad, allowed, 16);
	bad[15] = 0x80;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	/* ... a count of 0 or 2 */
	memcpy(bad, allowed, 16);
	bad[3] = 0;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	bad[3] = 2;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	/* ... a size of 15 or 17, by the bytes and by the header */
	CHECK(!network_rules_aim_assist_read(allowed, 15, 0, &block));
	{
		uint8_t longer[17];

		memcpy(longer, allowed, 16);
		longer[16] = 0;
		CHECK(!network_rules_aim_assist_read(longer, 17, 0, &block));
		longer[0] = 0x18;
		CHECK(!network_rules_aim_assist_read(longer, 17, 0, &block));
	}
	memcpy(bad, allowed, 16);
	bad[0] = 0xF8;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	/* ... a datagram (the unreliable kind) */
	CHECK(!network_rules_aim_assist_read(allowed, 16, 1, &block));
	/* ... another message type (packet 3, error 0) or kind */
	memcpy(bad, allowed, 16);
	bad[0] = 0x0C;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	bad[0] = 0x00;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	memcpy(bad, allowed, 16);
	bad[2] = 89;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	bad[2] = 91;
	CHECK(!network_rules_aim_assist_read(bad, 16, 0, &block));
	CHECK(block == -1);
}

/* network version 42's epoch: an older host's messages widened, ours narrowed
for it, a batch's messages each */
static void test_header_epoch(void)
{
	/* (a message of kind 5, 2 entries of 3 bytes, tick 0x01020304: 14 bytes
	in the older layout) */
	static const uint8_t old_single[14] = { 0xE8, 0x00, 5, 2, 4, 3, 2, 1, 'a', 'b', 'c', 'd', 'e', 'f' };
	static const uint8_t new_single[18] = { 0x28, 0x01, 5, 2, 4, 3, 2, 1, 0, 0, 0, 0, 'a', 'b', 'c', 'd', 'e', 'f' };
	/* (a batch of two: kind 6 with "xy", and kind 7 with none) */
	static const uint8_t old_batch[8 + 2 + 8 + 2 + 6] = { 0xA8, 0x01, 16, 0, 9, 0, 0, 0,
		8, 0, 6, 1, 1, 0, 0, 0, 'x', 'y',
		6, 0, 7, 1, 2, 0, 0, 0 };
	static const uint8_t new_batch[12 + 2 + 12 + 2 + 10] = { 0x68, 0x02, 16, 0, 9, 0, 0, 0, 0, 0, 0, 0,
		12, 0, 6, 1, 1, 0, 0, 0, 0, 0, 0, 0, 'x', 'y',
		10, 0, 7, 1, 2, 0, 0, 0, 0, 0, 0, 0 };
	uint8_t out[64];
	int size;

	CHECK(NETWORK_RULES_HEADER_SIZE == 12 && NETWORK_RULES_LEGACY_HEADER_SIZE == 8);
	size = network_rules_header_widen(old_single, sizeof(old_single), out, sizeof(out));
	CHECK(size == (int)sizeof(new_single) && !memcmp(out, new_single, sizeof(new_single)));
	size = network_rules_header_narrow(out, size);
	CHECK(size == (int)sizeof(old_single) && !memcmp(out, old_single, sizeof(old_single)));

	size = network_rules_header_widen(old_batch, sizeof(old_batch), out, sizeof(out));
	CHECK(size == (int)sizeof(new_batch) && !memcmp(out, new_batch, sizeof(new_batch)));
	size = network_rules_header_narrow(out, size);
	CHECK(size == (int)sizeof(old_batch) && !memcmp(out, old_batch, sizeof(old_batch)));

	/* (too little room, or a message shorter than a header: none) */
	CHECK(network_rules_header_widen(old_single, sizeof(old_single), out, 17) == 0);
	CHECK(network_rules_header_widen(old_single, 7, out, sizeof(out)) == 0);
	CHECK(network_rules_header_narrow(out, 11) == 0);
}

static void test_input_entry(void)
{
	uint8_t head[NETWORK_RULES_INPUT_HEAD_SIZE];
	static const uint8_t declined[12] = { 3, 7, 1, 0, 0x78, 0x56, 0x34, 0x12, 0xEF, 0xCD, 0xAB, 0x00 };
	int player, bsp, no_friendly_fire;
	int32_t tick, host_time;

	/* the entry is 52 bytes: these 12, the 32-byte action, four 16-bit
	buttons; byte 2 was padding */
	CHECK(NETWORK_RULES_INPUT_SIZE == 12 + 0x20 + 8 && NETWORK_RULES_INPUT_HEAD_SIZE == 12);
	memset(head, 0xAA, sizeof(head));
	network_rules_input_head_write(head, 3, 7, 1, 0x12345678, 0x00ABCDEF);
	CHECK(!memcmp(head, declined, sizeof(head)));
	/* a player who plays with friendly fire (or any game but co-op) is 0, and
	byte 3 is padding of 0 */
	network_rules_input_head_write(head, 3, 7, 0, 0x12345678, 0x00ABCDEF);
	CHECK(head[2] == 0 && head[3] == 0 && !memcmp(head + 4, declined + 4, 8));
	network_rules_input_head_read(declined, &player, &bsp, &no_friendly_fire, &tick, &host_time);
	CHECK(player == 3 && bsp == 7 && no_friendly_fire == 1 && tick == 0x12345678 && host_time == 0x00ABCDEF);
	network_rules_input_head_read(head, &player, &bsp, &no_friendly_fire, &tick, &host_time);
	CHECK(no_friendly_fire == 0);
	/* any value but 0 is declined, 2 and 255 too (older senders' padding was 0) */
	head[2] = 2;
	network_rules_input_head_read(head, &player, &bsp, &no_friendly_fire, &tick, &host_time);
	CHECK(no_friendly_fire == 1);
	head[2] = 255;
	network_rules_input_head_read(head, &player, &bsp, &no_friendly_fire, &tick, &host_time);
	CHECK(no_friendly_fire == 1);
	/* a negative tick (the host's none) survives */
	network_rules_input_head_write(head, 0, 0, 0, 5, -1);
	network_rules_input_head_read(head, &player, &bsp, &no_friendly_fire, &tick, &host_time);
	CHECK(tick == 5 && host_time == -1);
}

/* a hit report's stamp of the host's tick (network_damage.c,
REPORT_MAXIMUM_AGE_TICKS of 90 there) */
static void test_report_stamp(void)
{
	/* now, and up to the age before it, are taken; later, older or none not */
	CHECK(network_rules_report_stamp_taken(1000, 1000, 90));
	CHECK(network_rules_report_stamp_taken(1000, 910, 90));
	CHECK(!network_rules_report_stamp_taken(1000, 909, 90));
	CHECK(!network_rules_report_stamp_taken(1000, 1001, 90));
	CHECK(!network_rules_report_stamp_taken(1000, -1, 90));
	/* (the first ticks of a game, as before: a stamp before 0 within the age) */
	CHECK(network_rules_report_stamp_taken(10, 0, 90));
	CHECK(network_rules_report_stamp_taken(10, -5, 90));
	/* one long before the game began is refused (its age wrapped, it was
	taken) */
	CHECK(!network_rules_report_stamp_taken(1000, -2147483647 - 1, 90));
	CHECK(!network_rules_report_stamp_taken(1000, -2147482700, 90));
	CHECK(!network_rules_report_stamp_taken(2147483647, -2147483647 - 1, 90));
}

static void test_stamp_window(void)
{
	int32_t latest = -1;

	CHECK(NETWORK_RULES_TIME_WINDOW_TICKS == 15 * 30);
	/* none yet: taken, and recorded */
	CHECK(network_rules_stamp_window(&latest, 1000, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1000);
	/* 451 away either way is dropped; 450 is taken */
	CHECK(network_rules_stamp_window(&latest, 1451, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 0 && latest == 1000);
	CHECK(network_rules_stamp_window(&latest, 549, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 0 && latest == 1000);
	CHECK(network_rules_stamp_window(&latest, 550, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1000);
	/* (the latest moves forward only) */
	CHECK(network_rules_stamp_window(&latest, 1450, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1450);
	CHECK(network_rules_stamp_window(&latest, 1100, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1450);
	/* the same stamps over the stream are taken, and a far one moves the latest
	and says the kinds' memory is to be forgotten */
	latest = 1000;
	CHECK(network_rules_stamp_window(&latest, 1451, 1, NETWORK_RULES_TIME_WINDOW_TICKS) == 2 && latest == 1451);
	latest = 1000;
	CHECK(network_rules_stamp_window(&latest, 549, 1, NETWORK_RULES_TIME_WINDOW_TICKS) == 2 && latest == 549);
	latest = 1000;
	CHECK(network_rules_stamp_window(&latest, 1450, 1, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1450);
	latest = 1000;
	CHECK(network_rules_stamp_window(&latest, 550, 1, NETWORK_RULES_TIME_WINDOW_TICKS) == 1 && latest == 1000);
	/* no stamp, however far, overflows the distance */
	latest = 0x7FFFFFF0;
	CHECK(network_rules_stamp_window(&latest, -2, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 0 && latest == 0x7FFFFFF0);
	latest = -2147483647 - 1;
	CHECK(network_rules_stamp_window(&latest, 0x7FFFFFFF, 0, NETWORK_RULES_TIME_WINDOW_TICKS) == 0);
	CHECK(network_rules_stamp_window(&latest, 0x7FFFFFFF, 1, NETWORK_RULES_TIME_WINDOW_TICKS) == 2 && latest == 0x7FFFFFFF);
}

static float corrected(int32_t recorded, int32_t current, float x, float y, float z, int *applied)
{
	float error[3];

	error[0] = x;
	error[1] = y;
	error[2] = z;
	*applied = network_rules_elevator_correction(recorded, current, error);
	return error[2];
}

static void test_elevator_correction(void)
{
	int applied;
	float z;

	/* the same elevator: the height is discarded within 4.0 (and the error
	across within 1.25), and what is left is within 1.25: nothing is corrected */
	z = corrected(7, 7, 0.0f, 0.0f, 3.9f, &applied);
	CHECK(!applied && z == 0.0f);
	z = corrected(7, 7, 0.0f, 0.0f, 4.0f, &applied);
	CHECK(!applied && z == 0.0f);
	z = corrected(7, 7, 0.0f, 0.0f, -4.0f, &applied);
	CHECK(!applied && z == 0.0f);
	z = corrected(7, 7, 0.0f, 0.0f, 4.1f, &applied);
	CHECK(applied && z == 4.1f);
	z = corrected(7, 7, 0.0f, 0.0f, -4.1f, &applied);
	CHECK(applied && z == -4.1f);
	/* across beyond 1.25 keeps the height: corrected by the whole error */
	z = corrected(7, 7, 1.3f, 0.0f, 2.0f, &applied);
	CHECK(applied && z == 2.0f);
	z = corrected(7, 7, 1.3f, 0.0f, 0.0f, &applied);
	CHECK(applied);
	z = corrected(7, 7, 1.25f, 0.0f, 3.0f, &applied);
	CHECK(!applied && z == 0.0f);
	/* across and height together: the height dropped when the across is within
	1.25 (so nothing is left to correct), kept beyond it */
	z = corrected(7, 7, 0.8f, 0.8f, 3.5f, &applied);
	CHECK(!applied && z == 0.0f);
	z = corrected(7, 7, 1.0f, 1.0f, 3.5f, &applied);
	CHECK(applied && z == 3.5f);
	/* a different elevator, none recorded (a jump), or none now: the error is
	whole, within 1.25 ignored, beyond corrected */
	z = corrected(7, 8, 0.0f, 0.0f, 1.2f, &applied);
	CHECK(!applied && z == 1.2f);
	z = corrected(7, 8, 0.0f, 0.0f, 3.5f, &applied);
	CHECK(applied && z == 3.5f);
	z = corrected(-1, -1, 0.0f, 0.0f, 3.5f, &applied);
	CHECK(applied && z == 3.5f);
	z = corrected(-1, 7, 0.0f, 0.0f, 1.2f, &applied);
	CHECK(!applied && z == 1.2f);
	z = corrected(7, -1, 0.0f, 0.0f, 3.5f, &applied);
	CHECK(applied && z == 3.5f);
	/* an error not a number corrects nothing */
	z = corrected(-1, -1, 0.0f / 0.0f, 0.0f, 0.0f, &applied);
	CHECK(!applied);
	(void)z;
}

static void test_riding(void)
{
	/* contact: not airborne, and the counter just set (60): the elevator
	found under the biped this tick; no support surface needed, which a
	machine's floor never gives (ChupathingyCE's ffca29180) */
	CHECK(network_rules_floor_contact(0, 60));
	CHECK(!network_rules_floor_contact(1, 60));
	CHECK(!network_rules_floor_contact(0, 59));
	CHECK(!network_rules_floor_contact(0, 0));
	/* riding: a machine that moves, or that the unit stands on at rest; an
	elevator remembered alone (a jump off a stopped one) is not */
	CHECK(network_rules_riding_elevator(1, 1, 0));
	CHECK(network_rules_riding_elevator(1, 0, 1));
	CHECK(network_rules_riding_elevator(1, 1, 1));
	CHECK(!network_rules_riding_elevator(1, 0, 0));
	CHECK(!network_rules_riding_elevator(0, 1, 1));
	CHECK(!network_rules_riding_elevator(0, 0, 0));
}

static void test_aim_assist_policy(void)
{
	/* in effect only in a game, off the main menu's scene: the host's setting
	on a host; on a client what the host last said (blocked until it speaks);
	never in single player */
	CHECK(network_rules_aim_assist_blocks(1, 0, 1, 0, 1, 0));
	CHECK(!network_rules_aim_assist_blocks(1, 0, 1, 0, 0, 1));
	CHECK(network_rules_aim_assist_blocks(1, 0, 0, 1, 0, 1));
	CHECK(!network_rules_aim_assist_blocks(1, 0, 0, 1, 1, 0));
	CHECK(!network_rules_aim_assist_blocks(1, 1, 1, 0, 1, 1));
	CHECK(!network_rules_aim_assist_blocks(1, 1, 0, 1, 1, 1));
	CHECK(!network_rules_aim_assist_blocks(0, 0, 1, 0, 1, 1));
	CHECK(!network_rules_aim_assist_blocks(0, 0, 0, 1, 1, 1));
	CHECK(!network_rules_aim_assist_blocks(1, 0, 0, 0, 1, 1));
}

static void test_aim_device(void)
{
	/* no stick aiming ever: the mouse (a controller merely connected changes
	nothing once the mouse has aimed) */
	CHECK(network_rules_mouse_is_aim_device(0, 0, 0, 0));
	CHECK(network_rules_mouse_is_aim_device(500, 0, 0, 0));
	CHECK(network_rules_mouse_is_aim_device(500, 0, 0, 1));
	/* nothing aimed yet with a controller connected: the pad player keeps
	the stick's magnetism (#861) */
	CHECK(!network_rules_mouse_is_aim_device(0, 0, 0, 1));
	CHECK(!network_rules_mouse_is_aim_device(0, 500, 0, 1));
	CHECK(network_rules_mouse_is_aim_device(600, 500, 0, 1));
	/* the mouse after the stick, or at the same time, is; before it is not */
	CHECK(network_rules_mouse_is_aim_device(600, 500, 0, 0));
	CHECK(network_rules_mouse_is_aim_device(500, 500, 0, 0));
	CHECK(!network_rules_mouse_is_aim_device(400, 500, 0, 0));
	CHECK(!network_rules_mouse_is_aim_device(0, 500, 0, 0));
	/* touch at or after both is not the mouse; before either is */
	CHECK(!network_rules_mouse_is_aim_device(500, 400, 700, 0));
	CHECK(!network_rules_mouse_is_aim_device(500, 400, 500, 0));
	CHECK(network_rules_mouse_is_aim_device(500, 400, 450, 0));
	CHECK(!network_rules_mouse_is_aim_device(0, 0, 100, 0));
	CHECK(network_rules_mouse_is_aim_device(600, 500, 550, 0));
}

static void test_settings_size(void)
{
	static uint8_t record[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	uint8_t extended[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
	int index;

	/* 13,120 bytes (0x3340) from 11 to 34, 13,136 (0x3350) from 35 */
	CHECK(NETWORK_RULES_SETTINGS_SIZE == 0x3340 && NETWORK_RULES_SETTINGS_EXTENDED_SIZE == 0x3350);
	CHECK(network_rules_settings_size(11) == 0x3340);
	CHECK(network_rules_settings_size(32) == 0x3340);
	CHECK(network_rules_settings_size(34) == 0x3340);
	CHECK(network_rules_settings_size(35) == 0x3350);
	CHECK(network_rules_settings_size(36) == 0x3350);
	CHECK(network_rules_settings_size(NETWORK_RULES_VERSION_UNKNOWN) == 0);
	/* a known version's own size alone; one not known, either */
	CHECK(network_rules_settings_size_taken(34, 0x3340) && !network_rules_settings_size_taken(34, 0x3350));
	CHECK(network_rules_settings_size_taken(36, 0x3350) && !network_rules_settings_size_taken(36, 0x3340));
	CHECK(network_rules_settings_size_taken(NETWORK_RULES_VERSION_UNKNOWN, 0x3340));
	CHECK(network_rules_settings_size_taken(NETWORK_RULES_VERSION_UNKNOWN, 0x3350));
	CHECK(!network_rules_settings_size_taken(NETWORK_RULES_VERSION_UNKNOWN, 0x3348));
	/* the pieces' total size words of the test vectors: 50 33 and 40 33 */
	CHECK((network_rules_settings_size(35) & 0xFF) == 0x50 && (network_rules_settings_size(35) >> 8) == 0x33);
	CHECK((network_rules_settings_size(34) & 0xFF) == 0x40 && (network_rules_settings_size(34) >> 8) == 0x33);

	/* a 35 record: options at 0x3320 (0x2C bytes), local data at 0x334C;
	folded, the first 0x1C options stay, the local data is at 0x333C */
	for (index = 0; index < (int)sizeof(record); index++)
		record[index] = (uint8_t)(index * 7);
	network_rules_settings_fold_options(record, extended);
	for (index = 0; index < 0x333C; index++)
		CHECK(record[index] == (uint8_t)(index * 7));
	for (index = 0; index < 16; index++)
		CHECK(extended[index] == (uint8_t)((0x333C + index) * 7));
	for (index = 0; index < 4; index++)
		CHECK(record[0x333C + index] == (uint8_t)((0x334C + index) * 7));
	for (index = 0x3340; index < 0x3350; index++)
		CHECK(record[index] == 0);
}

static void test_extended_options(void)
{
	static const uint8_t defaults[16] = { 0x00, 0x00, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	uint8_t options[16];
	int hardcore;

	network_rules_extended_options_default(options);
	CHECK(memcmp(options, defaults, 16) == 0);
	/* the built-ins' bytes pass unchanged */
	options[0] = NETWORK_RULES_MODE_INFECTION;
	network_rules_extended_options_sanitize(options);
	CHECK(options[0] == 2 && memcmp(options + 1, defaults + 1, 15) == 0);

	/* the sanitize vectors */
	memcpy(options, defaults, 16);
	/* (a mode past the last: ChupathingyCE's Headhunter, 4, is one) */
	options[0] = NETWORK_RULES_NUMBER_OF_MODES; options[1] = 7; options[2] = 0; options[3] = 99; options[4] = 251; options[5] = 0;
	options[6] = 0; options[7] = 9; options[8] = 3; options[9] = 0; options[10] = 1; options[15] = 0xFF;
	network_rules_extended_options_sanitize(options);
	CHECK(options[0] == 0 && options[1] == 1 && options[2] == 1 && options[3] == 0x96 && options[4] == 0xC8 &&
		options[5] == 5 && options[6] == 0 && options[7] == 1 && options[8] == 0 && options[9] == 0 &&
		options[10] == 0 && options[15] == 0);
	memcpy(options, defaults, 16);
	options[0] = NETWORK_RULES_MODE_HEADHUNTER;
	network_rules_extended_options_sanitize(options);
	CHECK(options[0] == NETWORK_RULES_MODE_HEADHUNTER);
	memcpy(options, defaults, 16);
	options[2] = 17; options[3] = 201; options[5] = 31; options[6] = 31;
	network_rules_extended_options_sanitize(options);
	CHECK(options[2] == 1 && options[3] == 0x96 && options[5] == 5 && options[6] == 0x0A);
	/* the range ends are kept */
	options[2] = 16; options[3] = 200; options[4] = 100; options[5] = 30; options[6] = 30;
	network_rules_extended_options_sanitize(options);
	CHECK(options[2] == 16 && options[3] == 200 && options[4] == 100 && options[5] == 30 && options[6] == 30);

	/* which game type a variant plays */
	memcpy(options, defaults, 16);
	CHECK(network_rules_extended_options_mode(options, 1, 1, &hardcore) == NETWORK_RULES_MODE_NONE && !hardcore);
	options[0] = NETWORK_RULES_MODE_SWAT;
	CHECK(network_rules_extended_options_mode(options, 1, 0, &hardcore) == NETWORK_RULES_MODE_SWAT);
	CHECK(network_rules_extended_options_mode(options, 1, 1, &hardcore) == NETWORK_RULES_MODE_SWAT);
	CHECK(network_rules_extended_options_mode(options, 0, 1, &hardcore) == NETWORK_RULES_MODE_NONE);
	options[0] = NETWORK_RULES_MODE_INFECTION;
	CHECK(network_rules_extended_options_mode(options, 1, 1, &hardcore) == NETWORK_RULES_MODE_INFECTION);
	CHECK(network_rules_extended_options_mode(options, 1, 0, &hardcore) == NETWORK_RULES_MODE_NONE);
	options[0] = NETWORK_RULES_MODE_GUN_GAME;
	CHECK(network_rules_extended_options_mode(options, 1, 0, &hardcore) == NETWORK_RULES_MODE_GUN_GAME);
	CHECK(network_rules_extended_options_mode(options, 1, 1, &hardcore) == NETWORK_RULES_MODE_NONE);
	/* hardcore on any engine (a CTF variant: plain CTF, hardcore still) */
	options[1] = 1;
	CHECK(network_rules_extended_options_mode(options, 0, 1, &hardcore) == NETWORK_RULES_MODE_NONE && hardcore);
}

static void test_shield_effects_message(void)
{
	static const uint8_t vector[12] = { 0xC8, 0x00, 0x5B, 0x01, 0x04, 0x03, 0x02, 0x01, 0x05, 0x00, 0x00, 0x00 };
	uint8_t message[NETWORK_RULES_SHIELD_EFFECTS_SIZE];
	uint8_t bad[12];
	int effects = -1;

	CHECK(NETWORK_RULES_SHIELD_EFFECTS_SIZE == 12 && NETWORK_RULES_SHIELD_EFFECTS_KIND == 91);
	network_rules_shield_effects_write(message, 5, 0x01020304);
	CHECK(memcmp(message, vector, 12) == 0);
	CHECK(network_rules_shield_effects_read(vector, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects) && effects == 5);
	/* the rejects: a size of 11 or 13, effects 6, reserved 1, two entries,
	a datagram */
	effects = -1;
	CHECK(!network_rules_shield_effects_read(vector, 11, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects) && effects == -1);
	CHECK(!network_rules_shield_effects_read(vector, 13, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	CHECK(!network_rules_shield_effects_read(vector, 12, 1, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	memcpy(bad, vector, 12);
	bad[8] = 6;
	CHECK(network_rules_shield_effects_read(bad, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects) && effects == 6);
	bad[8] = 7;
	CHECK(!network_rules_shield_effects_read(bad, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	memcpy(bad, vector, 12);
	bad[10] = 1;
	CHECK(!network_rules_shield_effects_read(bad, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	memcpy(bad, vector, 12);
	bad[3] = 2;
	CHECK(!network_rules_shield_effects_read(bad, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	memcpy(bad, vector, 12);
	bad[2] = 90;
	CHECK(!network_rules_shield_effects_read(bad, 12, 0, NETWORK_RULES_SHIELD_EFFECTS_MAXIMUM, &effects));
	/* effects past the last are written as stock */
	network_rules_shield_effects_write(message, 9, 0);
	CHECK(message[8] == 0 && message[9] == 0);
	network_rules_shield_effects_write(message, 6, 0);
	CHECK(message[8] == 6 && message[9] == 0);
}

static void test_gametype_name(void)
{
	char text[25];

	/* a variant's own name, as it is (trimmed, printable) */
	network_rules_gametype_name("Ranked TS", 2, 1, -1, text, sizeof(text));
	CHECK(strcmp(text, "Ranked TS") == 0);
	network_rules_gametype_name("  SWAT ", 2, 0, -1, text, sizeof(text));
	CHECK(strcmp(text, "SWAT") == 0);
	network_rules_gametype_name("a\tb", 2, 0, -1, text, sizeof(text));
	CHECK(strcmp(text, "a?b") == 0);
	/* a built-in's (no name): its engine's, as the server browser names it */
	network_rules_gametype_name(NULL, 2, 0, -1, text, sizeof(text));
	CHECK(strcmp(text, "Slayer") == 0);
	network_rules_gametype_name("", 2, 1, -1, text, sizeof(text));
	CHECK(strcmp(text, "Team Slayer") == 0);
	network_rules_gametype_name("   ", 4, 1, -1, text, sizeof(text));
	CHECK(strcmp(text, "Team King") == 0);
	network_rules_gametype_name(NULL, 1, 1, -1, text, sizeof(text));
	CHECK(strcmp(text, "CTF") == 0);
	network_rules_gametype_name(NULL, 6, 1, -1, text, sizeof(text));
	CHECK(strcmp(text, "Team Bomb") == 0);
	network_rules_gametype_name(NULL, 6, 0, -1, text, sizeof(text));
	CHECK(strcmp(text, "Bomb") == 0);
	/* co-op: its name, or Co-op, and the difficulty */
	network_rules_gametype_name("Co-op", 0, 0, 3, text, sizeof(text));
	CHECK(strcmp(text, "Co-op Legendary") == 0);
	network_rules_gametype_name(NULL, 0, 0, 3, text, sizeof(text));
	CHECK(strcmp(text, "Co-op Legendary") == 0);
	network_rules_gametype_name("", 0, 0, 0, text, sizeof(text));
	CHECK(strcmp(text, "Co-op Easy") == 0);
	network_rules_gametype_name(NULL, 0, 0, 2, text, sizeof(text));
	CHECK(strcmp(text, "Co-op Heroic") == 0);
	/* (a difficulty counts only on engine 0) */
	network_rules_gametype_name(NULL, 2, 0, 3, text, sizeof(text));
	CHECK(strcmp(text, "Slayer") == 0);
	/* no known engine, no difficulty: none */
	network_rules_gametype_name(NULL, 0, 0, -1, text, sizeof(text));
	CHECK(text[0] == 0);
	network_rules_gametype_name(NULL, 9, 0, -1, text, sizeof(text));
	CHECK(text[0] == 0);
	/* cut to the size */
	network_rules_gametype_name(NULL, 2, 1, -1, text, 6);
	CHECK(strcmp(text, "Team ") == 0);
	network_rules_gametype_name("Capture the Flag Classic Long", 1, 1, -1, text, sizeof(text));
	CHECK(strlen(text) == sizeof(text) - 1);
}

static void test_engine_name(void)
{
	char text[16];

	network_rules_engine_name(1, 1, text, sizeof(text));
	CHECK(strcmp(text, "CTF") == 0);
	network_rules_engine_name(3, 0, text, sizeof(text));
	CHECK(strcmp(text, "Oddball") == 0);
	network_rules_engine_name(5, 1, text, sizeof(text));
	CHECK(strcmp(text, "Team Race") == 0);
	network_rules_engine_name(6, 1, text, sizeof(text));
	CHECK(strcmp(text, "Team Bomb") == 0);
	network_rules_engine_name(0, 1, text, sizeof(text));
	CHECK(text[0] == 0);
	network_rules_engine_name(7, 0, text, sizeof(text));
	CHECK(text[0] == 0);
}

static void test_listing_kind(void)
{
	/* a mode only on the Slayer engine (2) */
	CHECK(strcmp(network_rules_kind_name(0x83, 2, 0), "HARDCORE GUN GAME") == 0);
	CHECK(strcmp(network_rules_kind_name(0x83, 2, 1), "HC GUN GAME") == 0);
	CHECK(strcmp(network_rules_kind_name(0x01, 2, 0), "SWAT") == 0);
	CHECK(strcmp(network_rules_kind_name(0x02, 2, 0), "INFECTION") == 0);
	CHECK(strcmp(network_rules_kind_name(0x03, 2, 1), "GUN GAME") == 0);
	CHECK(strcmp(network_rules_kind_name(0x81, 2, 1), "HC SWAT") == 0);
	CHECK(strcmp(network_rules_kind_name(0x82, 2, 1), "HC INFECTION") == 0);
	/* any other engine: the mode counts as none, hardcore stays */
	CHECK(strcmp(network_rules_kind_name(0x83, 1, 0), "HARDCORE CTF") == 0);
	CHECK(strcmp(network_rules_kind_name(0x83, 1, 1), "HC CTF") == 0);
	CHECK(network_rules_kind_name(0x03, 1, 0) == NULL);
	CHECK(strcmp(network_rules_kind_name(0x80, 5, 0), "HARDCORE RACE") == 0);
	CHECK(strcmp(network_rules_kind_name(0x80, 4, 1), "HC KING") == 0);
	/* a mode it does not know is none; no name for an engine outside 1 to 5 */
	CHECK(network_rules_kind_name(0x05, 2, 0) == NULL);
	CHECK(strcmp(network_rules_kind_name(0x85, 2, 0), "HARDCORE SLAYER") == 0);
	CHECK(network_rules_kind_name(0x80, 0, 0) == NULL && network_rules_kind_name(0x80, 6, 0) == NULL);
	CHECK(network_rules_kind_name(0x00, 2, 0) == NULL);
}

/* the game modes layer's rules (docs/modes.md): the built-ins' bytes (spec
7.3), what a game needs, what this build plays, the kind byte, the host's
refusals (spec 3.2's table), the names */
static void test_game_modes(void)
{
	static const uint8_t swat[16] = { 0x01, 0x00, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	static const uint8_t infection[16] = { 0x02, 0x00, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	static const uint8_t gun_game[16] = { 0x03, 0x00, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	static const uint8_t hardcore[16] = { 0x00, 0x01, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	static const uint8_t plain[16] = { 0x00, 0x00, 0x01, 0x96, 0xC8, 0x05, 0x0A, 0x01, 0x00, 0x01 };
	uint8_t options[16];
	int hardcore_out = -1;

	/* the built-ins' bytes */
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_SWAT, 0, options);
	CHECK(!memcmp(options, swat, 16));
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_INFECTION, 0, options);
	CHECK(!memcmp(options, infection, 16));
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_GUN_GAME, 0, options);
	CHECK(!memcmp(options, gun_game, 16));
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_NONE, 1, options);
	CHECK(!memcmp(options, hardcore, 16));
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_NONE, 0, options);
	CHECK(!memcmp(options, plain, 16));
	/* (a hardcore of 7 is 1, a mode of 9 none) */
	network_rules_mode_options_builtin(9, 7, options);
	CHECK(!memcmp(options, hardcore, 16));

	/* what a game needs: the mode on the Slayer engine (2) alone, Infection
	with teams, Gun Game free for all; Hardcore on any engine but Bomb (6) */
	CHECK(network_rules_modes_needed(swat, 2, 1) == NETWORK_RULES_MODES_SWAT);
	CHECK(network_rules_modes_needed(swat, 2, 0) == NETWORK_RULES_MODES_SWAT);
	CHECK(network_rules_modes_needed(swat, 1, 1) == 0);
	CHECK(network_rules_modes_needed(infection, 2, 1) == NETWORK_RULES_MODES_INFECTION);
	CHECK(network_rules_modes_needed(infection, 2, 0) == 0);
	CHECK(network_rules_modes_needed(gun_game, 2, 0) == NETWORK_RULES_MODES_GUN_GAME);
	CHECK(network_rules_modes_needed(gun_game, 2, 1) == 0);
	CHECK(network_rules_modes_needed(hardcore, 1, 1) == NETWORK_RULES_MODES_HARDCORE);
	CHECK(network_rules_modes_needed(hardcore, 4, 1) == NETWORK_RULES_MODES_HARDCORE);
	CHECK(network_rules_modes_needed(hardcore, 6, 1) == 0);
	CHECK(network_rules_modes_needed(plain, 2, 1) == 0);
	memcpy(options, swat, 16);
	options[1] = 1;
	CHECK(network_rules_modes_needed(options, 2, 1) == (NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE));
	CHECK(network_rules_modes_mode(NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE, &hardcore_out) ==
		NETWORK_RULES_MODE_SWAT && hardcore_out == 1);
	CHECK(network_rules_modes_mode(NETWORK_RULES_MODES_HARDCORE, &hardcore_out) == NETWORK_RULES_MODE_NONE &&
		hardcore_out == 1);
	CHECK(network_rules_modes_mode(0, &hardcore_out) == NETWORK_RULES_MODE_NONE && hardcore_out == 0);

	/* what this build plays: all four where the rules are compiled in;
	nothing on a console */
#ifdef HALO_GAME_BROWSER
	CHECK(NETWORK_RULES_MODES_PLAYED == (NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_INFECTION |
		NETWORK_RULES_MODES_GUN_GAME | NETWORK_RULES_MODES_HARDCORE));
	CHECK(network_rules_modes_played(NETWORK_RULES_MODES_PLAYED, NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE));
	CHECK(network_rules_modes_unplayed(NETWORK_RULES_MODES_SWAT) == NULL);
	CHECK(network_rules_modes_unplayed(NETWORK_RULES_MODES_INFECTION | NETWORK_RULES_MODES_HARDCORE) == NULL);
	CHECK(network_rules_modes_played(NETWORK_RULES_MODES_PLAYED, NETWORK_RULES_MODES_INFECTION));
	CHECK(network_rules_modes_played(NETWORK_RULES_MODES_PLAYED, NETWORK_RULES_MODES_GUN_GAME));
#else
	CHECK(!network_rules_modes_played(NETWORK_RULES_MODES_PLAYED, NETWORK_RULES_MODES_INFECTION));
	CHECK(!strcmp(network_rules_modes_unplayed(NETWORK_RULES_MODES_GUN_GAME), "Gun Game"));
	CHECK(NETWORK_RULES_MODES_PLAYED == 0);
	CHECK(!strcmp(network_rules_modes_unplayed(NETWORK_RULES_MODES_SWAT), "SWAT"));
	CHECK(!strcmp(network_rules_modes_unplayed(NETWORK_RULES_MODES_HARDCORE), "Hardcore"));
#endif
	CHECK(network_rules_modes_played(NETWORK_RULES_MODES_PLAYED, 0));
	CHECK(!network_rules_modes_played(0, NETWORK_RULES_MODES_SWAT));
	CHECK(!strcmp(network_rules_modes_name(NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE), "SWAT"));
	CHECK(!strcmp(network_rules_modes_name(NETWORK_RULES_MODES_HARDCORE), "Hardcore"));
	CHECK(!strcmp(network_rules_modes_name(0), ""));

	/* a host of this build sends no mode it does not play */
	memcpy(options, infection, 16);
	network_rules_mode_options_host(options);
#ifdef HALO_GAME_BROWSER
	CHECK(!memcmp(options, infection, 16));
#else
	CHECK(options[0] == 0 && !memcmp(options + 1, infection + 1, 15));
#endif
	memcpy(options, swat, 16);
	options[1] = 7;
	options[15] = 0xFF;
	network_rules_mode_options_host(options);
#ifdef HALO_GAME_BROWSER
	CHECK(options[0] == 1 && options[1] == 1 && options[15] == 0);
#else
	/* (a console host sends neither: it has not got their rules) */
	CHECK(options[0] == 0 && options[1] == 0 && options[15] == 0);
#endif

	/* the kind byte (37) and what a listed game of a kind needs */
	CHECK(network_rules_kind_byte(NETWORK_RULES_MODE_SWAT, 1) == 0x81);
	CHECK(network_rules_kind_byte(NETWORK_RULES_MODE_GUN_GAME, 0) == 0x03);
	CHECK(network_rules_kind_byte(NETWORK_RULES_MODE_NONE, 1) == 0x80);
	CHECK(network_rules_kind_byte(9, 0) == 0x00);
	CHECK(network_rules_kind_needed(0x81, 2) == (NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE));
	CHECK(network_rules_kind_needed(0x81, 1) == NETWORK_RULES_MODES_HARDCORE);
	CHECK(network_rules_kind_needed(0x02, 2) == NETWORK_RULES_MODES_INFECTION);
	CHECK(network_rules_kind_needed(0x03, 2) == NETWORK_RULES_MODES_GUN_GAME);
	CHECK(network_rules_kind_needed(0x80, 6) == 0);
	CHECK(network_rules_kind_needed(0x00, 2) == 0);

	/* the host's refusals, spec 3.2's table: a Delta machine with the mode
	plays, one without is refused for its build; a machine without Delta
	plays on a host announcing 35 or later and is refused for its version
	before; a game that needs nothing plays with everyone */
	CHECK(network_rules_mode_refusal(0, 0, 0, 0, 32) == NETWORK_RULES_MODE_PLAYS);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 1, 1, NETWORK_RULES_MODES_SWAT, 32) ==
		NETWORK_RULES_MODE_PLAYS);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 1, 1, NETWORK_RULES_MODES_SWAT, 44) ==
		NETWORK_RULES_MODE_PLAYS);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 1, 1, NETWORK_RULES_MODES_HARDCORE, 44) ==
		NETWORK_RULES_MODE_REFUSE_BUILD);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 1, 0, 0, 44) == NETWORK_RULES_MODE_REFUSE_BUILD);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 0, 0, 0, 35) == NETWORK_RULES_MODE_PLAYS);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 0, 0, 0, 44) == NETWORK_RULES_MODE_PLAYS);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_SWAT, 0, 0, 0, 34) == NETWORK_RULES_MODE_REFUSE_VERSION);
	CHECK(network_rules_mode_refusal(NETWORK_RULES_MODES_HARDCORE, 0, 0, 0, 32) == NETWORK_RULES_MODE_REFUSE_VERSION);
}

/* the host's 35+ record carries its mode bytes in front of the local data
(golden bytes: a SWAT record of 13,136 has 01 at 0x333C and the older
record's last 4 bytes at 0x334C) */
static void test_mode_record(void)
{
	static uint8_t record[NETWORK_RULES_SETTINGS_SIZE];
	uint8_t swat[16];
	uint8_t out[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	int index;

	for (index = 0; index < NETWORK_RULES_SETTINGS_SIZE; index++)
		record[index] = (uint8_t)(index * 7);
	network_rules_mode_options_builtin(NETWORK_RULES_MODE_SWAT, 1, swat);
	network_rules_settings_layout_copy(record, swat, NETWORK_RULES_OPTIONS_EXTENDED_SIZE, 0,
		NETWORK_RULES_SETTINGS_EXTENDED_SIZE, out);
	CHECK(!memcmp(out, record, 0x333C));
	CHECK(out[0x333C] == 0x01 && out[0x333D] == 0x01 && out[0x333E] == 0x01 && out[0x333F] == 0x96);
	CHECK(!memcmp(out + 0x333C, swat, 16));
	CHECK(!memcmp(out + 0x334C, record + 0x333C, 4));
	/* and read back as a client reads it: folded, the bytes sanitized */
	{
		uint8_t folded[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
		uint8_t extended[16];

		memcpy(folded, out, sizeof(folded));
		network_rules_settings_fold(folded, NETWORK_RULES_SETTINGS_EXTENDED_SIZE, NETWORK_RULES_OPTIONS_EXTENDED_SIZE,
			extended);
		network_rules_extended_options_sanitize(extended);
		CHECK(!memcmp(extended, swat, 16));
		CHECK(!memcmp(folded, record, NETWORK_RULES_SETTINGS_SIZE));
		CHECK(network_rules_modes_needed(extended, 2, 1) == (NETWORK_RULES_MODES_SWAT | NETWORK_RULES_MODES_HARDCORE));
	}
}

static void test_static_reach(void)
{
	float reach = network_rules_static_event_reach(1, 1.5f);

	/* an area effect of cutoff 1.5 reaches 3.5; a tripmine of radius 0.3
	at 0.5 is within its 3.8 */
	CHECK(reach == 3.5f);
	CHECK(network_rules_static_within(0.25f, 0.3f, reach));
	CHECK(network_rules_static_within(3.8f * 3.8f, 0.3f, reach));
	CHECK(!network_rules_static_within(3.9f * 3.9f, 0.3f, reach));
	/* not an area effect: 2.0 alone */
	CHECK(network_rules_static_event_reach(0, 1.5f) == 2.0f);
}

static void test_host_settings(void)
{
	static uint8_t record[NETWORK_RULES_SETTINGS_SIZE];
	static uint8_t wire[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	static uint8_t folded[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	uint8_t further[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
	uint8_t extended[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
	int index, offset;

	/* a host of 34 or older: the older record to everyone, at once */
	CHECK(network_rules_host_settings_size(32, 0, 1) == 0x3340);
	CHECK(network_rules_host_settings_size(34, 36, 0) == 0x3340);
	/* of 36: an OpenCE machine (no HELLO, none to wait for) the newer */
	CHECK(network_rules_host_settings_size(36, 0, 0) == 0x3350);
	/* ... one whose HELLO may still come is waited for */
	CHECK(network_rules_host_settings_size(36, 0, 1) == 0);
	/* ... a Delta build of 32 (0.8.0e's HELLO) the older, one of 36 the newer */
	CHECK(network_rules_host_settings_size(36, 32, 1) == 0x3340);
	CHECK(network_rules_host_settings_size(36, 36, 1) == 0x3350);
	CHECK(network_rules_host_settings_size(35, 36, 0) == 0x3350);
	/* a Delta build newer than the host's number: the host's */
	CHECK(network_rules_host_settings_size(36, 40, 0) == 0x3350);
	/* whether a HELLO could change the record: not for a host under 35, nor
	when every version a Delta machine may say takes the host's; a Delta build
	of 32 takes another */
	CHECK(!network_rules_host_hello_matters(34, 0));
	CHECK(!network_rules_host_hello_matters(39, 39) && !network_rules_host_hello_matters(39, 35));
	CHECK(!network_rules_host_hello_matters(35, 40));
	CHECK(network_rules_host_hello_matters(39, 32) && network_rules_host_hello_matters(39, 0));

	/* who reports a static target's own damage: OpenCE's from 34 do not */
	CHECK(network_rules_host_static_damage_reported(32, 0));
	CHECK(!network_rules_host_static_damage_reported(34, 0));
	CHECK(!network_rules_host_static_damage_reported(36, 0));
	/* ... Delta builds before 35 do, as do this build's of a host under 35
	(dealt once, by their report, or lost; never twice) */
	CHECK(network_rules_host_static_damage_reported(36, 32));
	CHECK(network_rules_host_static_damage_reported(32, 36));
	CHECK(network_rules_host_static_damage_reported(34, 36));
	CHECK(!network_rules_host_static_damage_reported(36, 36));

	/* the record of 35's layout made from the older, piece by piece (the
	pieces of 0xE00 of the test vectors: the last 0x950), folds back to it */
	for (index = 0; index < (int)sizeof(record); index++)
		record[index] = (uint8_t)(index * 13 + 5);
	network_rules_extended_options_default(further);
	for (offset = 0; offset < (int)sizeof(wire); offset += 0xE00)
	{
		int length = (int)sizeof(wire) - offset < 0xE00 ? (int)sizeof(wire) - offset : 0xE00;

		if (offset == 0x2A00)
			CHECK(length == 0x950);
		/* (ChupathingyCE removed network_rules_settings_extended_copy, d8bb8e3d2:
		the layout copy it wrapped, at 35's options size) */
		network_rules_settings_layout_copy(record, further, NETWORK_RULES_OPTIONS_EXTENDED_SIZE, offset, length,
			wire + offset);
	}
	/* the options' further bytes of a plain game, at 0x333C to 0x334B */
	CHECK(wire[0x333C] == 0x00 && wire[0x333D] == 0x00 && wire[0x333E] == 0x01 && wire[0x333F] == 0x96 &&
		wire[0x3340] == 0xC8 && wire[0x3341] == 0x05 && wire[0x3342] == 0x0A && wire[0x3343] == 0x01 &&
		wire[0x3344] == 0x00 && wire[0x3345] == 0x01);
	for (index = 0x3346; index < 0x334C; index++)
		CHECK(wire[index] == 0);
	/* the local data after them */
	for (index = 0; index < 4; index++)
		CHECK(wire[0x334C + index] == record[0x333C + index]);
	for (index = 0; index < (int)sizeof(folded); index++)
		folded[index] = wire[index];
	network_rules_settings_fold_options(folded, extended);
	for (index = 0; index < (int)sizeof(record); index++)
		CHECK(folded[index] == record[index]);
	for (index = 0; index < NETWORK_RULES_EXTENDED_OPTIONS_SIZE; index++)
		CHECK(extended[index] == further[index]);
	/* one piece across the further bytes' edges */
	network_rules_settings_layout_copy(record, further, NETWORK_RULES_OPTIONS_EXTENDED_SIZE, 0x3338, 0x18, folded);
	CHECK(folded[0] == record[0x3338] && folded[3] == record[0x333B] && folded[4] == further[0] &&
		folded[19] == further[15] && folded[20] == record[0x333C] && folded[23] == record[0x333F]);
}

/* port (this fork): a host whose own record is 35's layout (13,136 bytes)
sends a machine before 35 the older record narrowed from it */
static void test_host_settings_narrowed(void)
{
	static uint8_t record[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	static uint8_t wire[NETWORK_RULES_SETTINGS_SIZE];
	static uint8_t folded[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	static uint8_t widened[NETWORK_RULES_SETTINGS_EXTENDED_SIZE];
	uint8_t extended[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
	uint8_t piece[0x18];
	int index, offset;

	for (index = 0; index < (int)sizeof(record); index++)
		record[index] = (uint8_t)(index * 11 + 3);
	/* piece by piece, as the host sends it (0xE00 each, the last 0x940) */
	for (offset = 0; offset < (int)sizeof(wire); offset += 0xE00)
	{
		int length = (int)sizeof(wire) - offset < 0xE00 ? (int)sizeof(wire) - offset : 0xE00;

		if (offset == 0x2A00)
			CHECK(length == 0x940);
		network_rules_settings_legacy_copy(record, offset, length, wire + offset);
	}
	/* the bytes up to the further options as they were, then the local data */
	for (index = 0; index < 0x333C; index++)
		CHECK(wire[index] == record[index]);
	for (index = 0; index < 4; index++)
		CHECK(wire[0x333C + index] == record[0x334C + index]);
	/* the same bytes as a client's fold of the whole record leaves */
	for (index = 0; index < (int)sizeof(record); index++)
		folded[index] = record[index];
	network_rules_settings_fold_options(folded, extended);
	CHECK(memcmp(folded, wire, sizeof(wire)) == 0);
	for (index = 0; index < NETWORK_RULES_EXTENDED_OPTIONS_SIZE; index++)
		CHECK(extended[index] == record[0x333C + index]);
	/* and widened again with those options, the record whole */
	network_rules_settings_layout_copy(wire, extended, NETWORK_RULES_OPTIONS_EXTENDED_SIZE, 0, (int)sizeof(widened),
		widened);
	CHECK(memcmp(widened, record, sizeof(record)) == 0);
	/* one piece across the further options' edge */
	network_rules_settings_legacy_copy(record, 0x3330, 0x10, piece);
	CHECK(piece[0] == record[0x3330] && piece[11] == record[0x333B] && piece[12] == record[0x334C] &&
		piece[15] == record[0x334F]);

	/* who may play a game of OpenCE's game types: a machine of the newer
	record alone; any machine another game type */
	CHECK(network_rules_host_takes_game_type(NETWORK_RULES_SETTINGS_EXTENDED_SIZE, 1));
	CHECK(!network_rules_host_takes_game_type(NETWORK_RULES_SETTINGS_SIZE, 1));
	CHECK(network_rules_host_takes_game_type(NETWORK_RULES_SETTINGS_SIZE, 0));
	CHECK(network_rules_host_takes_game_type(NETWORK_RULES_SETTINGS_EXTENDED_SIZE, 0));
	/* (a machine of 0.8.0e, whose HELLO says 32, takes the older record from
	a host of 36; one of 36, and an OpenCE machine, the newer) */
	CHECK(!network_rules_host_takes_game_type(network_rules_host_settings_size(36, 32, 0), 1));
	CHECK(network_rules_host_takes_game_type(network_rules_host_settings_size(36, 36, 0), 1));
	CHECK(network_rules_host_takes_game_type(network_rules_host_settings_size(36, 0, 0), 1));
}

/* ---------- layouts */

static struct delta_layout_fact test_facts[DELTA_LAYOUT_FACTS];
static int test_fact_count;

static int test_source(struct delta_layout_fact *facts, int count)
{
	int used = test_fact_count < count ? test_fact_count : count;

	memcpy(facts, test_facts, sizeof(*facts) * (size_t)used);
	return used;
}

static struct delta_layout_fact *test_fact(unsigned version)
{
	struct delta_layout_fact *fact = &test_facts[test_fact_count++];

	memset(fact, 0, sizeof(*fact));
	fact->version = (unsigned short)version;
	return fact;
}

static void test_layouts_built_in(void)
{
	struct network_rules_layout layout;
	unsigned version, kind;

	CHECK(DELTA_LEGACY_NEWEST == 43);
	/* (today's: the record by version, 0 to 6 for message 91 from every
	host, 91 a kind a machine without it drops from 36; 42's MCC digests,
	join request version and kinds 96 to 106, 43's 107) */
	for (version = 11; version <= 45; version++)
	{
		network_rules_layout_built_in(version, &layout);
		CHECK(layout.version == version && layout.learned == 0 && layout.refused == 0);
		CHECK(layout.settings_size == (version >= 42 ? 0x3390 : version >= 35 ? 0x3350 : 0x3340));
		CHECK(layout.options_size == (version >= 35 ? 0x2C : 0x1C));
		CHECK(layout.shield_effects_maximum == 6);
		CHECK(network_rules_layout_drops(&layout, 91) == (version >= 36));
		CHECK(!network_rules_layout_drops(&layout, 92) && !network_rules_layout_drops(&layout, 0));
		/* (41's votes, which this build drops; 40's longer join request) */
		CHECK(network_rules_layout_drops(&layout, 78) == (version >= 41) &&
			network_rules_layout_drops(&layout, 79) == (version >= 41) &&
			network_rules_layout_drops(&layout, 94) == (version >= 41) &&
			network_rules_layout_drops(&layout, 95) == (version >= 41));
		for (kind = 96; kind <= 106; kind++)
			CHECK(network_rules_layout_drops(&layout, kind) == (version >= 42));
		CHECK(network_rules_layout_drops(&layout, 107) == (version >= 43));
		CHECK(!network_rules_layout_drops(&layout, 108));
		CHECK(layout.join_request_extra == (version >= 42 ? 236 : version >= 40 ? 234 : 0));
	}
	network_rules_layout_built_in(NETWORK_RULES_VERSION_UNKNOWN, &layout);
	CHECK(layout.settings_size == 0 && layout.options_size == 0 && layout.shield_effects_maximum == 6);
	/* (no source: the built-in facts; the newest is the build's) */
	network_rules_set_layout_source(NULL);
	network_rules_layout(44, &layout);
	CHECK(layout.settings_size == 0x3390 && layout.learned == 0);
	CHECK(network_rules_layout_newest() == 43);
	/* (the join request: 0x70 bytes to 39 and older, and to a host not
	known; 234 zero bytes more from 40, 236 from 42, and to a newer host
	than the build knows) */
	CHECK(network_rules_join_request_extra(39) == 0 && network_rules_join_request_extra(11) == 0);
	CHECK(network_rules_join_request_extra(40) == 234 && network_rules_join_request_extra(41) == 234);
	CHECK(network_rules_join_request_extra(42) == 236 && network_rules_join_request_extra(44) == 236);
	CHECK(network_rules_join_request_extra(NETWORK_RULES_VERSION_UNKNOWN) == 0);
	/* (this fork's request, 236 bytes past the 0x70: whole to a host of 42
	on and to one whose version is not known, the server's own player
	(fs.00253); cut to the 0x70 for 39, 2 short for 40) */
	CHECK(network_rules_join_request_tail_size(NETWORK_RULES_VERSION_UNKNOWN, 236) == 0);
	CHECK(network_rules_join_request_tail_size(43, 236) == 0 && network_rules_join_request_tail_size(42, 236) == 0);
	CHECK(network_rules_join_request_tail_size(39, 236) == -236 && network_rules_join_request_tail_size(40, 236) == -2);
	CHECK(network_rules_settings_options_size(36, 0x3350) == 0x2C && network_rules_settings_options_size(34, 0x3340) == 0x1C);
	CHECK(network_rules_settings_options_size(NETWORK_RULES_VERSION_UNKNOWN, 0x3350) == 0x2C);
	CHECK(network_rules_settings_options_size(NETWORK_RULES_VERSION_UNKNOWN, 0x3340) == 0x1C);
	CHECK(network_rules_settings_size_taken(NETWORK_RULES_VERSION_UNKNOWN, 0x3390));
	CHECK(network_rules_host_settings_options(32, 0) == 0x1C && network_rules_host_settings_options(36, 32) == 0x1C);
	CHECK(network_rules_host_settings_options(36, 0) == 0x2C && network_rules_host_settings_options(36, 38) == 0x2C);
}

static void test_layouts_from_the_table(void)
{
	struct network_rules_layout layout;
	struct delta_layout_fact *fact;

	test_fact_count = 0;
	/* (facts of the build's own versions are its rules': never taken) */
	fact = test_fact(35);
	fact->options_size = 0x30;
	fact->shield_effects_maximum = 9;
	fact = test_fact(36);
	fact->dropped[92 >> 3] |= 1 << (92 & 7);
	/* 44: four more option bytes, kinds 92 and 93 dropped, a seventh effect */
	fact = test_fact(44);
	fact->options_size = 0x30;
	fact->shield_effects_maximum = 7;
	fact->dropped[92 >> 3] |= 1 << (92 & 7);
	fact->dropped[93 >> 3] |= 1 << (93 & 7);
	/* 46: six bytes more after the local data */
	fact = test_fact(46);
	fact->settings_size = 0x3394 + 6;
	/* 46 also: the join request 300 zero bytes past 0x70 */
	fact->join_request_said = 1;
	fact->join_request_extra = 300;
	network_rules_set_layout_source(test_source);

	network_rules_layout(43, &layout);
	CHECK(layout.options_size == 0x2C && layout.settings_size == 0x3390 && layout.shield_effects_maximum == 6);
	CHECK(!network_rules_layout_drops(&layout, 92) && layout.learned == 0);
	network_rules_layout(44, &layout);
	CHECK(layout.options_size == 0x30 && layout.settings_size == 0x3394 && layout.shield_effects_maximum == 7);
	CHECK(network_rules_layout_drops(&layout, 92) && network_rules_layout_drops(&layout, 93) &&
		network_rules_layout_drops(&layout, 91) && !network_rules_layout_drops(&layout, 108));
	CHECK(layout.refused == 0);
	/* (a fact holds until the next) */
	network_rules_layout(45, &layout);
	CHECK(layout.options_size == 0x30 && layout.settings_size == 0x3394);
	network_rules_layout(46, &layout);
	CHECK(layout.options_size == 0x30 && layout.settings_size == 0x339A && layout.shield_effects_maximum == 7);
	network_rules_layout(63, &layout);
	CHECK(layout.settings_size == 0x339A);
	network_rules_layout(NETWORK_RULES_VERSION_UNKNOWN, &layout);
	CHECK(layout.settings_size == 0 && layout.learned == 0);
	CHECK(network_rules_layout_newest() == 46);
	CHECK(network_rules_join_request_extra(45) == 236 && network_rules_join_request_extra(46) == 300);
	CHECK(network_rules_join_request_extra(63) == 300 && network_rules_join_request_extra(41) == 234);
	CHECK(network_rules_join_request_extra(NETWORK_RULES_VERSION_UNKNOWN) == 0);

	/* what the client and the host make of them */
	CHECK(network_rules_settings_size(44) == 0x3394 && network_rules_settings_size(43) == 0x3390);
	CHECK(network_rules_settings_size_taken(44, 0x3394) && !network_rules_settings_size_taken(44, 0x3390));
	CHECK(!network_rules_settings_size_taken(NETWORK_RULES_VERSION_UNKNOWN, 0x3394));
	CHECK(network_rules_settings_options_size(44, 0x3394) == 0x30);
	CHECK(network_rules_settings_options_size(46, 0x339A) == 0x30);
	CHECK(network_rules_host_settings_size(44, 0, 0) == 0x3394 && network_rules_host_settings_options(44, 0) == 0x30);
	CHECK(network_rules_host_settings_size(44, 43, 0) == 0x3390 && network_rules_host_settings_options(44, 43) == 0x2C);
	CHECK(network_rules_host_settings_size(44, 46, 0) == 0x3394 && network_rules_host_settings_options(44, 46) == 0x30);
	CHECK(network_rules_host_settings_size(46, 32, 0) == 0x3340 && network_rules_host_settings_options(46, 32) == 0x1C);
	/* (a host of 44's layout: a HELLO of 43 takes the older one; of 45 on
	the same) */
	CHECK(network_rules_host_hello_matters(44, 43) && !network_rules_host_hello_matters(44, 44));
	CHECK(!network_rules_host_hello_matters(45, 44) && network_rules_host_hello_matters(46, 45));
	network_rules_set_layout_source(NULL);
}

static void test_layouts_hostile(void)
{
	struct network_rules_layout layout;
	struct delta_layout_fact *fact;

	/* sizes that shrink, past the limits, a lower largest effect, kind 0
	(versions past 43, the build's newest, whose record is 0x3390 bytes) */
	test_fact_count = 0;
	fact = test_fact(44);
	fact->options_size = 0x20;
	fact->settings_size = 0x3300;
	fact->shield_effects_maximum = 5;
	fact->dropped[0] = 0x01;
	fact = test_fact(45);
	fact->options_size = 0x2C + NETWORK_RULES_LAYOUT_GROWTH_MAXIMUM + 1;
	fact->shield_effects_maximum = NETWORK_RULES_SHIELD_EFFECTS_LIMIT + 1;
	fact = test_fact(46);
	fact->settings_size = NETWORK_RULES_SETTINGS_MAXIMUM + 1;
	fact = test_fact(47);
	fact->options_size = 0x2C + 40;
	fact->settings_size = 0x3390 + 40 + 2;
	fact = test_fact(48);
	/* (the options grow, the bytes after the local data would shrink) */
	fact->options_size = 0x2C + 44;
	fact->settings_size = 0x3390 + 42;
	fact = test_fact(49);
	fact->options_size = 0x2C + 64;
	network_rules_set_layout_source(test_source);

	network_rules_layout(44, &layout);
	CHECK(layout.options_size == 0x2C && layout.settings_size == 0x3390 && layout.shield_effects_maximum == 6);
	CHECK(layout.refused == 3 && !network_rules_layout_drops(&layout, 0));
	network_rules_layout(46, &layout);
	CHECK(layout.options_size == 0x2C && layout.settings_size == 0x3390 && layout.shield_effects_maximum == 6);
	CHECK(layout.refused == 6);
	network_rules_layout(47, &layout);
	CHECK(layout.options_size == 0x2C + 40 && layout.settings_size == 0x3390 + 42);
	network_rules_layout(48, &layout);
	CHECK(layout.options_size == 0x2C + 44 && layout.settings_size == 0x3390 + 46);
	/* (past the record's limit with the bytes kept after the local data) */
	network_rules_layout(49, &layout);
	CHECK(layout.options_size == 0x2C + 44 && layout.settings_size <= NETWORK_RULES_SETTINGS_MAXIMUM);
	CHECK(layout.settings_size >= NETWORK_RULES_SETTINGS_HEAD_SIZE + layout.options_size + 4);
	network_rules_set_layout_source(NULL);
	/* (the shield effects message never past its limit) */
	{
		uint8_t message[NETWORK_RULES_SHIELD_EFFECTS_SIZE];
		int effects = -1;

		network_rules_shield_effects_write(message, 0, 1);
		message[8] = 7;
		CHECK(!network_rules_shield_effects_read(message, 12, 0, 6, &effects));
		CHECK(network_rules_shield_effects_read(message, 12, 0, 7, &effects) && effects == 7);
		message[8] = 16;
		CHECK(!network_rules_shield_effects_read(message, 12, 0, 255, &effects));
		message[8] = 15;
		CHECK(network_rules_shield_effects_read(message, 12, 0, 255, &effects) && effects == 15);
	}
}

static void test_layouts_join_request(void)
{
	struct network_rules_layout layout;
	struct delta_layout_fact *fact;

	/* a table's join request length: none again (0), past the limit, of a
	fill this build does not write, and for a version the build knows */
	test_fact_count = 0;
	fact = test_fact(40);
	fact->join_request_said = 1;
	fact->join_request_extra = 10;
	fact = test_fact(44);
	fact->join_request_said = 1;
	fact->join_request_extra = 0;
	fact = test_fact(45);
	fact->join_request_said = 1;
	fact->join_request_extra = NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT + 1;
	fact = test_fact(46);
	fact->join_request_said = 1;
	fact->join_request_extra = 64;
	fact->join_request_fill = DELTA_LAYOUT_FILL_UNKNOWN;
	fact = test_fact(47);
	fact->join_request_said = 1;
	fact->join_request_extra = NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT;
	/* (a fact that does not say it leaves it as it was) */
	fact = test_fact(48);
	fact->shield_effects_maximum = 7;
	network_rules_set_layout_source(test_source);

	CHECK(network_rules_join_request_extra(40) == 234 && network_rules_join_request_extra(41) == 234);
	CHECK(network_rules_join_request_extra(43) == 236);
	CHECK(network_rules_join_request_extra(44) == 0);
	network_rules_layout(46, &layout);
	CHECK(layout.join_request_extra == 0 && layout.refused == 2);
	CHECK(network_rules_join_request_extra(47) == NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT);
	CHECK(network_rules_join_request_extra(48) == NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT);
	network_rules_set_layout_source(NULL);
	CHECK(network_rules_join_request_extra(48) == 236);
}

static void test_layout_record(void)
{
	/* a record of 0x30 bytes of options and 6 after the local data, made
	from the older and folded back */
	static uint8_t record[0x3340], wire[0x3354 + 6], folded[NETWORK_RULES_SETTINGS_MAXIMUM];
	uint8_t further[NETWORK_RULES_EXTENDED_OPTIONS_SIZE], extended[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
	int index, offset;

	for (index = 0; index < (int)sizeof(record); index++)
		record[index] = (uint8_t)(index * 7 + 3);
	for (index = 0; index < (int)sizeof(further); index++)
		further[index] = (uint8_t)(0xA0 + index);
	for (offset = 0; offset < (int)sizeof(wire); offset += 0xE00)
	{
		int length = (int)sizeof(wire) - offset < 0xE00 ? (int)sizeof(wire) - offset : 0xE00;

		network_rules_settings_layout_copy(record, further, 0x30, offset, length, wire + offset);
	}
	CHECK(memcmp(wire, record, 0x333C) == 0);
	CHECK(memcmp(wire + 0x333C, further, 16) == 0);
	for (index = 0x334C; index < 0x3350; index++)
		CHECK(wire[index] == 0);
	CHECK(memcmp(wire + 0x3350, record + 0x333C, 4) == 0);
	for (index = 0x3354; index < (int)sizeof(wire); index++)
		CHECK(wire[index] == 0);
	memset(folded, 0xEE, sizeof(folded));
	memcpy(folded, wire, sizeof(wire));
	network_rules_settings_fold(folded, (int)sizeof(wire), 0x30, extended);
	CHECK(memcmp(folded, record, sizeof(record)) == 0);
	CHECK(memcmp(extended, further, sizeof(extended)) == 0);
	for (index = (int)sizeof(record); index < (int)sizeof(wire); index++)
		CHECK(folded[index] == 0);
	CHECK(folded[sizeof(wire)] == 0xEE);
	/* (a fold that does not fit is not made) */
	memcpy(folded, wire, sizeof(wire));
	network_rules_settings_fold(folded, NETWORK_RULES_SETTINGS_MAXIMUM + 1, 0x30, extended);
	CHECK(memcmp(folded, wire, sizeof(wire)) == 0);
	network_rules_settings_fold(folded, 0x3340, 0x30, extended);
	CHECK(memcmp(folded, wire, sizeof(wire)) == 0);
	/* (the older layouts as before: 0x1C copies the record as it is) */
	network_rules_settings_layout_copy(record, further, 0x1C, 0x3300, 0x40, wire);
	CHECK(memcmp(wire, record + 0x3300, 0x40) == 0);
}

/* port (this fork): a host whose own record is 35's layout makes the record
of any layout from it (the older, its own, a table's newer), and a client
folds a newer one into it */
static void test_fork_layout_record(void)
{
	/* (42's: 35's layout and the MCC digests after it) */
	static uint8_t record[NETWORK_RULES_SETTINGS_MCC_SIZE];
	static uint8_t wire[NETWORK_RULES_SETTINGS_MAXIMUM], legacy[NETWORK_RULES_SETTINGS_SIZE];
	static uint8_t folded[NETWORK_RULES_SETTINGS_MAXIMUM + 1];
	struct delta_layout_fact *fact;
	int index, offset, size;

	for (index = 0; index < (int)sizeof(record); index++)
		record[index] = (uint8_t)(index * 13 + 5);
	/* 0x2C: the record itself; 0x1C: the older one, as legacy_copy makes it */
	network_rules_settings_record_copy(record, 0x2C, 0, (int)sizeof(record), wire);
	CHECK(memcmp(wire, record, sizeof(record)) == 0);
	network_rules_settings_record_copy(record, 0x1C, 0, (int)sizeof(legacy), wire);
	network_rules_settings_legacy_copy(record, 0, (int)sizeof(legacy), legacy);
	CHECK(memcmp(wire, legacy, sizeof(legacy)) == 0);
	CHECK(memcmp(wire, record, 0x333C) == 0 && memcmp(wire + 0x333C, record + 0x334C, 4) == 0);

	/* a table's 44 (past 43, the built-in newest): 0x30 bytes of options, the
	MCC digests and 6 more after the local data, piece by piece as the host
	sends it */
	test_fact_count = 0;
	fact = test_fact(44);
	fact->options_size = 0x30;
	fact->settings_size = 0x3394 + 6;
	network_rules_set_layout_source(test_source);
	size = network_rules_host_settings_size(44, 0, 0);
	CHECK(size == 0x339A && network_rules_host_settings_options(44, 0) == 0x30);
	/* (a Delta machine of 38, or 0.8.0e's 32, takes its own from a host of 44) */
	CHECK(network_rules_host_settings_size(44, 38, 0) == 0x3350 && network_rules_host_settings_options(44, 38) == 0x2C);
	CHECK(network_rules_host_settings_size(44, 32, 0) == 0x3340 && network_rules_host_settings_options(44, 32) == 0x1C);
	for (offset = 0; offset < size; offset += 0xE00)
	{
		int length = size - offset < 0xE00 ? size - offset : 0xE00;

		network_rules_settings_record_copy(record, 0x30, offset, length, wire + offset);
	}
	CHECK(memcmp(wire, record, 0x3320 + 0x2C) == 0);
	for (index = 0x334C; index < 0x3350; index++)
		CHECK(wire[index] == 0);
	CHECK(memcmp(wire + 0x3350, record + 0x334C, 4) == 0);
	/* (the MCC digests after the local data, as the record has them) */
	CHECK(memcmp(wire + 0x3354, record + 0x3350, NETWORK_RULES_MCC_DIGESTS_SIZE) == 0);
	for (index = 0x3394; index < size; index++)
		CHECK(wire[index] == 0);

	/* the client: the size its host's version says, folded back into 35's */
	CHECK(network_rules_settings_size_taken(44, (unsigned)size));
	CHECK(network_rules_settings_options_size(44, (unsigned)size) == 0x30);
	memset(folded, 0xEE, sizeof(folded));
	memcpy(folded, wire, (size_t)size);
	CHECK(network_rules_settings_fold_extended(folded, size, 0x30) == NETWORK_RULES_SETTINGS_EXTENDED_SIZE);
	CHECK(memcmp(folded, record, NETWORK_RULES_SETTINGS_EXTENDED_SIZE) == 0);
	for (index = NETWORK_RULES_SETTINGS_EXTENDED_SIZE; index < size; index++)
		CHECK(folded[index] == 0);
	CHECK(folded[size] == 0xEE);
	/* (35's own record folds to itself; one that does not fit is left) */
	memcpy(folded, record, NETWORK_RULES_SETTINGS_EXTENDED_SIZE);
	CHECK(network_rules_settings_fold_extended(folded, NETWORK_RULES_SETTINGS_EXTENDED_SIZE, 0x2C) ==
		NETWORK_RULES_SETTINGS_EXTENDED_SIZE);
	CHECK(memcmp(folded, record, NETWORK_RULES_SETTINGS_EXTENDED_SIZE) == 0);
	memcpy(folded, wire, (size_t)size);
	CHECK(network_rules_settings_fold_extended(folded, size, 0x1C) == 0);
	CHECK(network_rules_settings_fold_extended(folded, NETWORK_RULES_SETTINGS_MAXIMUM + 1, 0x30) == 0);
	CHECK(network_rules_settings_fold_extended(folded, 0x3350, 0x30) == 0);
	CHECK(memcmp(folded, wire, (size_t)size) == 0);
	/* (the largest a table may make: 64 bytes past 35's, all of them options) */
	memcpy(folded, wire, NETWORK_RULES_SETTINGS_MAXIMUM);
	for (index = 0; index < 4; index++)
		folded[0x3320 + 0x2C + 60 + index] = (uint8_t)(index + 1);
	CHECK(network_rules_settings_fold_extended(folded, NETWORK_RULES_SETTINGS_MAXIMUM, 0x2C + 60) ==
		NETWORK_RULES_SETTINGS_EXTENDED_SIZE);
	CHECK(memcmp(folded, record, 0x334C) == 0);
	for (index = 0; index < 4; index++)
		CHECK(folded[0x334C + index] == index + 1);
	for (index = NETWORK_RULES_SETTINGS_EXTENDED_SIZE; index < NETWORK_RULES_SETTINGS_MAXIMUM; index++)
		CHECK(folded[index] == 0);
	network_rules_set_layout_source(NULL);
}

/* (port, this fork: ChupathingyCE's tests of chupa-43a's facts, which its
41 game takes for 43, built in or from a table's row of 43. This fork's game
plays 42 on natively, OpenCE's way, with a 12-byte header: its layouts of
them have none of those facts, built in or from a table
(network_rules_layout_native), as test_layouts_43 checks. The facts' own
tests take them from a table's row of 44 as ChupathingyCE's builds learn them
(test_layout_learned: built in, then network_rules_layout_apply) and widen
the fork's own 12-byte header (NETWORK_RULES_HEADER_SIZE) by a layout's
further bytes) */
/* the facts ChupathingyCE says of OpenCE's network version 43 (docs/delta.md,
"Layouts"): the record 64 bytes longer, the join request's version word,
4 further header bytes with a checkpoint epoch and boundary (96), the unit
state's deck (bit 7, 28 bytes after the up) and scripted pose (bit 6, 30
bytes last), riders thrown from a vehicle on its side, and the MCC-only
kinds and 107 dropped */
static void test_fact_43(struct delta_layout_fact *fact)
{
	static const int dropped[] = { 97, 98, 99, 100, 103, 104, 105, 106, 107 };
	size_t index;

	fact->settings_size = 13200;
	fact->join_request_said = 1;
	fact->join_request_extra = 236;
	fact->join_request_version_said = 1;
	fact->join_request_version_at = 234;
	fact->header_extra = 4;
	fact->epoch_kind = 96;
	fact->unit_part_size[7] = 28;
	fact->unit_part_at[7] = DELTA_LAYOUT_PART_AFTER_UP;
	fact->unit_part_size[6] = 30;
	fact->unit_part_at[6] = DELTA_LAYOUT_PART_LAST;
	fact->rider_ejection_up = 200;
	for (index = 0; index < sizeof(dropped) / sizeof(dropped[0]); index++)
		fact->dropped[dropped[index] >> 3] |= (uint8_t)(1 << (dropped[index] & 7));
}

/* a version's layout as a ChupathingyCE build learns it from the test's
table: built in, then the facts applied (network_rules_layout leaves out
chupa-43a's from 42 on in this fork) */
static void test_layout_learned(unsigned version, struct network_rules_layout *layout)
{
	struct delta_layout_fact facts[DELTA_LAYOUT_FACTS];
	int count = test_source(facts, DELTA_LAYOUT_FACTS);

	network_rules_layout_built_in(version, layout);
	network_rules_layout_apply(layout, facts, count);
}

static void test_layouts_43(void)
{
	struct network_rules_layout layout;
	uint8_t tail[NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT];
	int index;

	/* (a table's row of 43: not taken, 43 is the fork's own) */
	test_fact_count = 0;
	test_fact_43(test_fact(43));
	network_rules_set_layout_source(test_source);
	network_rules_layout(43, &layout);
	CHECK(layout.refused == 0 && layout.settings_size == 13200 && layout.join_request_extra == 236);
	CHECK(layout.header_extra == 0 && layout.epoch_kind == 0 && layout.join_request_version_at == -1);
	CHECK(layout.unit_part_size[6] == 0 && layout.unit_part_size[7] == 0 && layout.rider_ejection_up == 0);
	CHECK(network_rules_join_request_tail(43, tail, sizeof(tail)) == 236 && tail[234] == 0 && tail[235] == 0);

	/* (the same facts in a row of 44: this fork's 44 is OpenCE's, 43's
	layout under a new number, which it plays natively too. The record and
	the join request's length are taken, chupa-43a's facts not: an OpenCE
	host of 44 sends the fork's own 12-byte header, and widening it by 4 more
	read every message off, its player never spawned) */
	test_fact_count = 0;
	test_fact_43(test_fact(44));
	network_rules_layout(44, &layout);
	CHECK(layout.refused == 0);
	CHECK(layout.settings_size == 0x3390 && layout.options_size == 0x2C);
	CHECK(layout.join_request_extra == 236 && layout.join_request_version_at == -1);
	CHECK(layout.header_extra == 0 && layout.epoch_kind == 0);
	CHECK(layout.unit_part_size[6] == 0 && layout.unit_part_size[7] == 0 && layout.rider_ejection_up == 0);
	CHECK(network_rules_rider_ejection_up(&layout) == 0.0f);
	/* (and what the fork's own 42 and 43 drop already, 96 to 107: OpenCE's
	MCC kinds and 107, none of them 41's) */
	for (index = 96; index <= 107; index++)
		CHECK(network_rules_layout_drops(&layout, (unsigned)index));
	CHECK(!network_rules_layout_drops(&layout, 92) && !network_rules_layout_drops(&layout, 108));
	/* (the settings: 4 pieces of 0xE00, the last 2,448 bytes) */
	CHECK(network_rules_settings_size(44) == 13200 && 13200 - 3 * 0xE00 == 2448);
	CHECK(network_rules_settings_size_taken(44, 13200) && !network_rules_settings_size_taken(44, 13136));
	CHECK(network_rules_host_settings_size(44, 0, 0) == 13200);
	/* (the join request: 236 bytes of zeros past 0x70, as 43's; the word is
	the fork's own field, OpenCE's way, and a host of 44 checks its own) */
	CHECK(network_rules_join_request_tail(44, tail, sizeof(tail)) == 236 && tail[234] == 0 && tail[235] == 0);
	CHECK(network_rules_join_request_tail(44, tail, 235) == -1);
	CHECK(network_rules_join_request_tail(41, tail, sizeof(tail)) == 234);
	CHECK(network_rules_join_request_tail(NETWORK_RULES_VERSION_UNKNOWN, tail, sizeof(tail)) == 0);
	CHECK(!network_rules_join_request_refused(44, tail, 236) && !network_rules_join_request_refused(44, NULL, 0));
	CHECK(!network_rules_join_request_refused(43, tail, 236) && !network_rules_join_request_refused(43, NULL, 0));
	CHECK(!network_rules_join_request_refused(41, tail, 236) && !network_rules_join_request_refused(41, tail, 234));
	CHECK(!network_rules_join_request_refused(41, NULL, 0));
	CHECK(!network_rules_join_request_refused(NETWORK_RULES_VERSION_UNKNOWN, tail, 236));
	/* (a later version's row too: the fork plays OpenCE's newest natively) */
	test_fact_43(test_fact(45));
	network_rules_layout(45, &layout);
	CHECK(layout.header_extra == 0 && layout.epoch_kind == 0 && layout.join_request_version_at == -1);
	CHECK(layout.unit_part_size[6] == 0 && layout.unit_part_size[7] == 0 && layout.rider_ejection_up == 0);
	/* (the facts as ChupathingyCE's builds learn them from that row) */
	test_layout_learned(44, &layout);
	CHECK(layout.refused == 0);
	CHECK(layout.join_request_extra == 236 && layout.join_request_version_at == 234);
	CHECK(layout.header_extra == 4 && layout.epoch_kind == 96);
	CHECK(layout.unit_part_size[7] == 28 && layout.unit_part_at[7] == DELTA_LAYOUT_PART_AFTER_UP);
	CHECK(layout.unit_part_size[6] == 30 && layout.unit_part_at[6] == DELTA_LAYOUT_PART_LAST);
	CHECK(network_rules_rider_ejection_up(&layout) > 0.1999f && network_rules_rider_ejection_up(&layout) < 0.2001f);

	/* (41: none of them) */
	network_rules_layout(41, &layout);
	CHECK(layout.header_extra == 0 && layout.epoch_kind == 0 && layout.join_request_version_at == -1);
	CHECK(layout.unit_part_size[6] == 0 && layout.unit_part_size[7] == 0 && layout.rider_ejection_up == 0);
	CHECK(network_rules_rider_ejection_up(&layout) == 0.0f);
	/* (built in, without any table: 43 has none either) */
	network_rules_set_layout_source(NULL);
	network_rules_layout(43, &layout);
	CHECK(layout.refused == 0 && layout.learned == 0 && layout.settings_size == 0x3390);
	CHECK(layout.header_extra == 0 && layout.epoch_kind == 0 && layout.join_request_version_at == -1);
}

static void test_layouts_43_hostile(void)
{
	struct network_rules_layout layout;
	struct delta_layout_fact *fact;

	/* facts past 44's (its epoch, word, parts): a boundary kind this build
	knows, a built-in part's bit, a part too long, one of no place, the
	header too long or shorter than the epoch, the version word past the
	request's end, the ejection past its limit */
	test_fact_count = 0;
	test_fact_43(test_fact(44));
	fact = test_fact(45);
	fact->epoch_kind = 91;
	fact->unit_part_size[2] = 4;
	fact->unit_part_at[2] = DELTA_LAYOUT_PART_LAST;
	fact->unit_part_size[7] = NETWORK_RULES_UNIT_PART_LIMIT + 1;
	fact->unit_part_at[7] = DELTA_LAYOUT_PART_LAST;
	fact->unit_part_size[6] = 4;
	fact->unit_part_at[6] = 3;
	fact = test_fact(46);
	fact->header_extra = NETWORK_RULES_HEADER_EXTRA_LIMIT + 1;
	fact->join_request_version_said = 1;
	fact->join_request_version_at = 235;
	fact->rider_ejection_up = NETWORK_RULES_RIDER_EJECTION_LIMIT + 1;
	fact = test_fact(47);
	fact->header_extra = 2;
	network_rules_set_layout_source(test_source);
	test_layout_learned(45, &layout);
	CHECK(layout.refused == 4 && layout.epoch_kind == 96 && layout.unit_part_size[2] == 0 &&
		layout.unit_part_size[7] == 28 && layout.unit_part_size[6] == 30 && layout.unit_part_at[6] == DELTA_LAYOUT_PART_LAST);
	test_layout_learned(47, &layout);
	CHECK(layout.refused == 8 && layout.header_extra == 4 && layout.join_request_version_at == 234 &&
		layout.rider_ejection_up == 200);
	/* 48: the header longer, a new kind for the boundary, the word moved */
	fact = test_fact(48);
	fact->header_extra = 8;
	fact->epoch_kind = 120;
	fact->join_request_version_said = 1;
	fact->join_request_version_at = 0;
	test_layout_learned(48, &layout);
	CHECK(layout.header_extra == 8 && layout.epoch_kind == 120 && layout.join_request_version_at == 0);
	/* 49: the request shorter, the word gone with it only if past it */
	fact = test_fact(49);
	fact->join_request_said = 1;
	fact->join_request_extra = 100;
	test_layout_learned(49, &layout);
	CHECK(layout.join_request_extra == 100 && layout.join_request_version_at == 0);
	network_rules_set_layout_source(NULL);
}

/* a message header word as the transport gives it (this machine's order):
the size in bits 4 to 15, the data type (2) in bits 2 and 3 */
static void test_header_word(uint8_t *message, int size)
{
	uint16_t word = (uint16_t)((size << 4) | (2 << 2));

	memcpy(message, &word, sizeof(word));
}

static int test_header_size(uint8_t const *message)
{
	uint16_t word;

	memcpy(&word, message, sizeof(word));
	return word >> 4;
}

/* a layout's 4 further header bytes past the fork's own 12 (H): its epoch
first, put in after the header and taken out again, a batch's messages
each */
static void test_header_extension(void)
{
	enum { H = NETWORK_RULES_HEADER_SIZE };
	/* (kind 91, one entry, the time, the fork's own epoch 5, a 4-byte entry) */
	uint8_t message[H + 4], wide[64], narrow[64], batch[64], batch_wide[96];
	uint32_t epoch = 0;
	int size, at, second;

	memset(message, 0, sizeof(message));
	message[2] = 91;
	message[3] = 1;
	message[4] = 0x04;
	message[7] = 0x01;
	message[8] = 5;
	message[H] = 3;
	test_header_word(message, H + 4);
	size = network_rules_header_expand(message, H + 4, wide, sizeof(wide), 4, 1, 0xA1B2C3D4u);
	CHECK(size == H + 8 && test_header_size(wide) == H + 8);
	CHECK(wide[2] == 91 && wide[3] == 1 && wide[4] == 0x04 && wide[7] == 0x01 && wide[8] == 5);
	CHECK(wide[H] == 0xD4 && wide[H + 1] == 0xC3 && wide[H + 2] == 0xB2 && wide[H + 3] == 0xA1);
	CHECK(wide[H + 4] == 3 && wide[H + 5] == 0 && wide[H + 6] == 0 && wide[H + 7] == 0);
	CHECK(network_rules_header_strip(wide, H + 8, narrow, 4, 1, 0, 0, &epoch) == H + 4 && epoch == 0xA1B2C3D4u);
	CHECK(test_header_size(narrow) == H + 4 && !memcmp(narrow + 2, message + 2, H + 2));
	/* (no room, too short, an epoch without its bytes) */
	CHECK(network_rules_header_expand(message, H + 4, wide, H + 7, 4, 1, 1) == 0);
	CHECK(network_rules_header_expand(message, H - 1, wide, sizeof(wide), 4, 1, 1) == 0);
	CHECK(network_rules_header_expand(message, H + 4, wide, sizeof(wide), 2, 1, 1) == 0);
	CHECK(network_rules_header_strip(wide, H + 3, narrow, 4, 1, 0, 0, &epoch) == 0);
	/* (the message 96 boundary: the header alone, no entries) */
	{
		uint8_t boundary[H];

		memset(boundary, 0, sizeof(boundary));
		boundary[2] = 96;
		boundary[4] = 0x10;
		test_header_word(boundary, H);
		CHECK(network_rules_header_expand(boundary, H, wide, sizeof(wide), 4, 1, 7) == H + 4);
		CHECK(wide[2] == 96 && wide[3] == 0 && wide[H] == 7 && test_header_size(wide) == H + 4);
		CHECK(network_rules_header_strip(wide, H + 4, narrow, 4, 1, 0, 0, &epoch) == H && epoch == 7);
		CHECK(network_rules_boundary_taken(H, 0, 1, 0, epoch, 0));
		CHECK(network_rules_boundary_taken(H, 0, 1, 0, 8, 7) && !network_rules_boundary_taken(H, 0, 1, 0, 7, 7));
		CHECK(!network_rules_boundary_taken(H, 0, 0, 0, 8, 7) && !network_rules_boundary_taken(H, 0, 1, 1, 8, 7));
		CHECK(!network_rules_boundary_taken(H, 1, 1, 0, 8, 7) && !network_rules_boundary_taken(H + 4, 0, 1, 0, 8, 7));
		CHECK(!network_rules_boundary_taken(H, 0, 1, 0, 0, 0));
	}
	/* (epochs: past 0 on rollover, newer by the signed difference) */
	CHECK(network_rules_epoch_next(0) == 1 && network_rules_epoch_next(0xFFFFFFFFu) == 1);
	CHECK(network_rules_epoch_newer(1, 0xFFFFFFFFu) && !network_rules_epoch_newer(0xFFFFFFFFu, 1));
	CHECK(network_rules_epoch_newer(5, 0) && !network_rules_epoch_newer(5, 5));

	/* a batch: its header, then two messages (a size word, the header's
	H - 2 bytes past the message header, entries) */
	memset(batch, 0, sizeof(batch));
	batch[2] = NETWORK_RULES_BATCH_KIND;
	batch[4] = 0x11;
	at = H;
	batch[at] = H - 2 + 3; /* kind 2, one entry of 3 bytes */
	batch[at + 2] = 2;
	batch[at + 3] = 1;
	batch[at + 4] = 0x22;
	batch[at + H] = 0xA;
	batch[at + H + 1] = 0xB;
	batch[at + H + 2] = 0xC;
	at += 2 + H - 2 + 3;
	second = at;
	batch[at] = H - 2 + 4; /* kind 13, 4 bytes */
	batch[at + 2] = 13;
	batch[at + 3] = 1;
	batch[at + H] = 0xD;
	batch[at + H + 3] = 0xE;
	at += 2 + H - 2 + 4;
	test_header_word(batch, at);
	size = network_rules_header_expand(batch, at, batch_wide, sizeof(batch_wide), 4, 1, 9);
	CHECK(size == at + 12 && test_header_size(batch_wide) == size);
	CHECK(batch_wide[2] == NETWORK_RULES_BATCH_KIND && batch_wide[H] == 9);
	/* (the first message, at H + 4: its size, kind, its epoch, then its entry) */
	CHECK(batch_wide[H + 4] == H - 2 + 3 + 4 && batch_wide[H + 5] == 0 && batch_wide[H + 6] == 2 &&
		batch_wide[H + 8] == 0x22);
	CHECK(batch_wide[H + 4 + H] == 9 && batch_wide[H + 4 + H + 4] == 0xA && batch_wide[H + 4 + H + 6] == 0xC);
	/* (the second, at 2H + 11) */
	CHECK(batch_wide[2 * H + 11] == H - 2 + 4 + 4 && batch_wide[2 * H + 13] == 13 &&
		batch_wide[2 * H + 11 + H] == 9 && batch_wide[2 * H + 11 + H + 4] == 0xD &&
		batch_wide[2 * H + 11 + H + 7] == 0xE);
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 0, &epoch) == at && epoch == 9);
	CHECK(!memcmp(narrow, batch, (size_t)at));
	/* (a message of another epoch left out, but the kind kept) */
	batch_wide[2 * H + 11 + H] = 8;
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 0, &epoch) == second);
	CHECK(!memcmp(narrow + 2, batch + 2, (size_t)second - 2));
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 13, &epoch) == at);
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 7, 0, &epoch) == H);
	/* (a size word past the end, one shorter than the header: read to it,
	the message before it kept) */
	batch_wide[2 * H + 11 + H] = 9;
	batch_wide[2 * H + 11] = 200;
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 0, &epoch) == second);
	batch_wide[2 * H + 11] = H - 2 + 4 - 1;
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 0, &epoch) == second);
	CHECK(!memcmp(narrow + 2, batch + 2, (size_t)second - 2));
	/* (the batch header's own epoch is not checked) */
	batch_wide[2 * H + 11] = H - 2 + 4 + 4;
	batch_wide[H] = 77;
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 4, 1, 9, 0, &epoch) == at && epoch == 77);
	batch[second] = 200;
	CHECK(network_rules_header_expand(batch, at, batch_wide, sizeof(batch_wide), 4, 1, 9) == 0);
	/* (further bytes without an epoch: zeros) */
	batch[second] = H - 2 + 4;
	size = network_rules_header_expand(batch, at, batch_wide, sizeof(batch_wide), 2, 0, 9);
	CHECK(size == at + 6 && batch_wide[H] == 0 && batch_wide[H + 1] == 0 && batch_wide[H + 2] == H - 2 + 3 + 2);
	CHECK(network_rules_header_strip(batch_wide, size, narrow, 2, 0, 0, 0, &epoch) == at && epoch == 0);
	CHECK(!memcmp(narrow, batch, (size_t)at));
}

static void test_unit_parts(void)
{
	struct network_rules_layout layout;

	test_fact_count = 0;
	test_fact_43(test_fact(44));
	network_rules_set_layout_source(test_source);
	test_layout_learned(44, &layout);
	/* (the built-in parts alone: none further, anywhere) */
	CHECK(network_rules_unit_part_bytes(&layout, 0x3F, DELTA_LAYOUT_PART_AFTER_UP, 1, 1) == 0);
	CHECK(network_rules_unit_part_bytes(&layout, 0x3F, DELTA_LAYOUT_PART_LAST, 0, 0) == 0);
	/* (the deck after the up, alive and placed; the pose last, alive) */
	CHECK(network_rules_unit_part_bytes(&layout, 0xC0, DELTA_LAYOUT_PART_AFTER_UP, 1, 1) == 28);
	CHECK(network_rules_unit_part_bytes(&layout, 0xC0, DELTA_LAYOUT_PART_LAST, 1, 1) == 30);
	CHECK(network_rules_unit_part_bytes(&layout, 0x40, DELTA_LAYOUT_PART_AFTER_UP, 1, 0) == 0);
	CHECK(network_rules_unit_part_bytes(&layout, 0x40, DELTA_LAYOUT_PART_LAST, 1, 0) == 30);
	/* (unreadable: the deck not placed or dead, the pose dead) */
	CHECK(network_rules_unit_part_bytes(&layout, 0x80, DELTA_LAYOUT_PART_AFTER_UP, 1, 0) == -1);
	CHECK(network_rules_unit_part_bytes(&layout, 0x80, DELTA_LAYOUT_PART_AFTER_UP, 0, 1) == -1);
	CHECK(network_rules_unit_part_bytes(&layout, 0x40, DELTA_LAYOUT_PART_LAST, 0, 0) == -1);
	/* (the bound on one state: the old most, 28 and 30 more) */
	CHECK(layout.unit_part_size[6] + layout.unit_part_size[7] == 58);
	/* (a layout without them, 41's or the fork's 43: a bit not built in is unreadable) */
	network_rules_layout(41, &layout);
	CHECK(network_rules_unit_part_bytes(&layout, 0x80, DELTA_LAYOUT_PART_AFTER_UP, 1, 1) == -1);
	CHECK(network_rules_unit_part_bytes(&layout, 0x01, DELTA_LAYOUT_PART_AFTER_UP, 1, 1) == 0);
	network_rules_layout(43, &layout);
	CHECK(network_rules_unit_part_bytes(&layout, 0x80, DELTA_LAYOUT_PART_AFTER_UP, 1, 1) == -1);
	network_rules_set_layout_source(NULL);
}

/* a host announcing 43 sends its own machine the record at the game's start
and again at each machine's join; its own machine (joined at home, told no
version, noting "at least 35" when the newer options come) takes every one,
with 0, 1 and 2 remote machines joining (port, this fork: its own 43's
record is the same size; a table's row of 43 changes nothing) */
static void test_host_own_machine_43(void)
{
	int joins;

	test_fact_count = 0;
	test_fact_43(test_fact(43));
	network_rules_set_layout_source(test_source);
	for (joins = 0; joins <= 2; joins++)
	{
		unsigned joined = NETWORK_RULES_VERSION_UNKNOWN;
		int send;

		/* (the first send, then one at each remote machine's join) */
		for (send = 0; send <= joins; send++)
		{
			int size = network_rules_host_settings_size(43, 0, 0);
			unsigned version = network_rules_client_settings_version(joined, 1, 43);
			int options = network_rules_settings_options_size(version, (unsigned)size);

			CHECK(size == 13200 && network_rules_settings_size_taken(version, (unsigned)size));
			CHECK(options == 0x2C);
			if (options > NETWORK_RULES_OPTIONS_SIZE)
				joined = network_rules_client_noted_version(joined, 1, NETWORK_RULES_EXTENDED_OPTIONS_VERSION);
			CHECK(joined == NETWORK_RULES_VERSION_UNKNOWN);
		}
	}
	/* (a remote client of a host not known: noted at least 35, as before) */
	CHECK(network_rules_client_noted_version(NETWORK_RULES_VERSION_UNKNOWN, 0, 35) == 35);
	CHECK(network_rules_client_noted_version(43, 0, 35) == 43);
	CHECK(network_rules_client_settings_version(43, 0, 41) == 43);
	/* (a host announcing 41: its own machine takes 41's record, as before) */
	CHECK(network_rules_settings_size_taken(network_rules_client_settings_version(35, 1, 41),
		(unsigned)network_rules_host_settings_size(41, 0, 0)));
	network_rules_set_layout_source(NULL);
}

/* a co-op client present across two reverts of a host whose layout has a
checkpoint epoch: at each revert the host's epoch moves on and the boundary
goes to the client; the client takes it (newer), asks again with its ready,
and the host's next ready answer is the full snapshot, not "objects
synchronized" alone; a second ready at the same epoch is not; a client
joining after a revert takes it once (port, this fork: messages of its own
12-byte header, H) */
/* a client's ready as the wire has it (stamped epoch), and what the host
makes of it: stripped, and taken */
static int test_host_takes_ready(uint32_t stamped, uint32_t host)
{
	enum { H = NETWORK_RULES_HEADER_SIZE };
	uint8_t ready[H], wide[H + 8], narrow[H + 8];
	uint32_t epoch = 0;
	int size;

	memset(ready, 0, sizeof(ready));
	ready[2] = NETWORK_RULES_CLIENT_READY_KIND;
	ready[4] = 1;
	test_header_word(ready, H);
	size = network_rules_header_expand(ready, H, wide, sizeof(wide), 4, 1, stamped);
	size = network_rules_header_strip(wide, size, narrow, 4, 1, host, NETWORK_RULES_CLIENT_READY_KIND, &epoch);
	return size == H && epoch == stamped && network_rules_host_takes(epoch, host, narrow[2], size, narrow[3], 1, 0);
}

static void test_client_across_reverts(void)
{
	enum { H = NETWORK_RULES_HEADER_SIZE };
	uint32_t host = 0, client = 0, sent = 0;
	int never = 1, revert;

	host = network_rules_epoch_next(host);
	/* (its ready at the map's start: epoch 0 accepted, the boundary, then
	the snapshot; no revert's boundary before its ready) */
	CHECK(!network_rules_revert_boundary_to(1, 0, 0));
	CHECK(test_host_takes_ready(client, host));
	CHECK(network_rules_boundary_taken(H, 0, 1, 0, host, client));
	client = host;
	CHECK(network_rules_snapshot_due(never, 0, 0, sent, host));
	never = 0;
	sent = host;
	CHECK(!network_rules_snapshot_due(never, 0, 0, sent, host));
	for (revert = 0; revert < 2; revert++)
	{
		uint32_t late_sent = 0;

		/* (the revert: a new epoch, its boundary to the machine that said
		its ready, never to the host's own) */
		host = network_rules_epoch_next(host);
		CHECK(network_rules_revert_boundary_to(1, 0, 1) && !network_rules_revert_boundary_to(1, 1, 1));
		/* (meanwhile its other messages, of the old epoch, not taken) */
		CHECK(!network_rules_host_takes(client, host, 1, 20, 1, 1, 0));
		/* (a ready of an old epoch in a batch or a datagram: not taken) */
		CHECK(!network_rules_host_takes(client, host, NETWORK_RULES_CLIENT_READY_KIND, H, 0, 1, 1));
		CHECK(!network_rules_host_takes(client, host, NETWORK_RULES_CLIENT_READY_KIND, H, 0, 0, 0));
		/* (until its snapshot ends: its ready alone sent, and the objects'
		changes, their end and stream inventories alone taken) */
		CHECK(!network_rules_client_held_back(1, 1, 0, NETWORK_RULES_CLIENT_READY_KIND));
		CHECK(network_rules_client_held_back(1, 1, 0, 1) && network_rules_client_held_back(1, 1, 0, 18));
		CHECK(!network_rules_client_held_back(1, 1, 1, 1) && !network_rules_client_held_back(0, 1, 0, 1) &&
			!network_rules_client_held_back(1, 0, 0, 1));
		CHECK(network_rules_client_takes_unsynchronized(NETWORK_RULES_OBJECT_CHANGES_KIND, 0, 1));
		CHECK(network_rules_client_takes_unsynchronized(NETWORK_RULES_OBJECTS_SYNCHRONIZED_KIND, 1, 0));
		CHECK(network_rules_client_takes_unsynchronized(NETWORK_RULES_INVENTORIES_KIND, 1, 0));
		CHECK(!network_rules_client_takes_unsynchronized(NETWORK_RULES_INVENTORIES_KIND, 1, 1) &&
			!network_rules_client_takes_unsynchronized(NETWORK_RULES_INVENTORIES_KIND, 0, 0));
		CHECK(!network_rules_client_takes_unsynchronized(2, 1, 0) && !network_rules_client_takes_unsynchronized(88, 1, 0));
		CHECK(network_rules_boundary_taken(H, 0, 1, 0, host, client));
		client = host;
		/* (its ready again, of the new epoch, over its stream; taken, as
		one of an old epoch is too) */
		CHECK(test_host_takes_ready(client, host) && test_host_takes_ready(client - 1, host));
		CHECK(network_rules_host_takes(client, host, 1, 20, 1, 0, 1));
		/* (the boundary again at its ready: the same epoch, not taken) */
		CHECK(!network_rules_boundary_taken(H, 0, 1, 0, host, client));
		CHECK(network_rules_snapshot_due(never, 0, 0, sent, host));
		sent = host;
		CHECK(!network_rules_snapshot_due(never, 0, 0, sent, host));
		/* (a machine that joins right after the revert: its first) */
		CHECK(network_rules_snapshot_due(1, 0, 0, late_sent, host));
	}
	CHECK(host == 3 && client == 3);
}

/* a reliable message the header's 4 further bytes make too long: split on
its entries' boundaries when they are all one size, else not (port, this
fork: after its 12-byte header) */
static void test_reliable_split(void)
{
	/* (4,092 bytes: 12 and 4 entries of 1,020; 4,096 with the 4) */
	CHECK(network_rules_reliable_split(4092, 4, 1020, 4, 0xFFF) == 2);
	/* (4,095: 3 entries of 1,361) */
	CHECK(network_rules_reliable_split(4095, 3, 1361, 4, 0xFFF) == 1);
	/* (68 of 60, 4,092 bytes: fits with the 3; no further bytes: fits) */
	CHECK(network_rules_reliable_split(4092, 68, 60, 3, 0xFFF) == 0 && network_rules_reliable_split(4092, 4, 1020, 0, 0xFFF) == 0);
	/* (a prefix or entries of their own sizes: not split) */
	CHECK(network_rules_reliable_split(4092, 4, 0, 4, 0xFFF) == -1);
	CHECK(network_rules_reliable_split(4092, 4, 1019, 4, 0xFFF) == -1);
	CHECK(network_rules_reliable_split(4092, 1, 4080, 4, 0xFFF) == -1);
	CHECK(network_rules_reliable_split(4092, 0, 60, 4, 0xFFF) == -1);
	/* (two halves too long still: not split; with a smaller most, as no
	half of a 12-byte header's message within 0xFFF can be) */
	CHECK(network_rules_reliable_split(4092, 2, 4080 / 2, 4, 2050) == -1);
}

/* a unit state's length: the built-in parts, and a layout's deck and pose
(port, this fork: from a table's row of 44) */
static void test_unit_state_length(void)
{
	struct network_rules_layout layout;
	uint8_t record[160];

	test_fact_count = 0;
	test_fact_43(test_fact(44));
	network_rules_set_layout_source(test_source);
	test_layout_learned(44, &layout);
	memset(record, 0, sizeof(record));
	/* (dead, a killer; dead, none) */
	record[1] = 0;
	record[2] = 32;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 4);
	record[2] = 0;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 3);
	/* (alive, placed, predicted, every built-in part: 63) */
	record[1] = 0x83;
	record[2] = 0x1F;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 63);
	/* (and the deck and the pose: 63 + 28 + 30) */
	record[2] = 0xDF;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 121);
	CHECK(network_rules_unit_state_length(&layout, record, 120, 2) == 0);
	/* (the deck not placed, the pose dead: unreadable) */
	record[1] = 0x01;
	record[2] = 0x80;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 0);
	record[1] = 0;
	record[2] = 0x40;
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 0);
	/* (41, and the fork's own 43: bits 6 and 7 unreadable) */
	record[1] = 0x03;
	record[2] = 0x80;
	network_rules_layout(41, &layout);
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 0);
	CHECK(network_rules_unit_state_length(&layout, record, 2, 2) == 0);
	network_rules_layout(43, &layout);
	CHECK(network_rules_unit_state_length(&layout, record, 160, 2) == 0);
	/* (a later fact shrinking the header below an epoch's 4: refused) */
	{
		struct delta_layout_fact *fact = test_fact(45);

		fact->header_extra = 2;
		test_layout_learned(45, &layout);
		CHECK(layout.header_extra == 4 && layout.epoch_kind == 96 && layout.refused == 1);
	}
	network_rules_set_layout_source(NULL);
}

/* (port, this fork: ChupathingyCE's join paths, its 43 join request's
version word sent at once or after a silence, are left out: the fork's 43
joins OpenCE's way, its version word in the request's own bytes, which
tools/test_net43_host.py and the CI's dedicated server self-join check
test) */
#ifdef NETWORK_RULES_TEST_CHUPA_BUILT_IN_43
/* the join paths: a host joined by an advertisement (the LAN, the list, an
invite through its tunnel, all of which carry the host's number) is sent
the word at once; one joined by an address alone (no advertisement) is sent
the plain request, and once more with the newest word after a silence */
static void test_join_paths(void)
{
	uint8_t tail[NETWORK_RULES_JOIN_REQUEST_EXTRA_LIMIT];

	test_fact_count = 0;
	test_fact_43(test_fact(43));
	network_rules_set_layout_source(test_source);
	/* (an invite's host, advertised at 43 through the tunnel: the word) */
	CHECK(network_rules_join_request_tail(43, tail, sizeof(tail)) == 236 && tail[234] == 0 && tail[235] == 43);
	CHECK(!network_rules_join_request_refused(43, tail, 236));
	CHECK(network_rules_join_retry_version(43, 0, 60000) == 0);
	/* (an advertised 41 host: no word, never a retry) */
	CHECK(network_rules_join_request_tail(41, tail, sizeof(tail)) == 234);
	CHECK(network_rules_join_retry_version(41, 0, 60000) == 0);
	/* (no advertisement: the plain request, then once 43's after 3 s) */
	CHECK(network_rules_join_request_tail(NETWORK_RULES_VERSION_UNKNOWN, tail, sizeof(tail)) == 0);
	CHECK(network_rules_join_request_refused(43, tail, 0));
	CHECK(network_rules_join_retry_version(NETWORK_RULES_VERSION_UNKNOWN, 0, 2999) == 0);
	CHECK(network_rules_join_retry_version(NETWORK_RULES_VERSION_UNKNOWN, 0, 3000) == 43);
	CHECK(network_rules_join_request_tail(43, tail, sizeof(tail)) == 236 && !network_rules_join_request_refused(43, tail, 236));
	/* (the host's own machine: never; no table: never) */
	CHECK(network_rules_join_retry_version(NETWORK_RULES_VERSION_UNKNOWN, 1, 60000) == 0);
	/* (no table: 43 built in) */
	network_rules_set_layout_source(NULL);
	CHECK(network_rules_join_retry_version(NETWORK_RULES_VERSION_UNKNOWN, 0, 60000) == 43);
}
#endif

/* another project's hosts (network_rules.h, "other projects' hosts"):
Content Evolved's modded advertisement and plain record, and nothing of an
OpenCE host's or ours read as either */
static void test_forks(void)
{
	uint8_t reserved[0x1A];
	unsigned base = 0;
	char text[96];
	int fork;

	memset(reserved, 0, sizeof(reserved));
	/* (OpenCE 44, and ours: no fork) */
	reserved[0] = 44;
	reserved[2] = 0x01 | 0x08;
	CHECK(network_rules_fork_advertised(reserved, (int)sizeof(reserved), &base) == NETWORK_RULES_FORK_NONE);
	reserved[0] = 0x70;
	reserved[1] = 0xFE;
	CHECK(network_rules_fork_advertised(reserved, (int)sizeof(reserved), NULL) == NETWORK_RULES_FORK_NONE);
	/* (its modded game: mod version 112, network version 44 at 24) */
	reserved[1] = 0xFF;
	reserved[24] = 44;
	fork = network_rules_fork_advertised(reserved, (int)sizeof(reserved), &base);
	CHECK(fork == NETWORK_RULES_FORK_CONTENT_EVOLVED && base == 44);
	CHECK(!strcmp(network_rules_fork_name(fork), "Content Evolved"));
	CHECK(network_rules_fork_refusal(fork, 6, 1, 0x01 | 0x08, -1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's Firefight isn't playable here yet."));
	CHECK(network_rules_fork_refusal(fork, 0, 1, 0x01 | 0x08 | 0x20, -1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's randomizer isn't playable here yet."));
	CHECK(network_rules_fork_refusal(fork, 2, 1, 0x01 | 0x40, -1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's Tag Injector profiles aren't playable here yet."));
	CHECK(network_rules_fork_refusal(fork, 0, 1, 0x01 | 0x08, -1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's skulls aren't playable here yet."));
	CHECK(network_rules_fork_refusal(fork, 2, 1, 0x01, -1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's modded games aren't playable here yet."));
	/* (a short buffer: ended, never past it) */
	CHECK(network_rules_fork_refusal(fork, 6, 1, 0, -1, text, 8) && strlen(text) == 7);
	/* (its plain game: played, but its Firefight slot and modes) */
	CHECK(!network_rules_fork_refusal(fork, 2, 0, 0, 0, text, (int)sizeof(text)));
	CHECK(!network_rules_fork_refusal(fork, 1, 0, 0, -1, text, (int)sizeof(text)));
	CHECK(network_rules_fork_refusal(fork, 6, 0, 0, 0, text, (int)sizeof(text)) != NULL);
	CHECK(network_rules_fork_refusal(fork, 2, 0, 0, 1, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's Floodfection isn't playable here yet."));
	CHECK(network_rules_fork_refusal(fork, 2, 0, 0, 2, text, (int)sizeof(text)) &&
		!strcmp(text, "Content Evolved's Tag Gun Game isn't playable here yet."));
	CHECK(!network_rules_fork_refusal(NETWORK_RULES_FORK_NONE, 6, 1, 0x08, 1, text, (int)sizeof(text)));
	/* (its plain record at 44: 13,244 bytes, its options 0x58; OpenCE's
	13,200 and ours no fork, nor a size of another version or none known) */
	CHECK(network_rules_fork_settings(44, 13244) == NETWORK_RULES_FORK_CONTENT_EVOLVED);
	CHECK(network_rules_fork_options_size(NETWORK_RULES_FORK_CONTENT_EVOLVED) == 0x58);
	CHECK(network_rules_fork_option_at(NETWORK_RULES_FORK_CONTENT_EVOLVED) == 0x2B);
	CHECK(network_rules_fork_settings(44, 13200) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_settings(43, 13244) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_settings(45, 13244) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_settings(35, 13136 + 44) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_settings(NETWORK_RULES_VERSION_UNKNOWN, 13244) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_settings(44, 13245) == NETWORK_RULES_FORK_NONE);
	CHECK(network_rules_fork_options_size(NETWORK_RULES_FORK_NONE) == 0);
	/* (its own kinds, dropped quietly: from it alone) */
	CHECK(network_rules_fork_drops(NETWORK_RULES_FORK_CONTENT_EVOLVED, 165) &&
		network_rules_fork_drops(NETWORK_RULES_FORK_CONTENT_EVOLVED, 160) &&
		network_rules_fork_drops(NETWORK_RULES_FORK_CONTENT_EVOLVED, 167));
	CHECK(!network_rules_fork_drops(NETWORK_RULES_FORK_CONTENT_EVOLVED, 91) &&
		!network_rules_fork_drops(NETWORK_RULES_FORK_CONTENT_EVOLVED, 168));
	CHECK(!network_rules_fork_drops(NETWORK_RULES_FORK_NONE, 165));
	CHECK(network_rules_fork_get(NUMBER_OF_NETWORK_RULES_FORKS) == NULL);
	/* (the record folds to the older layout: the further options kept,
	the local data after the first 0x1C, the rest zeros) */
	{
		static uint8_t record[NETWORK_RULES_SETTINGS_MAXIMUM];
		uint8_t extended[NETWORK_RULES_EXTENDED_OPTIONS_SIZE];
		int index;

		memset(record, 0, sizeof(record));
		for (index = 0; index < 0x58; index++)
			record[NETWORK_RULES_SETTINGS_HEAD_SIZE + index] = (uint8_t)(index + 1);
		for (index = 0; index < 4; index++)
			record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x58 + index] = (uint8_t)(0xA0 + index);
		for (index = 0; index < 64; index++)
			record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x58 + 4 + index] = 0xEE;
		CHECK(record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x2B] == 0x2C);
		network_rules_settings_fold(record, 13244, 0x58, extended);
		CHECK(extended[0] == 0x1D && extended[15] == 0x2C);
		CHECK(record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x1B] == 0x1C &&
			record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x1C] == 0xA0 &&
			record[NETWORK_RULES_SETTINGS_HEAD_SIZE + 0x1F] == 0xA3);
		for (index = NETWORK_RULES_SETTINGS_SIZE; index < 13244; index++)
		{
			if (record[index])
				break;
		}
		CHECK(index == 13244);
	}
}

int main(void)
{
	test_aim_assist_message();
	test_header_epoch();
	test_input_entry();
	test_stamp_window();
	test_report_stamp();
	test_elevator_correction();
	test_riding();
	test_aim_assist_policy();
	test_aim_device();
	test_settings_size();
	test_extended_options();
	test_game_modes();
	test_mode_record();
	test_shield_effects_message();
	test_listing_kind();
	test_gametype_name();
	test_engine_name();
	test_static_reach();
	test_host_settings();
	test_host_settings_narrowed();
	test_layouts_built_in();
	test_layouts_from_the_table();
	test_layouts_hostile();
	test_layouts_join_request();
	test_layout_record();
	test_fork_layout_record();
	/* (port, this fork: ChupathingyCE's tests of chupa-43a's facts, taken
	from a table's row of 44 and over the fork's 12-byte header) */
	test_layouts_43();
	test_layouts_43_hostile();
	test_header_extension();
	test_unit_parts();
	test_host_own_machine_43();
	test_client_across_reverts();
	test_reliable_split();
	test_unit_state_length();
#ifdef NETWORK_RULES_TEST_CHUPA_BUILT_IN_43
	test_join_paths();
#endif
	test_forks();
	if (failures)
	{
		printf("network_rules_test: %d failure(s)\n", failures);
		return 1;
	}
	printf("network_rules_test: ok\n");
	return 0;
}
