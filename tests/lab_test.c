#include "lab.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void count_rect(void *v,int x,int y,int w,int h,uint32_t color){
 (void)x;(void)y;(void)color;assert(w>0 && h>0);(*(unsigned*)v)++;
}
int main(void){
 FogRawPad p={.connected=true};FogGamepad g;
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++){
 p.buttons=1u<<i;fog_map_pad(&p,0,.15f,&g);assert(g.pressed==p.buttons && g.buttons[i]==1);
 fog_map_pad(&p,p.buttons,.15f,&g);assert(g.pressed==0);
 p.buttons=0;fog_map_pad(&p,1u<<i,.15f,&g);assert(g.released==1u<<i);
 }
 p.lx=1000;p.ly=-1000;fog_map_pad(&p,0,.15f,&g);assert(g.axes[0]==0 && g.axes[1]==0);
 p.connected=false;p.buttons=1;fog_map_pad(&p,1,.15f,&g);assert(!g.connected && g.released==1 && g.axes[0]==0 && g.buttons[0]==0);
 /* A missing HID sample must clear held controls and release prior buttons. */
 fog_map_pad(NULL,(1u<<FOG_A)|(1u<<FOG_ZR),.15f,&g);
 assert(!g.connected&&!g.pressed&&g.released==((1u<<FOG_A)|(1u<<FOG_ZR)));
 for(unsigned i=0;i<4;i++)assert(g.axes[i]==0);
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++)assert(g.buttons[i]==0);
 fog_map_pad(NULL,0,.15f,&g);assert(!g.connected&&!g.released);
 fog_map_pad(&p,0,.15f,NULL);
 p.connected=true;p.buttons=0;p.lx=5000;p.ly=0;fog_map_pad(&p,0,NAN,&g);assert(isfinite(g.axes[0]));
 /* libnx raw Y is positive-down; FogGamepad is normalized positive-up. */
 p.lx=0;p.ly=-32767;fog_map_pad(&p,0,.15f,&g);assert(g.axes[0]==0 && g.axes[1]>.999f);
 p.ly=32767;fog_map_pad(&p,0,.15f,&g);assert(g.axes[1]<-.999f);
 p.lx=32767;p.ly=0;fog_map_pad(&p,0,.15f,&g);assert(g.axes[0]>.999f && g.axes[1]==0);
 p.lx=-32768;p.ly=0;fog_map_pad(&p,0,.15f,&g);assert(g.axes[0]<-.999f && g.axes[1]==0);
 /* Full deadzone must mute both cardinal and diagonal input on both sticks,
  * while preserving digital buttons. */
 p.buttons=1u<<FOG_A;p.lx=32767;p.ly=-32767;p.rx=-32768;p.ry=32767;
 fog_map_pad(&p,0,1.0f,&g);
 assert(g.axes[0]==0 && g.axes[1]==0 && g.axes[2]==0 && g.axes[3]==0);
 assert(g.buttons[FOG_A]==1.0f && g.pressed==(1u<<FOG_A));
 fog_map_pad(&p,0,2.0f,&g);assert(g.axes[0]==0 && g.axes[1]==0 && g.axes[2]==0 && g.axes[3]==0);
 p.buttons=0;p.lx=0;p.ly=0;p.rx=0;p.ry=0;fog_map_pad(&p,0,.15f,&g);assert(g.axes[0]==0 && g.axes[1]==0);
 p.lx=32767;p.ly=32767;fog_map_pad(&p,0,.15f,&g);assert(fabsf(g.axes[0]-.70710678f)<.0001f);
 FogLab l;fog_lab_init(&l);fog_lab_step(&l,&g,.05f);assert(l.x>640 && l.y<345);
 g.pressed=1u<<FOG_X;fog_lab_step(&l,&g,0);assert(l.killer);
 g.pressed=1u<<FOG_UP;for(int i=0;i<30;i++)fog_lab_step(&l,&g,.05f);assert(fabsf(l.deadzone-.4f)<.001f);
 g.connected=false;float x=l.x;fog_lab_step(&l,&g,.05f);assert(l.x==x);
 unsigned n=0;fog_lab_draw(&l,&g,count_rect,&n);assert(n>40);
 /* Public model/render boundaries are safe on absent dependencies. */
 float stable_x=l.x,stable_y=l.y;fog_lab_step(NULL,&g,.016f);fog_lab_step(&l,NULL,.016f);
 assert(l.x==stable_x && l.y==stable_y);
 fog_lab_init(NULL);
 fog_lab_draw(NULL,&g,count_rect,&n);fog_lab_draw(&l,NULL,count_rect,&n);
 fog_lab_draw(&l,&g,NULL,&n);assert(n>40);
 puts("PASS: mapping, edges, missing HID sample, radial clamp, full deadzone, null-safe model/render boundaries, simulation, role, disconnect and render commands");
}
