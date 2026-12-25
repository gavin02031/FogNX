#include <switch.h>
#include <stdio.h>
#include <sys/stat.h>
#include "lab.h"
#include "engine_input.h"
#include "runtime.h"
#ifdef FOG_GPU
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "frame_pacer.h"
typedef struct {SDL_Window *window;SDL_Renderer *renderer;int error;bool frame_open;bool vsync;bool quit_requested;FogFramePacer pacer;} Display;
static bool display_open(Display *d,FILE *log){
 SDL_SetMainReady();
 if(SDL_Init(SDL_INIT_VIDEO)!=0)goto fail;
 d->window=SDL_CreateWindow("FogNX GPU probe",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,FOG_W,FOG_H,SDL_WINDOW_FULLSCREEN);
 if(!d->window)goto fail;
 d->renderer=SDL_CreateRenderer(d->window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
 if(!d->renderer){
  char vsync_error[256];
  snprintf(vsync_error,sizeof(vsync_error),"%s",SDL_GetError());
  d->renderer=SDL_CreateRenderer(d->window,-1,SDL_RENDERER_ACCELERATED);
  if(log){fprintf(log,"vsync_renderer_fallback=%s\n",vsync_error);fflush(log);}
 }
 if(!d->renderer)goto fail;
 SDL_RendererInfo info={0};
 if(SDL_GetRendererInfo(d->renderer,&info)!=0 || !(info.flags&SDL_RENDERER_ACCELERATED))goto fail;
 if(SDL_RenderSetLogicalSize(d->renderer,FOG_W,FOG_H)!=0)goto fail;
 d->vsync=(info.flags&SDL_RENDERER_PRESENTVSYNC)!=0;
 if(log){fprintf(log,"renderer=%s flags=0x%x vsync_requested=1 vsync_selected=%d frame_cap=%s max_texture=%dx%d\n",info.name,(unsigned)info.flags,d->vsync?1:0,d->vsync?"display":"60",info.max_texture_width,info.max_texture_height);fflush(log);}
 return true;
fail:
 if(log){fprintf(log,"gpu_init_failed=%s\n",SDL_GetError());fflush(log);}
 return false;
}
static void display_close(Display *d){if(d->renderer)SDL_DestroyRenderer(d->renderer);if(d->window)SDL_DestroyWindow(d->window);SDL_Quit();}
static void pace_frame(Display *d,Uint64 frame_start){
 Uint32 delay=fog_frame_pacer_delay_ms(&d->pacer,(uint64_t)frame_start,
  (uint64_t)SDL_GetPerformanceCounter(),(uint64_t)SDL_GetPerformanceFrequency());
 if(delay)SDL_Delay(delay);
}
static void rect(void *v,int x,int y,int w,int h,uint32_t color){
 Display *d=v;if(!d->frame_open){d->error=1;return;}
 if(w<=0||h<=0)return;
 int64_t right=(int64_t)x+w,bottom=(int64_t)y+h;
 if(right<=0||bottom<=0||x>=FOG_W||y>=FOG_H)return;
 int x0=x<0?0:x,y0=y<0?0:y;
 int x1=right>FOG_W?FOG_W:(int)right,y1=bottom>FOG_H?FOG_H:(int)bottom;
 SDL_Rect r={x0,y0,x1-x0,y1-y0};
 if(SDL_SetRenderDrawColor(d->renderer,color&255,(color>>8)&255,(color>>16)&255,255)!=0 || SDL_RenderFillRect(d->renderer,&r)!=0)d->error=1;
}
static bool display_begin(Display *d){
 if(d->frame_open)return false;
 SDL_Event e;while(SDL_PollEvent(&e))if(e.type==SDL_QUIT){d->quit_requested=true;return false;}
 d->error=0;
 /* Backbuffer contents are undefined after present; engines may draw only a subset. */
 if(SDL_SetRenderDrawColor(d->renderer,0,0,0,255)!=0 || SDL_RenderClear(d->renderer)!=0)return false;
 d->frame_open=true;return true;
}
static bool display_end(Display *d,bool present){
 if(!d->frame_open)return false;
 d->frame_open=false;
 if(!present||d->error)return false;
 SDL_RenderPresent(d->renderer);return true;
}
#define LOG_PATH "sdmc:/switch/FogNX/gpu-diagnostics.txt"
#else
typedef struct {Framebuffer fb;bool created;uint32_t *pixels;size_t stride;} Display;
static bool display_open(Display *d,FILE *log){
 Result rc=framebufferCreate(&d->fb,nwindowGetDefault(),FOG_W,FOG_H,PIXEL_FORMAT_RGBA_8888,2);
 d->created=R_SUCCEEDED(rc);if(d->created)rc=framebufferMakeLinear(&d->fb);
 if(log){fprintf(log,"framebuffer_result=0x%08x\n",(unsigned)rc);fflush(log);}
 return R_SUCCEEDED(rc);
}
static void display_close(Display *d){if(d->created)framebufferClose(&d->fb);}
static void rect(void *v,int x,int y,int w,int h,uint32_t c){
 Display *d=v;if(!d->pixels)return;if(w<=0||h<=0)return;
 int64_t right=(int64_t)x+w,bottom=(int64_t)y+h;
 if(right<=0||bottom<=0||x>=FOG_W||y>=FOG_H)return;
 int x0=x<0?0:x,y0=y<0?0:y,x1=right>FOG_W?FOG_W:(int)right,y1=bottom>FOG_H?FOG_H:(int)bottom;
 for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++)d->pixels[(size_t)j*d->stride+i]=c;
}
static bool display_begin(Display *d){
 if(d->pixels)return false;
 u32 stride=0;d->pixels=framebufferBegin(&d->fb,&stride);d->stride=stride/sizeof(uint32_t);
 if(!d->pixels || d->stride<FOG_W || stride%sizeof(uint32_t)){if(d->pixels)framebufferEnd(&d->fb);d->pixels=NULL;d->stride=0;return false;}
 /* A newly acquired buffer may contain an older frame. Match GPU clear semantics. */
 for(size_t y=0;y<FOG_H;y++)for(size_t x=0;x<FOG_W;x++)d->pixels[y*d->stride+x]=0xff000000u;
 return true;
}
static bool display_end(Display *d,bool present){
 if(!d->pixels)return false;
 /* libnx requires ending every acquired buffer. On render failure, present
  * a clean black frame rather than exposing partially rendered engine data. */
 if(!present){
  for(size_t y=0;y<FOG_H;y++)for(size_t x=0;x<FOG_W;x++)d->pixels[y*d->stride+x]=0xff000000u;
 }
 framebufferEnd(&d->fb);d->pixels=NULL;d->stride=0;
 return present;
}
#define LOG_PATH "sdmc:/switch/FogNX/diagnostics.txt"
#endif
typedef struct { FogLab *lab; FogGamepad pad; } LabContext;
static bool lab_runtime_render(void *context,FogRuntimeRect draw,void *target){
 LabContext *ctx=context;
 fog_lab_draw(ctx->lab,&ctx->pad,draw,target);return true;
}
static bool draw_frame(Display *d,FogRuntime *runtime){
 if(!display_begin(d))return false;
 bool rendered=fog_runtime_render(runtime,rect,d);
 return display_end(d,rendered) && rendered;
}
static bool lab_runtime_start(void *context,uint32_t width,uint32_t height){
 return context!=NULL && width==FOG_W && height==FOG_H;
}
static bool lab_runtime_frame(void *context,const FogEngineInput *input){
 static const unsigned source_for_standard[16]={
  FOG_A,FOG_B,FOG_X,FOG_Y,FOG_L,FOG_R,FOG_ZL,FOG_ZR,
  FOG_MINUS,FOG_PLUS,FOG_LSTICK,FOG_RSTICK,FOG_UP,FOG_DOWN,FOG_LEFT,FOG_RIGHT
 };
 LabContext *ctx=context;FogLab *lab=ctx?ctx->lab:NULL;FogGamepad pad={0};
 if(!lab||!input)return false;
 pad.connected=input->connected!=0;
 for(unsigned i=0;i<16;i++){
  unsigned source=source_for_standard[i];
  pad.buttons[source]=input->buttons[i];
  if(input->held&(1u<<i))pad.buttons[source]=1.0f;
  if(input->pressed&(1u<<i))pad.pressed|=1u<<source;
  if(input->released&(1u<<i))pad.released|=1u<<source;
 }
 for(unsigned i=0;i<4;i++)pad.axes[i]=(i&1u)?-input->axes[i]:input->axes[i];
 ctx->pad=pad;
 fog_lab_step(lab,&ctx->pad,(float)input->delta_us/1000000.0f);
 return true;
}
static void lab_runtime_stop(void *context){(void)context;}
static const uint64_t nx_buttons[FOG_BUTTON_COUNT]={
 HidNpadButton_B,HidNpadButton_A,HidNpadButton_Y,HidNpadButton_X,HidNpadButton_L,HidNpadButton_R,HidNpadButton_ZL,HidNpadButton_ZR,HidNpadButton_Minus,HidNpadButton_Plus,HidNpadButton_StickL,HidNpadButton_StickR,HidNpadButton_Up,HidNpadButton_Down,HidNpadButton_Left,HidNpadButton_Right};
int main(void){
 mkdir("sdmc:/switch/FogNX",0777);FILE *log=fopen(LOG_PATH,"w");
 if(log){fprintf(log,"FogNX 0.5.0\nengine=portable_lab_adapter\ninput_abi=1\nnetwork=disabled\n");fflush(log);}
 Display d={0};if(!display_open(&d,log)){display_close(&d);if(log)fclose(log);return 1;}
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);PadState pad;padInitializeDefault(&pad);
 FogLab lab;fog_lab_init(&lab);FogGamepad gp;uint32_t previous=0;unsigned frames=0,report_frames=0;
 FogRuntime runtime={0};LabContext ctx={.lab=&lab};
 const FogRuntimeAdapter adapter={FOG_RUNTIME_ABI,sizeof(FogRuntimeAdapter),
  FOG_RUNTIME_CAP_INPUT|FOG_RUNTIME_CAP_FRAME_LIFECYCLE|FOG_RUNTIME_CAP_RENDER,&ctx,
  lab_runtime_start,lab_runtime_frame,lab_runtime_stop,lab_runtime_render};
 if(!fog_runtime_start(&runtime,&adapter,
   FOG_RUNTIME_CAP_INPUT|FOG_RUNTIME_CAP_FRAME_LIFECYCLE|FOG_RUNTIME_CAP_RENDER,FOG_W,FOG_H)){
  if(log){fprintf(log,"runtime_start=failed\n");fflush(log);}
  display_close(&d);if(log)fclose(log);return 1;
 }
 uint64_t last=armGetSystemTick(),report=last;double hz=(double)armGetSystemTickFreq();bool ok=true;const char *exit_reason="normal";
 while(appletMainLoop()){
#ifdef FOG_GPU
 Uint64 frame_start=SDL_GetPerformanceCounter();
#endif
 uint64_t now=armGetSystemTick();float dt=(float)((now-last)/hz);last=now;
 padUpdate(&pad);uint64_t held=padGetButtons(&pad);
 if((held&(HidNpadButton_Plus|HidNpadButton_Minus))==(HidNpadButton_Plus|HidNpadButton_Minus))break;
 HidAnalogStickState l=padGetStickPos(&pad,0),r=padGetStickPos(&pad,1);
 FogRawPad raw={.lx=l.x,.ly=l.y,.rx=r.x,.ry=r.y,.connected=padIsConnected(&pad)};
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++)if(held&nx_buttons[i])raw.buttons|=1u<<i;
 fog_map_pad(&raw,previous,lab.deadzone,&gp);previous=raw.connected?raw.buttons:0;
 FogEngineInput engine_input;fog_engine_input(&engine_input,&gp,frames,dt);
 if(!fog_runtime_frame(&runtime,&engine_input)){ok=false;exit_reason="runtime_frame_failed";break;}
 if(!draw_frame(&d,&runtime)){
#ifdef FOG_GPU
  if(d.quit_requested){exit_reason="window_quit";break;}
#endif
  ok=false;exit_reason="display_frame_failed";break;
 }
#ifdef FOG_GPU
 if(!d.vsync)pace_frame(&d,frame_start);
#endif
 frames++;report_frames++;
 if(log&&(now-report)/hz>=5.0){fprintf(log,"present_loop_fps=%.2f seen=0x%04x deadzone=%.2f connected=%d input_sequence=%u input_held=0x%04x\n",report_frames*hz/(now-report),lab.seen,lab.deadzone,gp.connected,engine_input.sequence,engine_input.held);fflush(log);report=now;report_frames=0;}
 }
 fog_runtime_stop(&runtime);display_close(&d);if(log){fprintf(log,"exit=%s frames=%u seen=0x%04x\n",exit_reason,frames,lab.seen);fclose(log);}return ok?0:1;
}
