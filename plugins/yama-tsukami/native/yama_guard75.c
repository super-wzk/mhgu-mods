/* GU's stored pending-hit fields survive until the hunter update. Record the
 * latest contact at178C48 (foreign contacts clear it too), rather than infer
 * an owner from the monster nearest to the hunter during guard processing.
 * Only ordinary owned hits participate; suction damage remains deferred.
 */
typedef struct {uint32_t hunter,actor,generation,id,yaw;} YamaGuard75;
static YamaGuard75 guard75;
static void guard75_note(uint32_t attack,uint32_t hunter,unsigned yaw){
 uint32_t manager=read32(MAIN+0x2126f48);
 if(!manager||hunter!=read32(manager+0x58))return;
 guard75=(YamaGuard75){0};
 if(!m74_ordinary_damage_owned(attack,hunter))return;
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];M2Combat*c=combat_for(i);
  unsigned found=0;
  for(unsigned j=0;j<2;j++)if(c->slots[j].owned&&attack==i->body+0x998+0xb8*j)found=1;
  for(unsigned j=0;j<4;j++)if(bug_lives[k][j].body&&
    (attack==bug_lives[k][j].body+0x998||attack==bug_lives[k][j].body+0xa50))found=1;
  if(found){guard75=(YamaGuard75){hunter,i->actor,i->generation,
    *(uint16_t*)(uintptr_t)(attack+0x34),(yaw+0x8000)&65535u};return;}
 }
}
static unsigned guard75_owned(uint32_t hunter){
 if(!hunter||guard75.hunter!=hunter||byte(hunter+0x1054)!=7)return 0;
 Instance*i=find(guard75.actor);
 if(!i||i->generation!=guard75.generation||
   !m74_external_immune(i->actor))return 0;
 if(*(uint16_t*)(uintptr_t)(hunter+0x3218)!=guard75.yaw)return 0;
 uint32_t cache=hunter+0x31e4;unsigned next=byte(cache+4);
 return next<20&&*(uint16_t*)(uintptr_t)(cache+6+2*((next+19)%20))==guard75.id;
}
/* GU04 is the shield-attachment class:2F2CE8->virtual2E0=286538.
 * FU01 independently requires088D2830. FU09A6CBAC skips ALL skill
 * strength modifiers for this class. Return -1 for the entire native path.
 */
EXPORT int m75_guard_strength(uint32_t hunter){
 if(!guard75_owned(hunter))return -1;
 uint32_t equipment=read32(hunter+0x13c4);
 return equipment&&byte(equipment+0x4d4)==4?(int)byte(hunter+0x3217):-1;
}
/* FU04/SnS: <=20 weak, >=21 strong; FU01/HBG: <=14 weak, >=15
 * strong. GU01/04 instead introduce a medium reaction at15..20.
 * GS/Lance/GL have identical source threshold partitions; GU-added
 * weapons and style-specific guard methods retain their native service.
 */
EXPORT unsigned m75_guard_level(unsigned native,uint32_t hunter,unsigned strength){
 if(!guard75_owned(hunter))return native;
 uint32_t equipment=read32(hunter+0x13c4);if(!equipment)return native;
 unsigned type=byte(equipment+0x4d4);
 if(type==1)return strength>=21?2u:0u;
 if(type==4)return strength>=15?2u:0u;
 return native;
}
/* FU09A6CB50 is shared by all five FU shield classes. Keep GU's
 * eligibility, Guard Up and style-specific branches before this join;
 * only its ordinary angle partition is replaced for attributed hits. */
EXPORT int m75_guard_angle(uint32_t hunter,unsigned direction){
 if(!guard75_owned(hunter))return -1;
 uint32_t equipment=read32(hunter+0x13c4);if(!equipment)return -1;
 unsigned type=byte(equipment+0x4d4);
 if(type!=0&&type!=1&&type!=3&&type!=4&&type!=9)return -1;
 unsigned angle=(read32(hunter+0x14a0)-direction+0x4000u)&65535u;
 return angle<0x0e3au||angle>=0x71c7u;
}
