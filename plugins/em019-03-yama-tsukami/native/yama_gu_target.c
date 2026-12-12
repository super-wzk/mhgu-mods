/* Native GU hunter eligibility follows C53E4..C5510, also used by Shen's
 * gu_hunter_input.c. This does not pretend GU fields are FU awareness flags.
 * Active/class/targetability services retain their native implementations.
 */
#ifndef YAMA_GU_TARGET_INCLUDED
#define YAMA_GU_TARGET_INCLUDED
typedef unsigned YamaTargetAddress;
#define YGT(t,p,o) (*(volatile t *)(unsigned long)((p)+(o)))
/* FU09A6B310..09A6D010: zero HP requests major3. GU2F0E4C..
 * 2F0EF8 ->2C17F8 ->hunter virtual518=2C22F0 requests major100.
 * GU's virtual88 only checks object activity, not this action. Supply the
 * source action to sensor/keep/contribution separately; do not alter opcode
 * 52/54 candidate rules or turn ordinary hit/airborne states into fainting.
 */
__attribute__((visibility("default"))) unsigned yama_gu_source_action(YamaTargetAddress player){
 if(!player)return 0;
 unsigned major=YGT(unsigned short,player,0x2506);
 return major==0x100?3u:major==0x40?2u:0u;
}
__attribute__((visibility("default"))) unsigned yama_gu_target_eligible(YamaTargetAddress base,YamaTargetAddress player,unsigned area){
 if(!player)return 0;
 YamaTargetAddress vt=YGT(YamaTargetAddress,player,0);
 YamaTargetAddress descriptor=((YamaTargetAddress(*)(YamaTargetAddress))(unsigned long)YGT(YamaTargetAddress,vt,20))(player);
 unsigned klass=YGT(unsigned,base+0x1898670,4);
 for(;descriptor;descriptor=YGT(YamaTargetAddress,descriptor,16))
  if(YGT(unsigned,descriptor,4)==klass)break;
 if(!descriptor)return 0;
 if(((int(*)(YamaTargetAddress))(unsigned long)YGT(YamaTargetAddress,vt,0x88))(player)!=1)return 0;
 if(((int(*)(unsigned))(unsigned long)(base+0x49240))(YGT(unsigned char,player,0x1051))!=0)return 0;
 return YGT(unsigned char,player,0x1054)==area;
}
#undef YGT
#endif
