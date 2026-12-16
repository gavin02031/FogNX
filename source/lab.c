#include "lab.h"
#include <math.h>
static float clamp(float v,float lo,float hi){return fmaxf(lo,fminf(v,hi));}
static uint32_t rgb(unsigned r,unsigned g,unsigned b){return 0xff000000u|(b<<16)|(g<<8)|r;}
void fog_lab_init(FogLab *s){if(!s)return;*s=(FogLab){.x=640,.y=345,.deadzone=.15f};}
void fog_lab_step(FogLab *s,const FogGamepad *p,float dt){
 /* Public runtime boundary: absent state/input is a no-op, never a crash. */
 if(!s||!p)return;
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
/* Compact original 5x7 diagnostic font shared by both renderers. */
static const unsigned char glyphs[37][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14},{0,0,0,0,0,0,4}};
static void label(FogRect r,void *ctx,int x,int y,int scale,const char *s,uint32_t color){
 for(;*s;s++,x+=6*scale){
 int k=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':*s=='.'?36:-1;
 if(k<0)continue;
 for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(glyphs[k][j]&(16>>i))r(ctx,x+i*scale,y+j*scale,scale,scale,color);
 }
}
void fog_lab_draw(const FogLab *s,const FogGamepad *g,FogRect r,void *c){
 /* A missing renderer callback or model/input must not dereference state. */
 if(!s||!g||!r)return;
 uint32_t accent=s->killer?rgb(212,68,77):rgb(96,190,160),ink=rgb(222,226,230);
 r(c,0,0,FOG_W,FOG_H,rgb(15,19,23));
 r(c,0,0,FOG_W,92,rgb(24,30,36));
 label(r,c,32,25,3,s->killer?"KILLER":"SURVIVOR",accent);
 label(r,c,440,25,3,"FOGNX 0.5.0",ink);
 label(r,c,810,25,2,g->connected?"PAD CONNECTED":"NO CONTROLLER",ink);
 label(r,c,32,61,2,"DEADZONE",ink);
 r(c,180,58,(int)(s->deadzone*500)+1,16,accent);
 r(c,1100,28,80,36,g->connected?accent:rgb(100,100,100));
 for(int x=40;x<FOG_W;x+=80)r(c,x,100,1,440,rgb(32,40,45));
 for(int y=100;y<540;y+=80)r(c,0,y,FOG_W,1,rgb(32,40,45));
 int x=(int)s->x,y=(int)s->y;
 r(c,x-18,y-18,36,36,accent);
 for(int k=0;k<70;k+=3)r(c,x+(int)(cosf(s->yaw)*k)-2,y+(int)(sinf(s->yaw)*k)-2,5,5,ink);
 r(c,0,540,FOG_W,180,rgb(24,30,36));
 static const char *names[]={"B","A","Y","X","L","R","ZL","ZR","MINUS","PLUS","L3","R3","UP","DOWN","LEFT","RIGHT"};
 for(unsigned i=0;i<FOG_BUTTON_COUNT;i++){
 int bx=32+(int)(i%8)*156,by=550+(int)(i/8)*55;
 r(c,bx,by,146,45,g->buttons[i]>.5f?accent:rgb(43,51,59));
 label(r,c,bx+8,by+11,2,names[i],g->buttons[i]>.5f?rgb(15,19,23):ink);
 if(s->seen&(1u<<i))r(c,bx+126,by+10,9,9,ink);
 }
 label(r,c,32,676,2,"X ROLE   UP DOWN DEADZONE   PLUS MINUS EXIT",ink);
}
