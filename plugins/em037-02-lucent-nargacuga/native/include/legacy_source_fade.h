/* MH3GHD JP v96: 0255941C, 02568D74, 02567648. Independent of spikes. */
#ifndef LUCENT_SOURCE_FADE_H
#define LUCENT_SOURCE_FADE_H
#include "legacy_math.h"
#include <stdint.h>
typedef struct SourceFade {float alpha,remaining;uint32_t active;} SourceFade;
static void sf_set(SourceFade*s,unsigned active,float duration,unsigned rage){
 s->active=active;
 if(active)s->remaining=duration*(rage==1?0x1.aaaaaap-1f:1.f);
}
static void sf_request(SourceFade*s,unsigned cat,float dt){
 if(cat!=10)return;
 s->active=0; /* Stop preserves remaining; continuous category10 clears it. */
 s->alpha=fminf(1.f,fmaf(1.f/15.f,dt,s->alpha));
}
static void sf_update(SourceFade*s,float dt,unsigned cat,unsigned action){
 if(cat==11||cat==14||(cat==12&&action==255))return;
 if(cat==10){s->active=0;s->remaining=0;}
 if(s->active){
  if(s->alpha>0)s->alpha=fmaxf(0.f,fmaf(-1.f/20.f,dt,s->alpha));
  s->remaining-=dt;
  if(s->remaining<0){s->remaining=0;s->active=0;}
 }else if(s->alpha<1)s->alpha=fminf(1.f,fmaf(1.f/15.f,dt,s->alpha));
}
/* GU B10D04..B10D9C: compare bits9..12, reference14..21, enable8.
 * Source 025B17F4 uses bits19..22,10..17,23 respectively. Other bits untouched.
 * Source keeps blend state and diffuse RGB; it does NOT substitute a shader. */
#define SF_MATERIAL_MASK ((15u<<9)|(255u<<14))
static uint32_t sf_material_flags(uint32_t flags,float alpha){
 unsigned ref=(flags>>14)&255,mode=(flags>>9)&15,enabled=(flags>>8)&1;
 unsigned a=(unsigned)(fminf(1.f,fmaxf(0.f,alpha))*255.f);
 if(a<=ref){ref=a;mode=enabled?6:7;}else if(!enabled)mode=7;
 return (flags&~SF_MATERIAL_MASK)|(mode<<9)|(ref<<14);
}
#endif
