#include "frame_pacer.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
int main(void){
 FogFramePacer p={0};
 const uint64_t hz=1000000,work=200;
 uint64_t start=0;
 for(unsigned i=0;i<60;i++){
  uint64_t now=start+work;
  uint32_t delay=fog_frame_pacer_delay_ms(&p,start,now,hz);
  start=now+(uint64_t)delay*1000u;
 }
 assert(start>=990000&&start<=1010000);
 /* A non-divisible counter frequency must still sum to exactly one second
  * after 60 intervals, rather than losing frequency%60 ticks per frame. */
 p=(FogFramePacer){0};
 const uint64_t odd_hz=1000003;
 for(unsigned i=0;i<60;i++)
  (void)fog_frame_pacer_delay_ms(&p,0,0,odd_hz);
 assert(p.deadline==odd_hz);
 assert(p.interval_remainder==0);
 /* Clocks below 60 Hz cannot encode a unique deadline for every frame. */
 p=(FogFramePacer){.deadline=123,.frequency=120,.interval_remainder=17};
 assert(fog_frame_pacer_delay_ms(&p,500,500,59)==0);
 assert(p.deadline==0&&p.frequency==0&&p.interval_remainder==0);
 /* A later valid clock starts a fresh timeline. */
 assert(fog_frame_pacer_delay_ms(&p,1000,1000,1000000)==16);
 assert(p.frequency==1000000&&p.deadline==17666);
 /* A stall longer than a full interval rebases the schedule; no burst. */
 p=(FogFramePacer){0};
 assert(fog_frame_pacer_delay_ms(&p,0,40000,hz)==0);
 assert(p.deadline==40000);
 assert(fog_frame_pacer_delay_ms(&p,40000,40200,hz)==16);
 /* Even a small miss must rebase immediately; otherwise each following
  * frame remains overdue and runs without pacing while the clock catches up. */
 p=(FogFramePacer){0};
 assert(fog_frame_pacer_delay_ms(&p,0,16800,hz)==0);
 assert(p.deadline==16800&&p.interval_remainder==0);
 assert(fog_frame_pacer_delay_ms(&p,16800,17000,hz)==16);
 assert(fog_frame_pacer_delay_ms(NULL,0,0,hz)==0);
 assert(fog_frame_pacer_delay_ms(&p,0,0,0)==0);
 puts("PASS: fractional 60 Hz pacing, low-frequency disable, stall recovery and invalid inputs");
}
