#include "lab.h"
#include <math.h>
static float clamp(float v,float lo,float hi){return fmaxf(lo,fminf(v,hi));}
static uint32_t rgb(unsigned r,unsigned g,unsigned b){return 0xff000000u|(b<<16)|(g<<8)|r;}
void fog_lab_init(FogLab *s){*s=(FogLab){.x=640,.y=345,.deadzone=.15f};}
void fog_lab_step(FogLab *s,const FogGamepad *p,float dt){
 dt=isfinite(dt)?clamp(dt,0,.05f):0;
 if(!p->connected)return;
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++)if(p->buttons[i]>.5f)s->seen|=1u<<i;
 if(p->pressed&(1u<<FOG_X))s->killer=!s->killer;
 if(p->pressed&(1u<<FOG_UP))s->deadzone=clamp(s->deadzone+.05f,0,.4f);
 if(p->pressed&(1u<<FOG_DOWN))s->deadzone=clamp(s->deadzone-.05f,0,.4f);
 float speed=p->buttons[FOG_L]>.5f?400:220;
 s->x=clamp(s->x+p->axes[0]*speed*dt,52,FOG_W-52);
 s->y=clamp(s->y+p->axes[1]*speed*dt,120,510);
 s->yaw=remainderf(s->yaw+p->axes[2]*2.8f*dt,6.2831853f);
}
void fog_lab_draw(const FogLab *s,const FogGamepad *g,FogRect r,void *c){
 uint32_t accent=s->killer?rgb(212,68,77):rgb(96,190,160),ink=rgb(222,226,230);
 r(c,0,0,FOG_W,FOG_H,rgb(15,19,23));
 r(c,0,0,FOG_W,92,rgb(24,30,36));
 r(c,32,28,120,36,accent);
 r(c,180,28,(int)(s->deadzone*500)+1,36,ink);
 r(c,1100,28,80,36,g->connected?accent:rgb(100,100,100));
 for(int x=40;x<FOG_W;x+=80)r(c,x,100,1,440,rgb(32,40,45));
 for(int y=100;y<540;y+=80)r(c,0,y,FOG_W,1,rgb(32,40,45));
 int x=(int)s->x,y=(int)s->y;
 r(c,x-18,y-18,36,36,accent);
 for(int k=0;k<70;k+=3)r(c,x+(int)(cosf(s->yaw)*k)-2,y+(int)(sinf(s->yaw)*k)-2,5,5,ink);
 r(c,0,540,FOG_W,180,rgb(24,30,36));
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++){
 int bx=32+(int)(i%8)*156,by=570+(int)(i/8)*55;
 r(c,bx,by,146,45,g->buttons[i]>.5f?accent:rgb(43,51,59));
 if(s->seen&(1u<<i))r(c,bx+126,by+10,9,9,ink);
 }
}
