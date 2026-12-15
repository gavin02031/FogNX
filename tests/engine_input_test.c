#include "engine_input.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void){
 /* Source enum order is Switch-native; packet order is W3C Standard Gamepad. */
 static const unsigned source_for_standard[16]={
  FOG_A,FOG_B,FOG_X,FOG_Y,FOG_L,FOG_R,FOG_ZL,FOG_ZR,
  FOG_MINUS,FOG_PLUS,FOG_LSTICK,FOG_RSTICK,FOG_UP,FOG_DOWN,FOG_LEFT,FOG_RIGHT
 };
 FogGamepad p;FogEngineInput e;
 for(unsigned standard=0;standard<16;standard++){
  unsigned source=source_for_standard[standard];
  p=(FogGamepad){.connected=true,.pressed=1u<<source};
  p.buttons[source]=1;
  fog_engine_input(&e,&p,9,.016f);
  assert(e.held==(1u<<standard)&&e.pressed==(1u<<standard));
  assert(e.buttons[standard]==1&&e.abi_version==1&&e.byte_size==sizeof(e));
  assert(e.sequence==9&&e.delta_us==16000&&e.buttons[16]==0);
 }
 /* Native libnx Y is positive-up; the standard Gamepad ABI is positive-down. */
 p=(FogGamepad){.connected=true,.axes={.25f,.75f,-.5f,-1.0f}};
 fog_engine_input(&e,&p,10,.016f);
 assert(e.axes[0]==.25f&&e.axes[1]==-.75f&&e.axes[2]==-.5f&&e.axes[3]==1.0f);
 p=(FogGamepad){.connected=true,.buttons={[FOG_ZL]=.65f,[FOG_ZR]=1.4f},.axes={2,-2,NAN,INFINITY}};
 fog_engine_input(&e,&p,11,10);
 assert(e.buttons[6]==.65f&&e.buttons[7]==1);
 assert(e.axes[0]==1&&e.axes[1]==1&&e.axes[2]==0&&e.axes[3]==0&&e.delta_us==50000);
 p=(FogGamepad){.connected=false,.released=1u<<FOG_B,.buttons={[FOG_B]=1}};
 fog_engine_input(&e,&p,12,NAN);
 assert(!e.connected&&!e.held&&!e.pressed&&e.released==(1u<<1)&&e.delta_us==0&&e.axes[0]==0);
 fog_engine_input(&e,NULL,13,-1);
 assert(!e.connected&&!e.held&&!e.pressed&&!e.released&&e.sequence==13);
 for(unsigned i=0;i<4;i++)assert(e.axes[i]==0);
 for(unsigned i=0;i<FOG_INPUT_BUTTONS;i++)assert(e.buttons[i]==0);
 /* A missing destination is a safe no-op, matching fog_map_pad's contract. */
 fog_engine_input(NULL,&p,14,.016f);
 puts("PASS: W3C mapping, polarity, edges, disconnect, null endpoints and clamping");
}
