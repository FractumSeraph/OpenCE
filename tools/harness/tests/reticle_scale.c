/* The reticle's size (this fork: ChupathingyCE's display.reticle_scale, a
multiple the first-person reticle is drawn at, main.c's
first_person_reticle_scale, times the field of view's scale with
display.reticle_scales_with_fov), and view_fov.c's render_reticle_scale, the
view's own scale alone, so the size is not applied twice */
#include "harness.h"
#define MAXIMUM_LOCAL_PLAYERS 4
#define MAXIMUM_NUMBER_OF_LOCAL_PLAYERS 4
#define CEILING(n,ceiling) ((n)>(ceiling) ? (ceiling) : (n))
#define PIN(n,floor,ceiling) ((n)<(floor) ? (floor) : CEILING((n),(ceiling)))
enum { _director_perspective_first_person = 0, _director_perspective_third_person };

static double setting = 1.0;
static int follows_fov = 1;
static unsigned long changes;
static short perspectives[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static real local_view_scales[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS] = { 1.f, 1.f, 1.f, 1.f };

int config_boolean(char const *name)
{
	CHECK(!strcmp(name, "display.reticle_scales_with_fov"), "an unexpected setting: %s", name);
	return follows_fov;
}

double config_real(char const *name)
{
	CHECK(!strcmp(name, "display.reticle_scale"), "an unexpected setting: %s", name);
	return setting;
}

static unsigned long config_changes(void)
{
	return changes;
}

static short director_get_perspective(short local_player_index)
{
	return perspectives[local_player_index];
}

#include "under_test.inc"

/* a setting changed, as "port setting save" writes it */
static void set_setting(double value, int with_fov)
{
	setting = value;
	follows_fov = with_fov;
	changes++;
}

/* the scale the view's own projection recorded for every local player */
static void widened(real scale)
{
	short index;

	for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
		reticle_scales[index] = scale;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	CASE("match")
	{
		/* (view_fov.c: the view's own scale, whatever the size setting) */
		set_setting(2.0, 0);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 0.62f, "the view's own scale, the size not applied twice");
		widened(0.0f);
		CHECK(render_reticle_scale(0) == 1.0f, "no view drawn yet, the stock reticle");
	}
	CASE("split")
	{
		reticle_scales[0] = 0.8f;
		reticle_scales[1] = 0.5f;
		CHECK(render_reticle_scale(0) == 0.8f && render_reticle_scale(1) == 0.5f,
			"each view its own scale");
		CHECK(render_reticle_scale(-1) == 1.0f && render_reticle_scale(MAXIMUM_LOCAL_PLAYERS) == 1.0f,
			"no such player, the stock reticle");
	}
	CASE("ratio-kept")
	{
		set_setting(2.0, 1);
		widened(0.62f);
		CHECK(render_fov_reticle_scale(0) == 0.62f, "the view's own ratio stays the view's");
	}
	CASE("fixed")
	{
		/* (main.c: the size alone, whatever the field of view, with
		display.reticle_scales_with_fov off) */
		set_setting(0.5, 0);
		local_view_scales[0] = 0.62f;
		CHECK(first_person_reticle_scale(0) == 0.5f, "the setting's multiple, whatever the view's angle");
		set_setting(2.0, 0);
		local_view_scales[0] = 1.0f;
		CHECK(first_person_reticle_scale(0) == 2.0f, "at the stock view too");
	}
	CASE("follows-fov")
	{
		set_setting(1.0, 1);
		local_view_scales[0] = 0.5f;
		CHECK(first_person_reticle_scale(0) == 2.0f, "a narrower view's larger reticle");
		set_setting(1.5, 1);
		local_view_scales[0] = 1.5f;
		CHECK(first_person_reticle_scale(0) == 1.0f, "the size times a wider view's smaller reticle");
	}
	CASE("range")
	{
		set_setting(0.25, 0);
		CHECK(first_person_reticle_scale(0) == 0.5f, "below the range, the smallest");
		set_setting(0.5, 0);
		CHECK(first_person_reticle_scale(0) == 0.5f, "the smallest multiple");
		set_setting(2.0, 0);
		CHECK(first_person_reticle_scale(0) == 2.0f, "the largest");
		set_setting(4.0, 0);
		CHECK(first_person_reticle_scale(0) == 2.0f, "above it, the largest");
		set_setting(100.0, 0);
		CHECK(first_person_reticle_scale(0) == 2.0f, "no reticle filling the screen");
		set_setting(-1.0, 0);
		CHECK(first_person_reticle_scale(0) == 0.5f, "a negative multiple, the smallest");
	}
	CASE("live")
	{
		set_setting(1.0, 0);
		CHECK(first_person_reticle_scale(0) == 1.0f, "the stock size");
		set_setting(1.5, 0);
		CHECK(first_person_reticle_scale(0) == 1.5f, "the menu's change applies at once");
		set_setting(1.0, 0);
		CHECK(first_person_reticle_scale(0) == 1.0f, "and back");
	}
	CASE("first-person-only")
	{
		set_setting(2.0, 1);
		local_view_scales[1] = 0.5f;
		perspectives[1] = _director_perspective_third_person;
		CHECK(first_person_reticle_scale(1) == 1.0f, "another view's reticle keeps its size");
		perspectives[1] = _director_perspective_first_person;
		CHECK(first_person_reticle_scale(1) == 4.0f, "and first person's has it");
		CHECK(first_person_reticle_scale(-1) == 1.0f && first_person_reticle_scale(MAXIMUM_NUMBER_OF_LOCAL_PLAYERS) == 1.0f,
			"no such player, the stock reticle");
	}
	return 0;
}
