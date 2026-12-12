/* Independent per-generation FU tranquilizer state. Native GU provides
 * projectile overlap and the resulting incoming4CE, including zero-HP hits.
 * Consume before GU's capture accumulator; no invented proximity trigger.
 */
#include "yama_tranq92_control.c"
typedef struct {
 uint32_t actor,generation,passes,hits,gated,last_incoming,events,falls,recoils,fault;
 uint32_t source_major,source_minor,source_mode,last_request,revision;
 YamaTranq92Control control;
 uint32_t reserved;
} YamaTranq92;
static YamaTranq92 tranq92_states[CAPACITY];
#ifdef YAMA_TRANQ92_TEST
/* Player-requested diagnostic supplies. Use the native quest pouch service
 * once per owner generation; neither save files nor existing stacks are
 * replaced. A full pouch keeps the ordinary supply-box fallback available. */
typedef struct {
 uint32_t actor,generation,hunter,attempted,before,after,result;
} YamaSupplies94;
static YamaSupplies94 supplies94_states[CAPACITY];
EXPORT const YamaSupplies94*m94_supplies(void){return supplies94_states;}
EXPORT unsigned m94_supply_size(void){return sizeof(YamaSupplies94);}
EXPORT void m94_grant_test_supplies(uint32_t actor){
 Instance*i=find(actor);
 if(!i||(i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!i->body||
    read32(actor+0x1428)!=i->body||(int32_t)read32(i->body+0x370)<=0)return;
 YamaSupplies94*t=&supplies94_states[i-runtime.instances];
 if(t->actor!=actor||t->generation!=i->generation||t->attempted)return;
 uint32_t manager=read32(MAIN+0x2126f48),h=manager?read32(manager+0x58):0;
 if(!h||!(*(float*)(uintptr_t)(h+0x1c)>0.f)||
    (byte(h+0x1054)!=6&&byte(h+0x1054)!=7)||
    *(uint16_t*)(uintptr_t)(h+0x2506)!=1||*(uint16_t*)(uintptr_t)(h+0x250a)!=0)return;
 t->hunter=h;t->before=((unsigned(*)(unsigned,unsigned))(MAIN+0x28813c))(h,1732);
 t->attempted=1;
 if(t->before<3)t->result=((unsigned(*)(unsigned,unsigned,int,unsigned))(MAIN+0x28806c))(h,1732,3-t->before,0);
 t->after=((unsigned(*)(unsigned,unsigned))(MAIN+0x28813c))(h,1732);
}
#endif
EXPORT const YamaTranq92*m92_tranquilizers(void){return tranq92_states;}
EXPORT unsigned m92_tranquilizer_size(void){return sizeof(YamaTranq92);}
EXPORT unsigned m92_test_mode(void){
#ifdef YAMA_TRANQ92_TEST
 return 1;
#else
 return 0;
#endif
}
static YamaTranq92*tranq92_for(Instance*i){return &tranq92_states[i-runtime.instances];}
static void tranq92_created(Instance*i){
 /* Source task-manager flag0x20000000==0 profile, cap4. Its game-mode
  * name is not inferred from rank. Nonzero profile is cap6 in the pure core. */
 *tranq92_for(i)=(YamaTranq92){.actor=i->actor,.generation=i->generation,
  .control={.threshold=160,.cap=4}};
#ifdef YAMA_TRANQ92_TEST
 supplies94_states[i-runtime.instances]=(YamaSupplies94){.actor=i->actor,.generation=i->generation};
#endif
}
static void tranq92_incoming(Instance*i){
 int16_t*p=(int16_t*)(uintptr_t)(i->body+0x4ce);int amount=*p;
 if(!amount)return;
 YamaTranq92*t=tranq92_for(i);M1Reaction*r=reaction_for(i);
 if(t->actor!=i->actor||t->generation!=i->generation||!r->ready)return;
 t->revision++;t->passes++;t->last_incoming=(uint32_t)amount;
 uint8_t*f=(uint8_t*)r->recovery.scratch;
 if((int8_t)f[0x4c0]>0)t->gated++;
 else{tranq92_add(&t->control,amount);t->hits++;}
 *p=0;__asm__ volatile("dmb ish":::"memory");t->revision++;
}
static int tranq92_tick(Instance*i,M1Reaction*r){
 YamaTranq92*t=tranq92_for(i);uint8_t*f=(uint8_t*)r->recovery.scratch;Entry*s=&i->entry;
 t->revision++;
 /* Common FU frame countdown09AC6258, before actor event processing. */
 if(f[0x4c0]){int v=(int8_t)f[0x4c0]-1;f[0x4c0]=(uint8_t)(v>0?v:0);}
 tranq92_decay(&t->control);
 if(!tranq92_event(&t->control,r->mode)){t->revision++;return 1;}
 t->source_major=r->major;t->source_minor=s->minor;t->source_mode=r->mode;
 YamaReactionInput in={5,r->mode,r->major,s->minor,r->recoil,(int32_t)r->variant,s->xyz[1],0};
 YamaReaction q;yama_reaction_select(&in,&q);t->last_request=r->request=(q.major<<16)|q.minor;
 if(!combat_cancel(i)){t->fault=1;goto fail;}
 r->air.active=r->recovery.active=0;
 if(q.minor==14){
  if(!recovery_player_begin(s,&r->recovery,14)){t->fault=2;goto fail;}
  r->major=4;r->recoil=r->variant=0;t->falls++;
 }else{
  r->air.control.mode=r->mode;r->air.recoil=r->recoil;r->air.variant=r->variant;
  if(!air_player_begin(s,&r->air,15)){t->fault=3;goto fail;}
  r->major=4;t->recoils++;
 }
 /*09ACF788 clears the temporary reaction/status accumulators, but not
  * part durability. No GU HP, FU part thresholds or selection weights change. */
 w32(f,0x49c,fu32(f,0x4a8));f[0x54a]=f[0x3cf]=0;
 *(uint16_t*)(f+0x446)=*(uint16_t*)(f+0x448)=0;
 tranq92_consume(&t->control,q.minor);t->events++;r->event=5;s->halt=0;
 t->revision++;return 1;
fail:t->revision++;return 0;
}
