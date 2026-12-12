/* FU species58 tolerance row09BBF3D0, consumers09ACC170..09ACC430.
 * Paralysis110, KO11A, sleep124 and poison138 all have signed initial=-1.
 * Every source accumulator rejects initial<=0, before adding or dispatching.
 * 12E is an independent channel and is deliberately not handled here.
 * Filter GU incoming status amounts before9A34C; ordinary damage is untouched.
 * Three additional native buildup channels are also excluded; exact GU
 * names are not inferred from numeric field offsets.
 */
typedef struct {
 uint32_t actor,generation,passes,filtered_mask;
 uint32_t rejected[7];
} YamaSpecial74;
static YamaSpecial74 special74_states[CAPACITY];
EXPORT unsigned m74_external_immune(uint32_t actor);
/* Native 71078 returns a read-only view into dttune+64. The donor's four
 * status blocks must not survive simply because this pass added no buildup.
 * Give the owned actor its own view; allocation, frees and every foreign
 * actor still see the original resource. Tranquilizer+44 is preserved. */
static uint32_t special75_views[CAPACITY][0x80/4];
EXPORT uint32_t m75_status_view(uint32_t actor,uint32_t original,uint32_t caller){
 /* Only audited status readers receive this short parameter view. Other
  * 71078 consumers may read larger resource layouts and keep the original. */
 unsigned pc=caller-MAIN;
 if(!((pc>=0xa2200&&pc<0xa3000)||(pc>=0xa3998&&pc<0xa3b18)))return original;
 if(!original||!m74_external_immune(actor))return original;
 Instance*i=find(actor);uint32_t*v=special75_views[i-runtime.instances];
 for(unsigned k=0;k<0x80/4;k++)v[k]=read32(original+4*k);
 v[0x34/4]=v[0x38/4]=v[0x3c/4]=v[0x40/4]=0;
 return (uint32_t)(uintptr_t)v;
}
EXPORT const YamaSpecial74*m74_special_states(void){return special74_states;}
EXPORT unsigned m74_special_size(void){return sizeof(YamaSpecial74);}
/* FU09AD3EF8 excludes species58 at09AD4034 before consulting the external
 * flash/cone registry. GU A1B44 is the corresponding pending/duration setter
 * (native C3C64 external-cone producer and CC61C/CC634 scene restore).
 * Scope at the setter, before native duration, tolerance count or pending
 * state is written. Construction/restore without an active owner falls back.
 */
EXPORT unsigned m74_external_immune(uint32_t actor){
 Instance*i=find(actor);
 return i&&(i->status==RUNNING||i->status==HANDOFF)&&!i->reason&&i->body&&
   read32(actor+0x1428)==i->body&&(int32_t)read32(i->body+0x370)>0&&
   owner_ok(&i->binding,actor,i->generation);
}
EXPORT unsigned m74_filter_status(uint32_t actor){
 Instance*i=find(actor);
 if(!i||(i->status!=RUNNING&&i->status!=HANDOFF)||i->reason||!i->body||
    read32(actor+0x1428)!=i->body||(int32_t)read32(i->body+0x370)<=0||
    !owner_ok(&i->binding,actor,i->generation))return 0;
 YamaSpecial74*s=&special74_states[i-runtime.instances];
 if(s->generation!=i->generation)*s=(YamaSpecial74){.actor=actor,.generation=i->generation};
 const uint16_t offsets[7]={0x4c8,0x4ca,0x4cc,0x4d2,0x4d8,0x4da,0x4dc};
 s->passes++;s->filtered_mask=0;
 for(unsigned k=0;k<7;k++){
  int16_t*p=(int16_t*)(uintptr_t)(i->body+offsets[k]);
  if(*p){s->rejected[k]++;s->filtered_mask|=1u<<k;*p=0;}
 }
 tranq92_incoming(i);
 return 1;
}
