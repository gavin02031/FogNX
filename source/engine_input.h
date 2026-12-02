#ifndef FOG_ENGINE_INPUT_H
#define FOG_ENGINE_INPUT_H
#include "input.h"
#define FOG_INPUT_ABI 1u
#define FOG_INPUT_BUTTONS 17u
/* Internal portable ABI, NOT a claim about the revival's private engine interface.
 * Standard Gamepad indices: bottom/right/left/top face positions, bumpers,
 * triggers, select/start, stick clicks, up/down/left/right, guide (unavailable).
 * Axes: LX, LY, RX, RY; positive right/down. No struct serialization across network.
 */
typedef struct {
 uint32_t abi_version, byte_size, sequence, delta_us;
 uint32_t held, pressed, released, connected;
 float axes[4];
 float buttons[FOG_INPUT_BUTTONS];
} FogEngineInput;
void fog_engine_input(FogEngineInput *out,const FogGamepad *pad,uint32_t sequence,float dt);
#endif
