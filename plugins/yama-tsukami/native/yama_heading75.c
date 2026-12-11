/* Ordinary hunter hits: replace only the owner heading component of the
 * native direction result. Native caller178C4C retains its direction-space
 * conversion (+8000). Suction and its synthetic followup stay deferred.
 * Zero-damage tremors19/21 use FU's geometric branch, not this snapshot.
 */
EXPORT unsigned m75_attack_heading(unsigned native,uint32_t attack,uint32_t hunter){
 unsigned result=native;
 if(!history74_owned(attack)){guard75_note(attack,hunter,result);return result;}
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];M2Combat*c=combat_for(i);
  for(unsigned j=0;j<2;j++){
   YamaGuBodyAttack*s=&c->slots[j];
   if(!s->owned||attack!=i->body+0x998+0xb8*j)continue;
   unsigned id=s->source_id;
   if(id==16||id==100||id==111||id==19||id==21){guard75_note(attack,hunter,result);return result;}
   for(unsigned n=0;n<8;n++)if(gba_headings75[n].slot==s&&
       gba_headings75[n].hit_id==s->hit_id)
    result=(gba_headings75[n].yaw+((unsigned)byte(attack+0x3b)<<8))&65535u;
  }
 }
 guard75_note(attack,hunter,result);return result;
}
