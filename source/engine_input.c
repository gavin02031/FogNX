#include "engine_input.h"
#include <math.h>
#include <string.h>
static float bounded(float x,float lo,float hi){return isfinite(x)?fmaxf(lo,fminf(x,hi)):0;}
void fog_engine_input(FogEngineInput *out,const FogGamepad *pad,uint32_t sequence,float dt){
 if(!out)return;
 memset(out,0,sizeof(*out));
 out->abi_version=FOG_INPUT_ABI;out->byte_size=sizeof(*out);out->sequence=sequence;
 out->delta_us=(uint32_t)(bounded(dt,0,.05f)*1000000.f+.5f);
 if(!pad)return;
 /* W3C Standard Gamepad order: A, B, X, Y, LB, RB, LT, RT,
  * Back, Start, L3, R3, D-pad up/down/left/right, Guide.
  * FogNX's native enum follows the Switch silk-screen names/order,
  * so keep this translation explicit rather than relying on enum values.
  */
 static const unsigned map[16]={FOG_A,FOG_B,FOG_X,FOG_Y,FOG_L,FOG_R,FOG_ZL,FOG_ZR,FOG_MINUS,FOG_PLUS,FOG_LSTICK,FOG_RSTICK,FOG_UP,FOG_DOWN,FOG_LEFT,FOG_RIGHT};
 out->connected=pad->connected?1u:0u;
 for(unsigned i=0;i<16;i++){
  unsigned b=map[i];uint32_t bit=1u<<b;
  if(pad->connected){
   out->buttons[i]=bounded(pad->buttons[b],0,1);
   if(out->buttons[i]>.5f)out->held|=1u<<i;
   if(pad->pressed&bit)out->pressed|=1u<<i;
  }
  if(pad->released&bit)out->released|=1u<<i;
 }
 /* Native libnx mapping is positive-up for stick Y; W3C Gamepad is
  * positive-down. Convert both sticks at this ABI boundary.
  */
 if(pad->connected)for(unsigned i=0;i<4;i++){
  float axis=bounded(pad->axes[i],-1,1);
  out->axes[i]=(i&1u)?-axis:axis;
 }
}
