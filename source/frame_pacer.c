#include "frame_pacer.h"
uint32_t fog_frame_pacer_delay_ms(FogFramePacer *p,uint64_t frame_start,
 uint64_t now,uint64_t frequency){
 if(!p||!frequency)return 0;
 uint64_t interval=frequency/60u;
 if(!interval)interval=1;
 if(p->frequency!=frequency||!p->deadline){
  p->frequency=frequency;
  p->deadline=frame_start+interval;
 }else{
  p->deadline+=interval;
 }
 if(now>=p->deadline){
  /* Drop missed frames rather than trying to catch up in a burst. */
  if(now-p->deadline>=interval)p->deadline=now;
  return 0;
 }
 uint64_t remaining=p->deadline-now;
 long double ms=((long double)remaining*1000.0L)/(long double)frequency;
 if(ms<1.0L)return 0;
 if(ms>(long double)UINT32_MAX)return UINT32_MAX;
 return (uint32_t)ms;
}
