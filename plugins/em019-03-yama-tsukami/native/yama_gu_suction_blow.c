/* Only native40/25 or40/36 responses to admitted source16 contacts are owned.
 * Native HP/guard/response selection execute first. Private FU2/5 scratch,
 * source30Hz physics, native GU animation and floor/landing/recovery services.
 * No global40/36 change, camera rotation, HP override or arbitrary hang time. */
#include "yama_fu_hunter_front87.c"
#include "yama_fu_hunter_followup.c"
typedef struct {
 uint32_t scratch[512];
 uint32_t hunter,invocation,active,ticks,landings,recoveries,exits,fault;
 float credit;
 uint32_t omitted_effects,input_checks;
} YamaGuSuctionBlow;
static YamaGuSuctionBlow suction_blow;
YSL_EXPORT unsigned gu_suction_blow_size(void){return sizeof(suction_blow);}
YSL_EXPORT const YamaGuSuctionBlow*gu_suction_blow_state(void){return &suction_blow;}
static int ysf_owned_by(uint32_t h,uint32_t owner,uint32_t generation){
 return suction_flight.active&&suction_flight.hunter==h&&ysf_current(h)&&
  suction_live.services.owner==owner&&suction_live.services.generation==generation;
}
static void ysb_exit(unsigned reason){
 suction_blow.active=0;suction_blow.exits++;suction_blow.fault=reason;
 suction_blow_admission.accepted=0;
}
static void ysb_external_action(uint32_t h){
 if(suction_blow.active&&suction_blow.hunter==h)ysb_exit(7);
}
static int ysb_current(uint32_t h){
 return suction_blow_admission.accepted&&suction_blow_admission.hunter==h&&ygs_ready(h)&&
  yga16(h+0x2506)==0x40&&(yga16(h+0x250a)==25||yga16(h+0x250a)==36);
}
static unsigned ysb_logical(unsigned source){
 /* D0 uses native param3 initial1008; DC uses2BAC08 loop1020.
  * D1/D8 use common1009/1016 as candidate FU pose mappings. Native
  * param3 instead lands/gets up with1030/1031; visual equivalence of
  * the candidate common sequence still requires gameplay acceptance. */
 switch(source){case 0xcd:return 1005;case 0xce:return 1006;case 0xcf:return 1007;case 0xd6:return 1014;
  case 0xd0:return 1008;case 0xd1:return 1009;
  case 0xdc:return 1020;case 0xd8:return 1016;default:return 0;}
}
/* 2A84D8 only invokes 2E7AA0 when horizontal displacement >=48; FU's
 * 23-unit blow step cannot rely on that fallback. Run the normal native
 * hunter body pass explicitly before the floor query. Its successful
 * response writes hunter X/Z at 2E80D4..2E80E4 even when the floor query
 * subsequently returns zero (still airborne). Retain that response, not
 * just the floor result. Apply after FU integration and before landing
 * services so neither the next commit nor the next source tick erases it.
 * FU's outer hunter update likewise runs 9C417E0 after action integration.
 */
typedef struct { unsigned mask; float x,y,z; } YamaBlowWall;
static void ysb_wall_apply(uint8_t*s,YamaBlowWall*w){
 if(!w)return;
 if(w->mask&1)*(float*)(s+0x200)=w->x;
 if(w->mask&4)*(float*)(s+0x204)=w->y;
 if(w->mask&2)*(float*)(s+0x208)=w->z;
 w->mask=0;
}
static int ysb_animation(uint8_t*s,unsigned source,unsigned blend,unsigned start){
 uint32_t h=suction_blow.hunter;unsigned logical=ysb_logical(source);
 if(!logical||!ysb_current(h))return 0;
 uint32_t record=ygs_resource(h,logical);if(!record)return 0;
 /* GU's native directional table maps CD to1005 with blend0/start16.
  * These are clip coordinates, not the30Hz physics time conversion. */
 ((void(*)(uint32_t,unsigned,float,float))(MAIN+0x281998))(h,logical,(float)blend,(float)start);
 if(((unsigned(*)(uint32_t))(MAIN+0x53a058))(h)!=logical||
   ysf_read(h+0x504)!=(float)(yga32(record+8)-1)||yga32(h+0x5b0)!=yga32(record+0x34))return 0;
 *(uint16_t*)(s+0x324)=source;*(uint16_t*)(s+0xbc)=1;return 1;
}
static void ysb_commit(uint8_t*s){
 uint32_t h=suction_blow.hunter;
 for(unsigned k=0;k<3;k++){
  ysf_write(h+0x40+4*k,*(float*)(s+0x200+4*k)-ysf_shift(k));
  ysf_write(h+0x1010+4*k,yama_native_velocity(*(float*)(s+0x240+4*k)));
  ysf_write(h+0x1020+4*k,yama_native_acceleration(*(float*)(s+0x250+4*k)));
 }
 *(uint32_t*)(uintptr_t)(h+0xfec)=*(uint32_t*)(s+0x1f4)&65535;
 *(uint32_t*)(uintptr_t)(h+0x14a0)=*(uint32_t*)(s+0x1f4)&65535;
 *(uint8_t*)(uintptr_t)(h+5)=s[0x1d5];
}
static int ysb_launch_event(void*ctx,uint8_t*s,YamaLaunchOutput*q,YamaHunterAirEvent*e){
 (void)ctx;uint32_t h=suction_blow.hunter;
 if(e->kind==YHA_ANIMATION)return ysb_animation(s,e->a,e->b,e->c);
 if(e->kind==10){
  ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x282fd8))(h,2,0,1);
  return yga8(h+0x2505)==2;
 }
 if(e->kind==9&&e->a==0xffffffffu&&e->b==2){
  uint32_t fn=yga32(yga32(h)+0xd4),p=((uint32_t(*)(uint32_t,unsigned))(uintptr_t)fn)(h,2);
  if(!p)return 0;
  for(unsigned k=0;k<3;k++)q->bone[k]=ysf_read(p+4*k)+ysf_shift(k);
  q->bone[3]=1.f;return 1;
 }return 0;
}
static int ysb_air_event(void*ctx,uint8_t*s,YamaHunterAirEvent*e){
 YamaGuSuctionBlow*f=&suction_blow;uint32_t h=f->hunter;
 if(e->kind==YHA_LANDING_EFFECT)ysb_wall_apply(s,(YamaBlowWall*)ctx);
 switch(e->kind){
 case YHA_ANIMATION:return ysb_animation(s,e->a,e->b,e->c);
 case YHA_LANDING_EFFECT:ysb_commit(s);f->omitted_effects++;return 1;
 case YHA_LANDING_SERVICE:{
  ysb_commit(s);*(uint8_t*)(uintptr_t)(h+0x2ed4)=1;
  uint32_t fn=yga32(yga32(h)+0x300);((void(*)(uint32_t,unsigned))(uintptr_t)fn)(h,4);
  f->landings++;return yga8(h+0x2505)==4;
 }
 case YHA_RECOVERY_ACTION:{
  uint32_t fn=yga32(yga32(h)+0x7d4);suction_live.internal++;
  ((void(*)(uint32_t,unsigned,unsigned,unsigned))(uintptr_t)fn)(h,0,e->b,0);
  suction_live.internal--;
  if(yga16(h+0x2506)==0x40&&(yga16(h+0x250a)==25||yga16(h+0x250a)==36))return 0;
  f->active=0;f->recoveries++;suction_blow_admission.accepted=0;return 1;
 }
 case YHA_RECOVERY_IMMUNITY:
  ((void(*)(uint32_t,float))(MAIN+0x2a6710))(h,yama_native_duration(12.f));return 1;
 case YHA_RECOVERY_INPUT:f->input_checks++;e->result=0;return 1;
 default:return 0;
 }
}
#ifdef M2_NATURAL
unsigned m80_landing_recovery(uint32_t h,unsigned parameter);
#endif
YSL_EXPORT int gu_suction_blow_tick(uint32_t h,unsigned parameter){
#ifdef M2_NATURAL
 if(m80_landing_recovery(h,parameter))return 1;
#endif
 YamaGuSuctionBlow*f=&suction_blow;YamaGuBlowAdmission*b=&suction_blow_admission;
 if((parameter!=2&&parameter!=3)||!ysb_current(h)||
    yga16(h+0x250a)!=(parameter==2?25u:36u)){
  if(f->active&&f->hunter==h)ysb_exit(1);
  else if(b->hunter==h)b->accepted=0;
  return 0;
 }
 if(!f->active||f->invocation!=b->invocation){
  /* Verify all resources BEFORE native or private motion initialization. */
  const unsigned back[4]={1008,1009,1020,1016},front[4]={1005,1014,1006,1007};
  const unsigned*clips=parameter==2?front:back;
  for(unsigned k=0;k<4;k++)if(!ygs_resource(h,clips[k])){ysb_exit(2);return 0;}
  uint32_t landings=f->landings,recoveries=f->recoveries,exits=f->exits;
  *f=(YamaGuSuctionBlow){0};f->hunter=h;f->invocation=b->invocation;f->active=1;
  f->landings=landings;f->recoveries=recoveries;f->exits=exits;
  uint8_t*s=(uint8_t*)f->scratch;s[0x298]=2;s[0x299]=parameter==2?2:5;
  for(unsigned k=0;k<3;k++)*(float*)(s+0x200+4*k)=ysf_read(h+0x40+4*k)+ysf_shift(k);
  *(uint32_t*)(s+0x1f4)=yga32(h+0xfec);
  YamaLaunchOutput out={0};out.dispatch=ysb_launch_event;
  if(!(parameter==2?yama_hunter_front_launch(s,&out):yama_hunter_blow_launch(s,&out))){ysb_exit(3);return 0;}
  ysb_commit(s);ysf_immunity(h,2.f);return 1;
 }
 float dt=ysf_read(h+0x1c);uint32_t fn=yga32(yga32(h)+0x90);
 dt*=((float(*)(uint32_t))(uintptr_t)fn)(h);
 if(!ycg_finite(dt)||dt<0.f||dt>8.f){ysb_exit(4);return 0;}
 f->credit+=yama_source_delta(dt);
 while(f->credit>=1.f&&f->active){
  f->credit-=1.f;uint8_t*s=(uint8_t*)f->scratch;
  YamaBlowWall wall={0};
  *(uint16_t*)(s+0xbc)=((unsigned(*)(uint32_t))(MAIN+0x950bcc))(h+0x4b0)?0:1;
  *(int16_t*)(s+0x2e4)=(int16_t)yga16(h+0x13d6);
  if(s[0x1d5]==1){
   for(unsigned k=0;k<3;k++){
    float p=*(float*)(s+0x200+4*k),v=*(float*)(s+0x240+4*k)+*(float*)(s+0x250+4*k);
    ysf_write(h+0x1000+4*k,p-ysf_shift(k));ysf_write(h+0x40+4*k,p+v-ysf_shift(k));
   }
   *(float*)(s+0x2cc)=-1.e30f;float floor;
   float predicted_x=ysf_read(h+0x40),predicted_y=ysf_read(h+0x44),predicted_z=ysf_read(h+0x48);
   ((void(*)(uint32_t,unsigned))(MAIN+0x2e7aa0))(h,0);
   float wall_y=ysf_read(h+0x44);unsigned grounded=0;
   if(((unsigned(*)(uint32_t,float*,float))(MAIN+0x2a84d8))(h,&floor,63.f)){
    if(!ycg_finite(floor)){ysb_exit(5);return 0;}
    *(float*)(s+0x2cc)=floor;
    grounded=1;
   }
   float corrected_x=ysf_read(h+0x40),corrected_z=ysf_read(h+0x48);
   if(!ycg_finite(corrected_x)||!ycg_finite(corrected_z)||!ycg_finite(wall_y)){ysb_exit(5);return 0;}
   if(corrected_x!=predicted_x){wall.mask|=1;wall.x=corrected_x+ysf_shift(0);}
   if(corrected_z!=predicted_z){wall.mask|=2;wall.z=corrected_z+ysf_shift(2);}
   if(!grounded&&wall_y!=predicted_y){wall.mask|=4;wall.y=wall_y+ysf_shift(1);}
  }
  YamaHunterAirOutput out={0};out.context=&wall;out.dispatch=ysb_air_event;
  if(!(s[0x299]==2?yama_hunter_front_tick(s,&out):yama_hunter_followup_tick(s,&out))){ysb_exit(6);return 0;}
  ysb_wall_apply(s,&wall);
  f->ticks++;
  if(f->active){ysb_commit(s);ysf_immunity(h,(float)*(uint16_t*)(s+0x35e));}
 }
 return 1;
}
