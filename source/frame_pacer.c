#include "frame_pacer.h"
#include <limits.h>

static uint64_t next_interval(FogFramePacer *p,uint64_t frequency){
 uint64_t interval=frequency/60u;
 p->interval_remainder+=(uint32_t)(frequency%60u);
 if(p->interval_remainder>=60u){
  p->interval_remainder-=60u;
  interval++;
 }
 return interval;
}

uint32_t fog_frame_pacer_delay_ms(FogFramePacer *p,uint64_t frame_start,
 uint64_t now,uint64_t frequency){
 if(!p)return 0;
 /* A clock below 60 ticks/second cannot express 60 distinct frame
  * deadlines. Disable pacing instead of inventing one-tick intervals. */
 if(frequency<60u){
  *p=(FogFramePacer){0};
  return 0;
 }
 /* SDL's performance counter should be monotonic. If a backend supplies a
  * regressing or internally inconsistent sample, discard the old deadline:
  * otherwise unsigned timing arithmetic can request an enormous sleep. */
 if(now<frame_start || (p->initialized && p->frequency==frequency &&
                         frame_start<p->last_frame_start)){
  *p=(FogFramePacer){.frequency=frequency,
                     .last_frame_start=frame_start,.initialized=true};
  return 0;
 }
 p->last_frame_start=frame_start;
 p->initialized=true;
 if(p->frequency!=frequency||!p->deadline){
  p->frequency=frequency;
  p->interval_remainder=0;
  uint64_t interval=next_interval(p,frequency);
  p->deadline=frame_start>UINT64_MAX-interval?now:frame_start+interval;
 }else{
  uint64_t interval=next_interval(p,frequency);
  if(p->deadline>UINT64_MAX-interval){
   p->deadline=now;
   p->interval_remainder=0;
  }else{
   p->deadline+=interval;
  }
 }
 if(now>=p->deadline){
  /* Any missed deadline starts a fresh frame epoch. Keeping a slightly
   * overdue deadline would suppress pacing repeatedly while the scheduler
   * slowly catches up, producing an unintended burst of uncapped frames. */
  p->deadline=now;
  p->interval_remainder=0;
  return 0;
 }
 uint64_t remaining=p->deadline-now;
 long double ms=((long double)remaining*1000.0L)/(long double)frequency;
 if(ms<1.0L)return 0;
 if(ms>(long double)UINT32_MAX)return UINT32_MAX;
 return (uint32_t)ms;
}
