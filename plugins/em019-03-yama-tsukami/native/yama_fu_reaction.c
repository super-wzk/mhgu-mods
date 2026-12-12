/* FU em58 reaction decision and policy-8 part accumulation.
 * Development core, NOT wired into GU dispatch. No native pointers or HP writes.
 * Event production, task multipliers, animation execution and recovery are
 * separate contracts. Keep the FU event namespace distinct from GU actions.
 */
#include <stdint.h>

typedef struct {
 uint32_t event, mode_280, major, minor, recoil_7ce;
 int32_t variant_7d4;
 float y, floor;
} YamaReactionInput;
typedef struct { uint32_t kind,major,minor,argument; } YamaReaction;
/* kind0 = none; 1 = source action request; 2 = source helper09acca30. */
void yama_reaction_select(const YamaReactionInput*s,YamaReaction*out){
 *out=(YamaReaction){0,0,0,0};
 unsigned event=s->event&255,mode=s->mode_280&255;
 unsigned major=s->major&255,minor=s->minor&255,recoil=s->recoil_7ce&255;
 int variant=(int8_t)s->variant_7d4,sub=-1;
 if(event==1||event==2){*out=(YamaReaction){1,5,mode?1:0,2};return;}
 if(event==17){out->kind=2;return;}
 if(event==5){*out=(YamaReaction){1,4,major==3&&(minor==17||minor==18)?14:15,2};return;}
 if(event!=12)return;
 if(!mode){
  if(major==0&&minor==2)sub=8;
  else if(recoil==0)sub=9;
  else if(recoil==1)sub=10;
  else if(recoil==2){if(variant==0)sub=0;else if(variant==1)sub=12;else if(variant==2)sub=11;}
 }else{
  if(major==2&&minor==1)sub=13;
  else if(recoil==0){if(variant==0||variant==1)sub=3;else if(variant==2)sub=2;}
  else if(recoil==1)sub=3;
  else if(recoil==2){
   /* Original adds 1100 to floor BEFORE comparing. No Y-floor rewrite. */
   if(variant==0)sub=s->y>(s->floor+1100.f)?1:0;
   else if(variant==1)sub=5;else if(variant==2)sub=4;
  }
 }
 if(sub>=0)*out=(YamaReaction){1,4,(uint32_t)sub,2};
}

typedef struct {
 int16_t remaining[8],reset[8],damage[8];
 uint8_t counts[8],mask,triggered;
 float multiplier;
} YamaParts;
/* 09ac7c04..7cf0, policy byte4c2==8. Reset[] is the caller-supplied effective
 * threshold after original09ad3c88 task scaling; base values alone are not
 * necessarily quest thresholds. Inputs assume initialized, enabled eight parts.
 * This function does NOT consume damage[], change HP or emit event12 directly:
 * common reaction priority/gates run after this loop in FU.
 */
void yama_parts_step(YamaParts*s){
 s->triggered=0;
 for(int i=0;i<8;i++){
  int16_t amount=(int16_t)(int32_t)((float)s->damage[i]*s->multiplier);
  if(s->damage[i]>0&&amount==0)amount=1;
  int16_t value=(int16_t)((int)s->remaining[i]-amount);
  if(value>4000)value=4000;
  s->remaining[i]=value;
  if(value<=0){
   s->triggered=1;s->remaining[i]=s->reset[i];
   unsigned bit=1u<<i;
   if(!(s->mask&bit)){
    s->mask|=bit;s->counts[i]=(uint8_t)(s->counts[i]+1);
    if(s->counts[i]>=15)s->counts[i]=15;
   }
  }
 }
}

/* Ordinary local FU damage only: species58, policy8, no pending abnormal
 * status, no special attack class, actor638==0 and actor3cf==0. The caller
 * must establish this contract; this is not a generic replacement for the
 * common FU damage routine and MUST NOT be used to deduct GU HP a second time.
 * External rage, break callbacks and reset side effects are not represented.
 */
typedef struct {
 YamaParts parts;
 int16_t hp,max_hp;
 uint8_t pending,major,keepalive,selected_part;
 uint32_t event;
} YamaOrdinaryDamage;
void yama_ordinary_damage(YamaOrdinaryDamage*s){
 s->event=0;
 if(s->major==5)return;
 s->parts.mask=0;
 if(s->hp<=0&&!s->pending){s->event=2;return;}
 if(!s->pending)return;
 int16_t damage=0,healing=0,highest=0;
 s->selected_part=0;
 for(int i=0;i<8;i++){
  int16_t amount=(int16_t)(int32_t)((float)s->parts.damage[i]*s->parts.multiplier);
  if(s->parts.damage[i]>0&&amount==0)amount=1;
  if(amount<0)healing=(int16_t)(healing-amount);
  else{
   damage=(int16_t)(damage+amount);
   if(highest<s->parts.damage[i]){highest=s->parts.damage[i];s->selected_part=i;}
  }
 }
 if(s->hp>0){
  s->hp=(int16_t)(s->hp-damage+healing);
  if(s->hp>s->max_hp)s->hp=s->max_hp;
 }
 yama_parts_step(&s->parts);
 if(s->keepalive){if(s->hp<=0)s->hp=1;return;}
 if(s->hp<=0){s->hp=0;s->event=1;return;}
 if(s->major==4)return;
 s->event=s->parts.triggered?12:14;
}
