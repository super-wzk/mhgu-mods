/* Native equipment and FU skill15/pose adapters. The common setter contract
 * supplies the activity predicate independently of an animation whitelist.
 * GU-only activity extensions remain explicit engine correspondence limits.
 * Native GU BC078..BC118 suppresses Taunt when a combined Sneak is active.
 */
typedef struct {
 uint32_t actor,generation,ticks,known_mask,taunt_mask,sneak_mask,deferred_mask;
 uint32_t native_skill_bits[4];
} M2Skills;
static M2Skills skill_states[CAPACITY];
static M2Skills*skills_for(Instance*i){return &skill_states[i-runtime.instances];}
EXPORT const M2Skills*m2_skills(void){return skill_states;}
EXPORT unsigned m2_skills_size(void){return sizeof(M2Skills);}
static void skills_created(Instance*i){
 *skills_for(i)=(M2Skills){.actor=i->actor,.generation=i->generation};
}
/* 2864C4 takes a player, follows +13C4 and calls the engine's actual
 * equipment bit query E0DA0. No equipment IDs are written or cached here.
 */
EXPORT unsigned yama_gu_priority_skills(uint32_t base,uint32_t hunter){
 if(!hunter||!read32(hunter+0x13c4))return 0;
 typedef unsigned(*Query)(uint32_t,unsigned);
 Query query=(Query)(uintptr_t)(base+0x2864c4);
 return (query(hunter,0xc1)==1?1u:0u)|(query(hunter,0xc2)==1?2u:0u)|
        (query(hunter,0x122)==1?4u:0u)|(query(hunter,0x134)==1?8u:0u);
}
/* FU088D27F4 tests the light-bowgun attachment that also reduces recoil
 * (09A6F710) and switches contribution parameter1 to18 (09AD2D14).
 * GU's corresponding attention modifier9DEAC calls hunter virtual2DC,
 * whose player implementation286514 reads the native attachment record.
 * Weapon classes differ: FU05 -> GU06. Do not copy FU equipment flag0x10
 * into GU's differently packed customization byte. */
EXPORT unsigned yama_gu_priority_attachment(uint32_t hunter){
 if(!hunter)return 0;
 uint32_t equipment=read32(hunter+0x13c4);
 if(!equipment||byte(equipment+0x4d4)!=6)return 0;
 uint32_t vt=read32(hunter),query=vt?read32(vt+0x2dc):0;
 return query&&((unsigned(*)(uint32_t))(uintptr_t)query)(hunter)==1;
}
/* Return0: source condition is false, 1: true, 2: not mapped.
 * GU1/18 ->2D334C and FU1D ->09A9C990(a1=1) both produce quiet
 * mode1 with both activity parameters zero. GU1/19 ->2D33F4 and
 * FU39 ->09AA05C8 instead set the ordinary-activity bit.
 * Numeric action IDs are independently extracted from each dispatcher.
 * Modes0/2 always return a nonzero source category, irrespective of flags.
 * FU09A6F5C0 and GU282FD8 preserve the same three setter parameters:
 * source8/1/2 -> GU1/2/4. The source condition only asks category==0,
 * so any shared active bit is sufficient even with additional flags.
 */
EXPORT unsigned yama_gu_sneak_condition(uint32_t hunter){
 if(!hunter)return 2;
 unsigned mode=byte(hunter+0x2505);
 unsigned major=*(uint16_t*)(uintptr_t)(hunter+0x2506);
 unsigned minor=*(uint16_t*)(uintptr_t)(hunter+0x250a);
 unsigned flags=read32(hunter+0x2510);
 /* FU3D uses mode1, while its GU2/9 producer uses mode0. Both mark
  * this action active. Resolve the producer before the pose fast path. */
 if(major==2&&minor==9&&mode==0&&byte(hunter+5)==1&&
    (flags&0x2c0u)==0x40u)return 0;
 if(mode==0||mode==2||mode==4)return 0;
 if(mode!=1)return 2;
 /* GU's separate major2 dispatcher shares bit0x40 for FU3B and3D,
  * while its minor8 corresponds to FU3C's quiet 12-tick recovery.
  * The latter sets GU activity bit1 although FU uses quiet0x8001.
  * Match the producer identity, never globally convert GU bit0x40. */
 if(major==2&&minor==8){
  if(byte(hunter+5)!=1)return 2;
  if(flags&0x280u)return 2;
  if(flags&6u)return 0;
  if((flags&0x41u)==0x41u)return 1;
  return 2;
 }
 /* FU3B adds0x1000, which FU09AD2DF0 does NOT classify as activity.
  * GU2/6 sets0x40, shared with the active3D and quiet3C producers. */
 if(major==2&&minor==6&&byte(hunter+5)==1){
  if((flags&0x2c0u)!=0x40u)return 2;
  return flags&7u?0u:1u;
 }
 if(flags&7u)return 0;
 if(major!=1||minor!=0x18||byte(hunter+5)!=1)return 2;
 /* These extra GU activity markers have no global FU bit conversion.
  * A state carrying them is outside the audited quiet-producer contract. */
 if(flags&0x2c0u)return 2;
 return 1;
}
/* FU09ACB2C8 tests pose+280 directly, independently of Sneak and
 * its activity classification. Corresponding mode1 rays add50, not170.
 * Special base-point/status services remain separate unresolved inputs. */
EXPORT unsigned yama_gu_sensing_pose(uint32_t hunter){
 if(!hunter)return 0;
 if(byte(hunter+0x2505)==1)return 1;
 return byte(hunter+0x2505)==0&&byte(hunter+5)==1&&
   *(uint16_t*)(uintptr_t)(hunter+0x2506)==2&&
   *(uint16_t*)(uintptr_t)(hunter+0x250a)==9&&
   (read32(hunter+0x2510)&0x2c0u)==0x40u;
}
/* FU09AD2DF0 returns five categories. Common mode0/2 active setter
 * bits map to3, quiet to2. Extra activity markers have no audited global
 * correspondence to FU02000200/00010000 and remain unresolved.
 * Mode1 reuses the producer-specific quiet mapping above. */
EXPORT int yama_gu_activity_category79(uint32_t hunter){
 if(!hunter)return -1;
 unsigned mode=byte(hunter+0x2505),flags=read32(hunter+0x2510);
 unsigned major=*(uint16_t*)(uintptr_t)(hunter+0x2506);
 unsigned minor=*(uint16_t*)(uintptr_t)(hunter+0x250a);
 if(byte(hunter+5)==1&&mode==0){
  /* Actual producer pairs, not a global conversion of packed flags:
   * FU09A9E288 adds0x600; GU2/2->2E625C adds0x180 (category4).
   * FU09AA35B0(0) adds0x10000; GU1/9A adds0x200 (category3). */
  if(major==2&&minor==2&&(flags&0x2c0u)==0x80u&&
     (flags&0x100u))return 4;
  if(major==1&&minor==0x9a&&(flags&0x2c0u)==0x200u)return 3;
  if(major==2&&minor==9&&(flags&0x2c0u)==0x40u)return 1;
 }
 /* GU landing mode4 corresponds to FU mode3, not numeric mode4. */
 if(mode==0||mode==2||mode==4){
  if(flags&0x2c0u)return -1;
  return flags&7u?3:2;
 }
 if(mode!=1)return -1;
 unsigned quiet=yama_gu_sneak_condition(hunter);
 return quiet==2?-1:quiet?0:1;
}
static void skills_sample(Instance*i){
 M2Skills*s=skills_for(i);M2Target*t=target_for(i);
 s->ticks++;s->known_mask=s->taunt_mask=s->sneak_mask=s->deferred_mask=0;
 for(unsigned k=0;k<4;k++){
  unsigned h=k==t->slot?t->hunter:0;s->native_skill_bits[k]=0;
  if(!h||!yama_gu_target_eligible(MAIN,h,byte(h+0x1054))||!read32(h+0x13c4))continue;
  unsigned flags=yama_gu_priority_skills(MAIN,h),bit=1u<<k;
  s->native_skill_bits[k]=flags;s->known_mask|=bit;
  if((flags&2)&&!(flags&12))s->taunt_mask|=bit;
  if(flags&13){
   s->sneak_mask|=bit;
   if(yama_gu_sneak_condition(h)==2)s->deferred_mask|=bit;
  }
 }
}
static unsigned skills_category(Instance*i,unsigned slot,unsigned category){
 M2Skills*s=skills_for(i);
 M2Target*t=target_for(i);
 FuPriorityCategory in={.category=category,.monster_species=58,
   .skill16=(s->taunt_mask>>slot)&1u,
   .skill15=((s->sneak_mask>>slot)&1u)&&slot==t->slot&&
      !(s->deferred_mask&(1u<<slot))&&yama_gu_sneak_condition(t->hunter)==1,
   .service_88d27f4=category==1&&slot==t->slot?yama_gu_priority_attachment(t->hunter):0};
 return shen_hunter_priority_category(&in);
}
