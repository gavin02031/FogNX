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
 /* Integer-millisecond sleeps must average the fractional 60 Hz period,
  * rather than rounding every frame up to 17 ms (58.8 FPS). */
 assert(start>=990000&&start<=1010000);
 /* A stall longer than a full interval rebases the schedule; no burst. */
 p=(FogFramePacer){0};
 assert(fog_frame_pacer_delay_ms(&p,0,40000,hz)==0);
 assert(p.deadline==40000);
 assert(fog_frame_pacer_delay_ms(&p,40000,40200,hz)==16);
 /* Null state and invalid frequency are harmless. */
 assert(fog_frame_pacer_delay_ms(NULL,0,0,hz)==0);
 assert(fog_frame_pacer_delay_ms(&p,0,0,0)==0);
 puts("PASS: fractional 60 Hz pacing, missed-frame recovery and invalid inputs");
}
