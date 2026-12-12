/* FU58: 09BCD7D8, 09AD38F8, 09AC5FE0, 09AC6378, 09AD88E8.
 * Gauge uses sum of positive pre-defense part damage scaled by FU defense,
 * never GU HP delta. Engine HP remains native; only its proven multipliers
 * are adapted. No invented roar action is added on rage entry.
 */
typedef struct {
 uint32_t actor,generation,bound,active,gauge,timer,starts,ends;
 float attack_base,defense_base;
} M2Rage;
static M2Rage rage_states[CAPACITY];
static M2Rage*rage_for(Instance*i){return &rage_states[i-runtime.instances];}
EXPORT const M2Rage*m2_rage(void){return rage_states;}
EXPORT unsigned m2_rage_size(void){return sizeof(M2Rage);}
static void rage_created(Instance*i){*rage_for(i)=(M2Rage){.actor=i->actor,.generation=i->generation};}
static void rage_restore(Instance*i){
 M2Rage*q=rage_for(i);
 if(q->bound&&i->body&&read32(i->actor+0x1428)==i->body){
  *(float*)(uintptr_t)(i->body+0x384)=q->attack_base;
  *(float*)(uintptr_t)(i->actor+0x142c)=q->defense_base;
 }q->active=q->timer=q->gauge=0;
}
static void rage_words(uint8_t*f,const M2Rage*q){
 w32(f,0x638,(fu32(f,0x638)&~0x420u)|(q->active?0x20u:0u)|(q->gauge>=1000?0x400u:0u));
 *(uint16_t*)(f+0x56c)=q->timer;*(uint16_t*)(f+0x56e)=q->gauge;*(uint16_t*)(f+0x570)=1000;
 if(q->active)wf(f,0x4b0,1.3f);
}
static void rage_tick(Instance*i,M1Reaction*r){
 M2Rage*q=rage_for(i);
 if(!q->bound){
  q->attack_base=*(float*)(uintptr_t)(i->body+0x384);
  q->defense_base=*(float*)(uintptr_t)(i->actor+0x142c);q->bound=1;
 }
 /* Original generic admission delays pending rage during major4 reactions
  * and abnormal status523. The supported ordinary owner has status523=0. */
 if(!q->active&&q->gauge>=1000&&r->major!=4){q->active=1;q->timer=1800;q->gauge=0;q->starts++;}
 if(q->active&&q->timer&&!--q->timer){
  q->active=0;q->gauge=0;q->ends++;i->entry.speed_factor=1.f;
  wf((uint8_t*)r->recovery.scratch,0x4b0,1.f);
  wf((uint8_t*)combat_for(i)->player.attack.scratch,0x4b0,1.f);
  wf((uint8_t*)remaining_for(i)->player.base.scratch,0x4b0,1.f);
  wf((uint8_t*)bugs_for(i)->player.base.scratch,0x4b0,1.f);
  wf((uint8_t*)suction_for(i)->player.base.scratch,0x4b0,1.f);
 }
 *(float*)(uintptr_t)(i->body+0x384)=q->attack_base*(q->active?1.5f:1.f);
 *(float*)(uintptr_t)(i->actor+0x142c)=q->defense_base*(q->active?.8f:1.f);
 rage_words((uint8_t*)r->recovery.scratch,q);
 if(r->air.active){/* Air control has no copied actor scratch. */}
 if(combat_for(i)->player.attack.active)rage_words((uint8_t*)combat_for(i)->player.attack.scratch,q);
 if(remaining_for(i)->active)rage_words((uint8_t*)remaining_for(i)->player.base.scratch,q);
 if(bugs_for(i)->active)rage_words((uint8_t*)bugs_for(i)->player.base.scratch,q);
 if(suction_for(i)->active)rage_words((uint8_t*)suction_for(i)->player.base.scratch,q);
}
static void rage_damage(Instance*i,const DamageSnapshot*b){
 M2Rage*q=rage_for(i);if(q->active)return;
 int damage=0;
 for(unsigned k=0;k<8;k++)if(b->parts[k]>0){int d=(int)((float)b->parts[k]*.8f);damage+=d?d:1;}
 int hp=(int32_t)read32(i->body+0x370),maximum=(int32_t)read32(i->body+0x374);
 int percent=maximum>0?(100*hp)/maximum:100;
 unsigned index=percent==100?0:percent>=90?1:percent>=80?2:percent>=70?3:percent>=60?4:
  percent>=50?5:percent>=40?6:percent>=30?7:percent>=20?8:percent>=10?9:10;
 static const float scales[11]={1.f,1.f,1.f,1.f,1.f,1.f,1.f,3.f,.25f,.25f,.25f};
 int gauge=(int16_t)(q->gauge+(int)((float)(int16_t)damage*scales[index]));
 q->gauge=(uint16_t)(gauge>=1000?1000:gauge);
}
static float natural_rage_override(const void*entry){
 for(unsigned k=0;k<CAPACITY;k++)if(entry==&runtime.instances[k].entry&&rage_states[k].active)return 1.3f;
 return 0.f;
}
