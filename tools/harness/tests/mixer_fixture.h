/* Shared stand-ins for source-based DirectSound mixer tests.
 * Adapted in part from OpenH1/OpenH1 6750db5a6c9716857bd1e63d9ec188a20c49f1d3.
 * Copyright OpenH1 contributors; AGPL-3.0-or-later. */
#ifndef MIXER_FIXTURE_H
#define MIXER_FIXTURE_H

#include "harness.h"

#include <math.h>
#include <pthread.h>
#include <sched.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
/* The platform startup's crash reporter check; this executable only tests audio. */
int crash_reporter_process(void) { return 1; }
void mcc_memory_log_startup(void) { }
#endif

typedef int BOOL;
/* (port: the layouts the tests read, stereo and 5.1, at 5.1's stride; the
build's mixer has 7.1's eight, dsound_sdl.c) */
#define MAXIMUM_OUTPUT_CHANNELS 6
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned long ULONG;
typedef void *LPVOID;
typedef void (*LPFNXMEDIAOBJECTCALLBACK)(void *, void *, DWORD);
typedef struct { void *lpVtbl; } IDirectSoundStream;
typedef long HRESULT;
typedef IDirectSoundStream *LPDIRECTSOUNDSTREAM;
typedef struct
{
	void *pvBuffer;
	DWORD dwMaxSize;
	DWORD *pdwCompletedSize, *pdwStatus;
	void *pContext, *hCompletionEvent;
} XMEDIAPACKET;
typedef const XMEDIAPACKET *LPCXMEDIAPACKET;
#define STDMETHODCALLTYPE
#define WINAPI
#define S_OK 0
#define DS_OK 0
#define E_INVALIDARG (-1)
#define E_OUTOFMEMORY ((HRESULT)0x8007000eL)
#define XMEDIAPACKET_STATUS_PENDING 1
#define XMEDIAPACKET_STATUS_FLUSHED 2
#define DSSTREAMPAUSE_PAUSE 1
#define DSSTREAMPAUSE_RESUME 0
#define SetEvent(event) ((void)(event))
static HRESULT stream_flush(IDirectSoundStream *object);
typedef struct
{
	LONG lRoom, lRoomHF;
	float flRoomRolloffFactor, flDecayTime, flDecayHFRatio;
	LONG lReflections;
	float flReflectionsDelay;
	LONG lReverb;
	float flReverbDelay, flDiffusion, flDensity, flHFReference;
} DSI3DL2LISTENER;
#define DSBVOLUME_MIN (-10000)
#define DS3DMODE_NORMAL 0x00000000
#define DS3DMODE_HEADRELATIVE 0x00000001
#define DS3DMODE_DISABLE 0x00000002

/* the settings (port_config.c): audio.resampler, which a case sets */
static const char *resampler_setting;

static const char *config_string(const char *name)
{
	return !strcmp(name, "audio.resampler") ? resampler_setting : NULL;
}

/* the players' voices (voice_audio.c): none */
static void voice_audio_mix(float *output, unsigned long frames)
{
	(void)output;
	(void)frames;
}

/* (port, ChupathingyCE's: the audio probe's recording, which no case starts:
the log, and its files' paths as they are) */
static void platform_log(const char *format, ...)
{
	(void)format;
}

/* (port, ChupathingyCE's mixer cost log, mix_cost_say: its minute never
comes here) */
static unsigned long SDL_GetTicks(void)
{
	return 0;
}

static void platform_translate_path(const char *xbox_path, char *host_path, unsigned long host_path_size)
{
	snprintf(host_path, host_path_size, "%s", xbox_path);
}

/* (port, ChupathingyCE's binaural rendering's responses, tools/embed_assets.py:
none here, so audio.hrtf "on" stays off and its 3D voices are panned) */
const unsigned int dsound_hrtf_data[1] = { 0 };
const unsigned long dsound_hrtf_data_size = 0;

static void talking_timer_audio_mix(float *output, unsigned long frames)
{
	(void)output;
	(void)frames;
}

#ifdef UNDER_TEST_I3DL2_SOURCE
typedef struct { LONG lHFLevel; float flLFRatio; } DSI3DL2OBSTRUCTION, DSI3DL2OCCLUSION;
typedef struct
{
	LONG lDirect, lDirectHF, lRoom, lRoomHF;
	float flRoomRolloffFactor;
	DSI3DL2OBSTRUCTION Obstruction;
	DSI3DL2OCCLUSION Occlusion;
} DSI3DL2BUFFER;
typedef const DSI3DL2BUFFER *LPCDSI3DL2BUFFER;
#endif

/* (the IMA ADPCM step the mixer decodes with: ChupathingyCE's one, content_audio.c,
or a negative control's faulty copy of it, test_mixer.py) */
#if __has_include("content_audio_fault.c")
#include "content_audio_fault.c"
#else
#include "../../../port/common/content/game/content_audio.c"
#endif
#include "under_test.inc"

#endif
