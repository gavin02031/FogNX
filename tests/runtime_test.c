#include "runtime.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

typedef struct { unsigned starts, frames, stops; uint32_t width, height, sequence; bool fail_frame; } Probe;
static bool start(void *ctx,uint32_t w,uint32_t h){Probe*p=ctx;p->starts++;p->width=w;p->height=h;return true;}
static bool frame(void *ctx,const FogEngineInput*in){Probe*p=ctx;p->frames++;p->sequence=in->sequence;return !p->fail_frame;}
static void stop(void *ctx){((Probe*)ctx)->stops++;}

int main(void){
 Probe p={0};
 FogRuntimeAdapter a={FOG_RUNTIME_ABI,sizeof(a),
  FOG_RUNTIME_CAP_INPUT|FOG_RUNTIME_CAP_FRAME_LIFECYCLE,&p,start,frame,stop};
 FogRuntime r={0};
 assert(!fog_runtime_start(&r,&a,1u<<2,1280,720));
 assert(!r.started&&!p.starts);
 a.capabilities|=1u<<2;
 assert(!fog_runtime_start(&r,&a,0,1280,720));
 assert(!r.started&&!p.starts);
 a.capabilities&=~(1u<<2);
 assert(!fog_runtime_start(&r,&a,0,0,720));
 assert(!p.starts);
 assert(fog_runtime_start(&r,&a,FOG_RUNTIME_CAP_INPUT|FOG_RUNTIME_CAP_FRAME_LIFECYCLE,1280,720));
 assert(r.started&&p.starts==1&&p.width==1280&&p.height==720);
 assert(!fog_runtime_start(&r,&a,0,1280,720));
 assert(r.started&&p.starts==1);
 FogEngineInput in={.abi_version=FOG_INPUT_ABI,.byte_size=sizeof(in),.sequence=42,.delta_us=16667,.connected=1};
 in.axes[0]=.5f;in.buttons[0]=1;
 assert(fog_runtime_frame(&r,&in)&&p.frames==1&&p.sequence==42);
 /* A press must be held in the same sample; release must not be held. */
 FogEngineInput edge=in;edge.held=1;edge.pressed=1;
 assert(fog_runtime_frame(&r,&edge)&&p.frames==2);
 edge=in;edge.pressed=1;
 assert(!fog_runtime_frame(&r,&edge));
 edge=in;edge.held=1;edge.released=1;
 assert(!fog_runtime_frame(&r,&edge));
 /* A disconnected controller may emit release edges, but no live state. */
 edge=(FogEngineInput){.abi_version=FOG_INPUT_ABI,.byte_size=sizeof(edge),
  .delta_us=16667,.released=1,.connected=0};
 assert(fog_runtime_frame(&r,&edge)&&p.frames==3);
 edge.axes[0]=.01f;
 assert(!fog_runtime_frame(&r,&edge));
 edge.axes[0]=0;edge.buttons[0]=.01f;
 assert(!fog_runtime_frame(&r,&edge));
 p.fail_frame=true;
 assert(!fog_runtime_frame(&r,&in)&&p.frames==4);
 p.fail_frame=false;
 FogEngineInput bad=in;bad.byte_size--;
 assert(!fog_runtime_frame(&r,&bad)&&p.frames==4);
 bad=in;bad.axes[1]=2;
 assert(!fog_runtime_frame(&r,&bad));
 bad=in;bad.buttons[16]=NAN;
 assert(!fog_runtime_frame(&r,&bad));
 bad=in;bad.delta_us=50001;
 assert(!fog_runtime_frame(&r,&bad));
 fog_runtime_stop(&r);fog_runtime_stop(&r);
 assert(!r.started&&!r.adapter&&p.stops==1);
 assert(!fog_runtime_frame(&r,&in));
 a.abi_version++;
 assert(!fog_runtime_start(&r,&a,0,1280,720));
 puts("PASS: runtime ABI negotiation, capability gates, input edge/disconnect invariants, engine frame failure propagation and shutdown");
}
