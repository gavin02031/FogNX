#ifndef FOG_FRAME_PACER_H
#define FOG_FRAME_PACER_H
#include <stdint.h>
typedef struct {
 uint64_t deadline;
 uint64_t frequency;
} FogFramePacer;
/* Schedule against an absolute 60 Hz timeline. Returns whole milliseconds
 * to sleep; fractional milliseconds carry forward through the deadline. */
uint32_t fog_frame_pacer_delay_ms(FogFramePacer *p,uint64_t frame_start,
 uint64_t now,uint64_t frequency);
#endif
