/* FU09C42220: reject a recorded ID before geometry; FFFF bypasses.
 * Read the newest16 entries of GU's existing20-entry circular history.
 * All native contacts continue to advance that history, including foreign
 * attacks. No second ledger, timer, player state or global ring-size patch.
 */
EXPORT unsigned m74_recent_hit(uint32_t cache,unsigned id,unsigned count){
 if(id==65535)return 0;
 unsigned next=byte(cache+4);if(next>=20)return 0;
 if(count>20)count=20;
 for(unsigned k=0;k<count;k++){
  unsigned at=(next+19-k)%20;
  if(*(uint16_t*)(uintptr_t)(cache+6+2*at)==id)return 1;
 }
 return 0;
}
static unsigned history74_owned(uint32_t attack){
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];
  if((i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!i->body||
     !owner_ok(&i->binding,i->actor,i->generation))continue;
  M2Combat*c=combat_for(i);
  for(unsigned j=0;j<2;j++){
   YamaGuBodyAttack*s=&c->slots[j];
   if(s->owned&&attack==i->body+0x998+0xb8*j&&
      *(uint16_t*)(uintptr_t)(attack+0x34)==s->hit_id)return 1;
  }
  for(unsigned j=0;j<4;j++){
   YamaGuBugLife*s=&bug_lives[k][j];
   if(s->actor&&bug_states[k].native.actors[j]==s->actor&&
      read32(s->actor+0x1428)==s->body&&
      (attack==s->body+0x998||attack==s->body+0xa50))return 1;
  }
 }
 return 0;
}
EXPORT unsigned m74_hit_history(uint32_t attack,uint32_t hunter,uint32_t cache,unsigned id){
 if(hunter&&cache==hunter+0x31e4&&byte(hunter+0x1054)==7&&history74_owned(attack))
  return m74_recent_hit(cache,id,16);
 return ((unsigned(*)(uint32_t,uint32_t,unsigned))(MAIN+0x16ba4c))(0,cache,id);
}
/* FU09C432C8..4336C uses the unbounded resistance followed by one truncation.
 * GU1792E0 caps resistance at +/-50 and179414 raises (0,1) to one damage.
 * Only change those two arithmetic policies for our ordinary owned attacks.
 * Source16 and synthetic100 belong to the deferred suction damage contract.
 * Native GU still supplies equipment defense/resistance, other skill effects,
 * collision, guard, pending-hit storage and final HP consumption.
 */
EXPORT unsigned m74_ordinary_damage_owned(uint32_t attack,uint32_t hunter){
 if(!hunter||byte(hunter+0x1054)!=7||!history74_owned(attack))return 0;
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];M2Combat*c=combat_for(i);
  for(unsigned j=0;j<2;j++){
   YamaGuBodyAttack*s=&c->slots[j];
   if(s->owned&&attack==i->body+0x998+0xb8*j)
    return s->source_id!=16&&s->source_id!=100;
  }
 }
 return 1; /* The owned child blast uses the same FU ordinary formula. */
}
