/* JP96 underwater phase controller. No GU/source ammo identity, camera,
 * input producer, inventory, damage or projectile consumer is selected here.
 * The caller supplies effective motion parameters and consumes events once.
 * In particular GU-only/internal ammunition follows exactly the same stages. */
#ifndef WATER_LBG_PHASE_H
#define WATER_LBG_PHASE_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "../build/weapon-lightbowgun/motion-development/water_lbg_data.h"
typedef struct {
 unsigned shots,recovery,reload_class;
 float scale,prefire_ticks;
} WaterLbgMotionParameters;
static inline float water_lbg_reload_rate(unsigned cls) {
 return cls==0?1.25f:cls==1?1.f:.75f;
}
typedef struct {
 uint8_t request,phase,variant,reload_class;
 unsigned remaining;
 bool active,spent,rapid,draw,all_reload,prefire;
 uint16_t logical,history;
 float rate,timer,shot_scale;
 uint8_t recovery;
 uint32_t cancel_table;
} WaterLbgPhase;
typedef struct {
 bool play,emit,camera_shot,first_in_round,consume_loaded,consume_carry,reload,reload_all,finished,table_changed;
 uint16_t logical,paired_first,paired_second;
 uint8_t start,blend;
 uint8_t next_request;
 float scale,rate;
 uint32_t table;
} WaterLbgStep;
static inline bool water_lbg_is_shot(unsigned request) {
 return (request>=45 && request<=58) || request==76 || request==78 || request==80;
}
static inline float water_lbg_all_reload_rate(unsigned cls) {
 static const float rates[]={.7f,.56f,.42000001668930054f};return rates[cls];
}
static inline void water_lbg_shot_motion(WaterLbgPhase *a,WaterLbgStep *e) {
 static const uint16_t body[]={1154,1150,1157,1154,1150,1157};
 a->logical=body[a->variant];a->phase=2;
 e->play=true;e->logical=a->logical;
 e->paired_first=a->logical+1;e->paired_second=a->logical+2;
}
static inline void water_lbg_shot_table(WaterLbgPhase *a,WaterLbgStep *e) {
 static const uint32_t table[]={0x102a6a5c,0x102a6b1c,0x102a6bdc};
 a->cancel_table=table[a->variant%3];e->table_changed=true;e->table=a->cancel_table;
}
/* JP2857214 shots, 285941C prefire and 41..44/81 reload/empty owners. */
static inline bool water_lbg_phase_begin(WaterLbgPhase *a,unsigned request,
 const WaterLbgMotionParameters *p,WaterLbgStep *e) {
 memset(e,0,sizeof *e);
 bool shot=water_lbg_is_shot(request);
 bool prefire=request==75 || request==77 || request==79;
 if(!(shot || prefire || (request>=40 && request<=44) || request==81))return false;
 WaterLbgShotRecipe recipe=water_lbg_shot_recipes[request];
 if(shot && (!recipe.water || recipe.variant>=6))return false;
 *a=(WaterLbgPhase){.request=request,.active=true,.rate=1,.reload_class=p->reload_class,
  .shot_scale=p->scale,.recovery=p->recovery};
 e->rate=1;
 if(request==40) {
  a->phase=1;a->logical=1162;a->cancel_table=0x102a701c;
  e->play=true;e->logical=1162;e->blend=4;
  e->table_changed=true;e->table=a->cancel_table;
 } else if(shot) {
  a->variant=recipe.variant;a->draw=recipe.draw!=0;
  a->rapid=recipe.rapid!=0;
  a->remaining=a->rapid && p->shots?p->shots-1:0;
  if(a->draw){a->phase=1;a->logical=1184;e->play=true;e->logical=1184;}
  else water_lbg_shot_motion(a,e);
  if(!a->rapid)water_lbg_shot_table(a,e);
 } else if(prefire) {
  a->prefire=true;a->phase=1;a->variant=(request-75)/2;a->logical=1050;
  a->timer=p->prefire_ticks;
  e->play=true;e->logical=1050;e->paired_first=1080;e->paired_second=1081;
 } else if(request==41 || request==81) {
  a->phase=1;a->logical=1153;a->rate=water_lbg_reload_rate(p->reload_class);
  e->play=true;e->logical=1153;e->rate=a->rate;
  e->paired_first=1163;e->paired_second=1164;
  if(request==81){a->all_reload=true;a->rate=water_lbg_all_reload_rate(p->reload_class);e->rate=a->rate;e->reload_all=true;}
  e->reload=true;
 } else if(request==42 || request==43) {
  a->phase=1;a->draw=true;a->logical=request==42?1181:1182;
  e->play=true;e->logical=a->logical;e->blend=4;e->reload=true;
 } else {
  a->phase=1;a->logical=1161;e->play=true;e->logical=1161;
  e->paired_first=1165;e->paired_second=1166;
 }
 return true;
}
static inline void water_lbg_phase_cancel(WaterLbgPhase *a) {
 a->active=false;a->remaining=0;a->cancel_table=0;
 /* No inventory refund, no destruction of already submitted projectiles. */
}
static inline WaterLbgStep water_lbg_phase_step(WaterLbgPhase *a,float previous,
 float frame,bool complete,float source_tick) {
 WaterLbgStep e={.rate=a->rate};
 if(!a->active)return e;
 if(a->prefire) {
  a->timer-=source_tick;
  if((int)a->timer<=0){e.next_request=(uint8_t)(76+a->variant*2);a->active=false;}
 } else if(water_lbg_is_shot(a->request)) {
  if(a->phase==1) {
   if(complete){water_lbg_shot_motion(a,&e);e.start=2;}
   return e;
  }
  if(a->phase==2 && previous<4 && frame>=4) {
   a->phase=3;e.emit=true;e.camera_shot=true;e.scale=a->rapid?a->shot_scale:1.f;
   e.first_in_round=!a->spent;a->spent=true;
  }
  /* JP checks end-of-motion before considering another rapid shot. */
  if(complete){a->active=false;e.finished=true;return e;}
  float threshold=a->rapid && a->recovery==3?34.f:26.f;
  if(a->remaining && frame>=threshold) {
   unsigned recovery=a->recovery;
   a->variant=recovery==1?0:(recovery==2 || recovery==3)?1:2;
   a->remaining--;
   if(a->remaining)a->variant=0;
   else if(a->rapid)water_lbg_shot_table(a,&e);
   a->history=(uint16_t)((a->history<<1)|((a->history>>15)&1));
   water_lbg_shot_motion(a,&e);
  }
 } else if((a->request==42 || a->request==43) && a->phase==1) {
  if(complete) {
   a->phase=2;a->logical=1153;a->rate=water_lbg_reload_rate(a->reload_class);
   e.play=true;e.logical=1153;e.start=30;e.rate=a->rate;
   e.paired_first=1163;e.paired_second=1164;
  }
 } else if(complete){a->active=false;e.finished=true;}
 else if(a->all_reload && frame>=68){a->rate=water_lbg_reload_rate(a->reload_class);e.rate=a->rate;}
 return e;
}
#endif
