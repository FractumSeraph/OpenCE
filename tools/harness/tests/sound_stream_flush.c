/* Both sides of the cancellation boundary use their actual structures/functions. */
#include "harness.h"
#include "types.inc"
static struct sdl_stream stream;
static struct sdl_stream *streams=&stream;
static struct dsound_globals dsound_globals;
static int refills,unlocks,events,resets,lock_depth;
static unsigned long status[8],completed[8];
/* The mixer's lock: lock_busy while the mixer mixes, when trylock fails and
a lock waits it out (waits; unwanted: one not said in mixer_lock_wanted,
which the mixer would not let in between its voices). */
static int lock_busy,waits,unwanted;
static int mixer_lock_wanted;
static void lock_wait(void) {
 if(lock_busy) { waits++; if(__atomic_load_n(&mixer_lock_wanted,__ATOMIC_RELAXED)<=0) unwanted++; }
 lock_depth++;
}
#define mixer_lock 0
#define pthread_mutex_lock(...) lock_wait()
#define pthread_mutex_trylock(...) (lock_busy?16/*EBUSY*/:(lock_depth++,0))
#define pthread_mutex_unlock(...) ((void)lock_depth--)
#define channel_get(i) (&dsound_globals.channels[i])
#define virtual_channel_get(i) (&dsound_globals.virtual_channels[i])
static short sound_channel_type_flags[4] = {8, 9, 10, 14};
#define error(...) CHECK(FALSE,"actual channels exhausted")
#define IDirectSoundStream_Flush(s) stream_flush(s)
#define sound_cache_sound_hardware_unlock(...) ((void)unlocks++)
#define interrupt_time_error(...) CHECK(FALSE,"invalid completion")
#define SetEvent(...) ((void)events++)
#define resampler_reset(...) ((void)resets++)
/* The mixer harness checks fade samples; this fixture checks game/cache ownership. */
#define voice_cut(...) ((void)0)
static void dsound_channel_fill(short i) {
 (void)i; refills++;
 CHECK(refills<10,"a flush repeatedly refills itself");
 stream.packet_count++; dsound_globals.channels[0].packet_count++;
}
static HRESULT stream_flush(IDirectSoundStream *object);
#define DirectSoundStopStream(s) ((void)stream_flush(s))
/* The real callback's Xbox pointer-sized context is cast to a short channel number. */
#pragma clang diagnostic ignored "-Wvoid-pointer-to-int-cast"
#include "under_test.inc"
static void callback(void *context,void *packet,DWORD result) {
 CHECK(lock_depth==0,"callback runs without the mixer lock");
 /* (the mixer, which may run now, leaves a stream being flushed) */
 CHECK(stream.flushing==(result==XMEDIAPACKET_STATUS_FLUSHED),"the stream is not marked as being flushed");
 dsound_channel_callback(context,packet,result);
}
static void reset(int count,int finished,int wrapped) {
 memset(&stream,0,sizeof(stream)); memset(&dsound_globals,0,sizeof(dsound_globals));
 stream.callback=callback; stream.packet_head=wrapped?MAXIMUM_STREAM_PACKETS-2:0;
 stream.packet_count=count; stream.cursor=71;
 dsound_globals.actual_channel_count=1;
 struct sound_channel *channel=channel_get(0);
 channel->stream=&stream.object; channel->state=_sound_channel_playing; channel->packet_count=count;
 channel->playing_permutation=channel->queued_permutation=(struct sound_permutation *)&stream;
 for(int i=0;i<count;i++) {
  struct voice_packet *p=&stream.packets[(stream.packet_head+i)%MAXIMUM_STREAM_PACKETS];
  p->finished=finished==2 || (finished==1 && i==0);
  p->samples=malloc(16); p->packet.dwMaxSize=512;
  status[i]=XMEDIAPACKET_STATUS_PENDING; completed[i]=999;
  p->packet.pdwStatus=&status[i]; p->packet.pdwCompletedSize=&completed[i];
  p->packet.pContext=(void *)(long)(i+1);
 }
 refills=unlocks=events=resets=lock_depth=0;
 lock_busy=waits=unwanted=0;
}
int main(int argc,char **argv) {
 CHECK(argc==2,"case name"); const char *case_name=argv[1];
 CASE("burst-remap") {
  static struct sdl_stream voices[8];
  int cycle, i;
  dsound_globals.actual_channel_count=dsound_globals.virtual_channel_count=8;
  for(cycle=0;cycle<32;cycle++) {
   for(i=0;i<8;i++) {
    struct sound_channel *channel=channel_get(i);
    struct sound_virtual_channel *virtual=virtual_channel_get(i);
    channel->stream=&voices[i].object; channel->type_flags=14;
    channel->state=_sound_channel_playing; channel->virtual_channel_index=(short)i;
    virtual->type_index=3; virtual->channel_index=(short)i;
    voices[i].packet_count=1;
    dsound_virtual_stop((short)i);
   }
   for(i=0;i<8;i++) {
    dsound_virtual_remap((short)i);
    CHECK(virtual_channel_get(i)->channel_index!=NONE,"burst could not reuse channel %d",i);
   }
  }
  return 0;
 }
 int count=!strcmp(case_name,"empty")?0:3;
 int finished=!strcmp(case_name,"unfinished")?0:(!strcmp(case_name,"all-finished")?2:1);
 reset(count,finished,!strcmp(case_name,"wrapped"));
 CASE("ordinary") {
  streams_complete_finished();
  CHECK(status[0]==XMEDIAPACKET_STATUS_SUCCESS && completed[0]==512,"ordinary completion succeeds");
  CHECK(refills==1 && unlocks==1 && stream.packet_count==3,"ordinary completion refills");
  CHECK(!waits && !lock_depth && !mixer_lock_wanted,"the free lock is taken at once");
  stream_flush(&stream.object); return 0;
 }
 /* The mixer mixing: the game's thread does not wait for its lock but tells
 the finished packets a frame later; a fifth frame in a row waits. */
 CASE("mixer-busy") {
  lock_busy=1;
  for(int frame=1;frame<5;frame++) {
   streams_complete_finished();
   CHECK(status[0]==XMEDIAPACKET_STATUS_PENDING && !refills && !unlocks && stream.packet_count==3,
    "frame %d: the busy lock is not waited for, the finished packet told later",frame);
   CHECK(!waits && !lock_depth && !mixer_lock_wanted,"frame %d: nothing taken",frame);
  }
  streams_complete_finished();
  CHECK(status[0]==XMEDIAPACKET_STATUS_SUCCESS && completed[0]==512,"a fifth frame in a row waits and completes");
  CHECK(refills==1 && unlocks==1 && stream.packet_count==3,"the waited completion refills");
  CHECK(waits>=1 && !unwanted,"the wait is said in mixer_lock_wanted, so the mixer lets it in");
  CHECK(!lock_depth && !mixer_lock_wanted,"lock and mixer_lock_wanted balanced");
  stream.packets[stream.packet_head].finished=TRUE;
  streams_complete_finished();
  CHECK(status[1]==XMEDIAPACKET_STATUS_PENDING && refills==1,"once told, the missed frames start over");
  lock_busy=0;
  streams_complete_finished();
  CHECK(status[1]==XMEDIAPACKET_STATUS_SUCCESS && refills==2 && !lock_depth,"the free lock: told at once");
  stream_flush(&stream.object); return 0;
 }
 CASE("paused") { dsound_globals.paused=TRUE; }
 CASE("no-callback") { stream.callback=NULL; }
 channel_stop(0);
 CHECK(stream.packet_count==0 && stream.cursor==0 && !lock_depth,"flush empties stream and resets cursor");
 CHECK(!stream.flushing,"the stream is left marked as being flushed");
 CHECK(refills==0 && resets==1,"cancellation never refills and resets resampling");
 for(int i=0;i<count;i++) {
  CHECK(status[i]==XMEDIAPACKET_STATUS_FLUSHED,"even finished packets are cancelled");
  CHECK(completed[i]==((finished==2 || (finished==1 && i==0))?512:0),"preserve completed byte count");
 }
 CASE("no-callback") { CHECK(events==count,"event completions fire"); return 0; }
 CHECK(unlocks==count && dsound_globals.channels[0].packet_count==0,"cache ownership released once");
 CHECK(!dsound_globals.channels[0].playing_permutation && !dsound_globals.channels[0].queued_permutation,"producers cleared");
 CHECK(dsound_globals.channels[0].state==_sound_channel_idle,"channel idle");
 CASE("repeat") { channel_stop(0); CHECK(resets==1,"repeated stop is harmless"); }
 return 0;
}
