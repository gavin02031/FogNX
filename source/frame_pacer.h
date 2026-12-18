#ifndef FOG_FRAME_PACER_H
#define FOG_FRAME_PACER_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
 uint64_t deadline;
 uint64_t frequency;
 uint64_t last_frame_start;
 uint32_t interval_remainder;
 bool initialized;
} FogFramePacer;
/* Schedule against an exact rational 60 Hz timeline. Fractional counter
 * ticks are carried between intervals; returned sleep is whole milliseconds.
 * Frequencies below 60 ticks/second disable pacing because they cannot
 * represent 60 distinct deadlines per second. Backward/inconsistent counter
 * samples reset the timeline and never produce a potentially huge sleep. */
uint32_t fog_frame_pacer_delay_ms(FogFramePacer *p,uint64_t frame_start,
 uint64_t now,uint64_t frequency);
#endif
