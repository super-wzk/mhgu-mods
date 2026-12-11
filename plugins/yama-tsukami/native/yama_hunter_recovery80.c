/* Actual ordinary FU damage2/2 and2/5, not common3C quiet recovery.
 * GU40/4,5 already retain the directional launch, 32-native-unit floor
 * guard and body collision. At the landing-animation boundary FU continues
 * straight into CF/D8; GU instead permits a90-unit prone wait. Keep native
 * motion and collision, replace only that wait and the owned getup handler.
 * This lease never applies to suction40/36 or foreign hunter damage.
 */
typedef struct {
 uint32_t hunter,actor,generation,id,minor,active,landings,recoveries,revoked;
 uint32_t buffered,evades;
} YamaRecovery80;
static YamaRecovery80 recovery80;
EXPORT const YamaRecovery80*m80_hunter_recovery(void){return &recovery80;}
EXPORT unsigned m80_hunter_recovery_size(void){return sizeof(recovery80);}
static unsigned recovery80_current(uint32_t h){
 YamaRecovery80*r=&recovery80;
 if(!r->active||r->hunter!=h||!guard75_owned(h)||guard75.id!=r->id||
    guard75.actor!=r->actor||guard75.generation!=r->generation||
    (int16_t)*(uint16_t*)(uintptr_t)(h+0x13d6)<=0||
    *(uint16_t*)(uintptr_t)(h+0x2506)!=0x40||
    *(uint16_t*)(uintptr_t)(h+0x250a)!=r->minor){
  if(r->active&&r->hunter==h){r->active=0;r->revoked++;}
  return 0;
 }return 1;
}
EXPORT unsigned m80_landing_recovery(uint32_t h,unsigned parameter){
 if(parameter>1||!guard75_owned(h)||byte(h+5)!=2||
    *(uint16_t*)(uintptr_t)(h+0x2506)!=0x40||
    *(uint16_t*)(uintptr_t)(h+0x250a)!=4+parameter||
    (int16_t)*(uint16_t*)(uintptr_t)(h+0x13d6)<=0)return 0;
 if(((unsigned(*)(uint32_t))(MAIN+0x950bcc))(h+0x4b0)!=1)return 0;
 unsigned clip=((unsigned(*)(uint32_t))(MAIN+0x53a058))(h);
 if(clip!=(parameter?1009u:1006u))return 0;
 YamaRecovery80*r=&recovery80;
 unsigned landings=r->landings+1,recoveries=r->recoveries,revoked=r->revoked,evades=r->evades;
 *r=(YamaRecovery80){h,guard75.actor,guard75.generation,guard75.id,
    parameter?0x78u:0x77u,1,landings,recoveries,revoked,0,evades};
 ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x2831e0))(h,0x40,r->minor,0);
 return 1;
}
/* FU09A90D20 queries22/23 independently:6,18,12,24 ticks.
 * GU2A6710 queries corresponding1C/1D but gives the first precedence.
 * Assign the FU sum through the unscaled GU setter, including both skills.
 */
EXPORT unsigned m80_recovery_immunity(uint32_t h){
 typedef unsigned(*Skill)(uint32_t,unsigned);
 Skill q=(Skill)(MAIN+0x2864d4);
 return 6u+12u*(q(h,0x1c)!=0)+6u*(q(h,0x1d)!=0);
}
EXPORT unsigned m80_getup_tick(uint32_t h,unsigned parameter){
 if(parameter>1||!recovery80_current(h)||
    recovery80.minor!=(parameter?0x78u:0x77u))return 0;
 /* FU assigns2 throughout landing/getup; do not multiply this renewal by
  * evasion skills. GU's native getup otherwise explicitly assigns zero. */
 *(uint8_t*)(uintptr_t)(h+0x274a)|=1;
 ((void(*)(uint32_t,unsigned,float))(MAIN+0x2a6760))(h,1,4.f);
 if(byte(h+5)==0){
  uint32_t fn=read32(read32(h)+0x300);
  ((void(*)(uint32_t,unsigned))(uintptr_t)fn)(h,4);
  *(uint8_t*)(uintptr_t)(h+5)=1;
  ((void(*)(uint32_t,unsigned,float,float))(MAIN+0x281998))(h,parameter?1016u:1007u,parameter?0.f:2.f,0.f);
  fn=read32(read32(h)+0x634);
  ((void(*)(uint32_t,unsigned))(uintptr_t)fn)(h,1);
  return 1;
 }
 if(byte(h+5)!=1)return 1;
 if(((unsigned(*)(uint32_t))(MAIN+0x950bcc))(h+0x4b0)!=1){
  /*09A90E98: latch Cross at end-30, allow the queued evade at end-20.
   * Use GU's decoded evade command (285E2C, command0) and stamina
   * query (150 native=75 FU), never a guessed raw controller bit.
   * Source8864408 tests at-or-after, not a single crossing frame;
   * native280D70 retains that window (including native animation blend). */
  if(((unsigned(*)(uint32_t))(MAIN+0x2f1900))(h))return 1;
  typedef unsigned(*Frame)(uint32_t,float);
  Frame reached=(Frame)(MAIN+0x280d70);
  if(!recovery80.buffered&&reached(h,parameter?46.f:62.f)&&
     ((unsigned(*)(uint32_t,unsigned))(MAIN+0x285e2c))(h,0)&&
     ((unsigned(*)(uint32_t,unsigned))(MAIN+0x2a5cbc))(h,150))recovery80.buffered=1;
  if(recovery80.buffered&&reached(h,parameter?56.f:72.f)){
   uint32_t equipment=read32(h+0x13c4),fn=read32(read32(h)+0x178);
   unsigned drawn=((unsigned(*)(uint32_t))(uintptr_t)fn)(h);
   unsigned weapon=equipment?byte(equipment+0x4d4):255u;
   /* FU09A90DF0 declines a roll with drawn Lance/Gunlance. Their GU
    * classes are independently mapped3/9; other weapon/style action
    * bodies remain native. FU common25(3) -> GU common1/23(3). */
   if(!drawn||(weapon!=3&&weapon!=9)){
    recovery80.active=0;recovery80.evades++;
    ((void(*)(uint32_t,unsigned,unsigned,unsigned))(MAIN+0x2831e0))(h,1,0x23,0xc);
   }
  }
  return 1;
 }
 /* Native common-action service retains GU stun/status/style dispatch.
  * FU2/2 exits to6; FU2/5 exits to8. Do not send both directions to6. */
 unsigned immunity=m80_recovery_immunity(h);
 uint32_t fn=read32(read32(h)+0x7d4);
 recovery80.active=0;recovery80.recoveries++;
 ((void(*)(uint32_t,unsigned,unsigned,unsigned))(uintptr_t)fn)(h,0,parameter?8u:6u,0);
 ((void(*)(uint32_t,unsigned,float))(MAIN+0x2a6760))(h,1,(float)(2*immunity));
 return 1;
}
