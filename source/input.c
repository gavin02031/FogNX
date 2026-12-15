#include "input.h"
#include <math.h>
#include <string.h>
static float clamp(float x,float low,float high){return x<low?low:x>high?high:x;}
static void stick(int32_t x,int32_t y,float dz,float *a,float *b){
 float u=clamp(x/32767.0f,-1,1),v=clamp(-(float)y/32767.0f,-1,1);
 float len=sqrtf(u*u+v*v);
 if(len<=dz || len==0){*a=*b=0;return;}
 float mag=(fminf(len,1)-dz)/(1-dz);
 *a=u/len*mag; *b=v/len*mag;
}
void fog_map_pad(const FogRawPad *raw,uint32_t previous,float deadzone,FogGamepad *out){
 if(!out)return;
 memset(out,0,sizeof(*out));
 const uint32_t mask=(1u<<FOG_BUTTON_COUNT)-1u;
 /* A missing HID sample is a disconnect: clear held state and emit releases. */
 if(!raw){out->released=previous&mask;return;}
 out->connected=raw->connected;
 uint32_t now=raw->connected?(raw->buttons&mask):0;
 out->pressed=now&~previous;out->released=(previous&mask)&~now;
 if(!raw->connected)return;
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++)out->buttons[i]=(now&(1u<<i))?1.0f:0.0f;
 /* A full-scale deadzone is an explicit analog mute. Return before radial
  * rescaling: diagonal input can have length > 1 and would otherwise divide
  * by zero when dz == 1. Digital buttons remain available. */
 float dz=isfinite(deadzone)?clamp(deadzone,0,1):.15f;
 if(dz>=1.0f)return;
 stick(raw->lx,raw->ly,dz,&out->axes[0],&out->axes[1]);
 stick(raw->rx,raw->ry,dz,&out->axes[2],&out->axes[3]);
}
