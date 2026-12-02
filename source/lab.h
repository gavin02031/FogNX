#ifndef FOG_LAB_H
#define FOG_LAB_H
#include "input.h"
#define FOG_W 1280
#define FOG_H 720
typedef struct {float x,y,yaw,deadzone;unsigned seen;bool killer;} FogLab;
typedef void (*FogRect)(void *,int,int,int,int,uint32_t);
void fog_lab_init(FogLab *s);
void fog_lab_step(FogLab *s,const FogGamepad *p,float dt);
void fog_lab_draw(const FogLab *s,const FogGamepad *p,FogRect draw,void *ctx);
#endif
