#include "engine_input.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void){
 FogGamepad p={.connected=true};FogEngineInput e;
 for(unsigned i=0;i<16;i++){
 p=(FogGamepad){.connected=true,.pressed=1u<<i};p.buttons[i]=1;
 fog_engine_input(&e,&p,9,.016f);
 assert(e.held==(1u<<i)&&e.pressed==(1u<<i)&&e.buttons[i]==1);
 assert(e.abi_version==1&&e.byte_size==sizeof(e)&&e.sequence==9&&e.delta_us==16000);
 assert(e.buttons[16]==0);
 }
 p=(FogGamepad){.connected=true,.axes={2,-2,NAN,INFINITY}};
 fog_engine_input(&e,&p,10,10);
 assert(e.axes[0]==1&&e.axes[1]==-1&&e.axes[2]==0&&e.axes[3]==0&&e.delta_us==50000);
 p.connected=false;p.released=1u<<FOG_B;p.buttons[0]=1;
 fog_engine_input(&e,&p,11,NAN);
 assert(!e.connected&&!e.held&&!e.pressed&&e.released==1&&e.delta_us==0&&e.axes[0]==0);
 fog_engine_input(&e,NULL,12,-1);assert(!e.connected&&!e.held&&e.sequence==12);
 puts("PASS: versioned engine input, standard mapping, disconnect, clamping");
}
