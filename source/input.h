#ifndef FOGNX_INPUT_H
#define FOGNX_INPUT_H
#include <stdint.h>
#include <stdbool.h>
enum FogButton { FOG_B, FOG_A, FOG_Y, FOG_X, FOG_L, FOG_R, FOG_ZL, FOG_ZR, FOG_MINUS, FOG_PLUS, FOG_LSTICK, FOG_RSTICK, FOG_UP, FOG_DOWN, FOG_LEFT, FOG_RIGHT, FOG_BUTTON_COUNT };
typedef struct { uint32_t buttons; int32_t lx,ly,rx,ry; bool connected; } FogRawPad;
typedef struct { float axes[4]; float buttons[17]; uint32_t pressed, released; bool connected; } FogGamepad;
void fog_map_pad(const FogRawPad *raw, uint32_t previous, float deadzone, FogGamepad *out);
#endif
