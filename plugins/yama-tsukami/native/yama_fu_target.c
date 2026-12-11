/* FU species58, call[2]: opcode52 (09AC1678), opcode54 (09ABB8B8)
 * and opcode13 (09ABA858). Inputs are normalized FU values, not GU offsets.
 * Species58's scene-link table at09BC8C74+58*1D0 is NULL: stage equality
 * exactly implements09ABE888 for this species. Other species must not use it.
 * Candidate-mask/priority/distance producers are deliberately separate.
 * Unlike Shen's opcode53, opcode52 does NOT filter player+4 bit0 and does
 * NOT round-robin when the first zero priority survives all comparisons.
 */
#ifndef YAMA_FU_TARGET_INCLUDED
#define YAMA_FU_TARGET_INCLUDED
typedef struct {
 unsigned present,stage,flags;
 int priority;
 float cached_distance;
} YamaTargetCandidate;
typedef struct {
 unsigned candidate_mask,stage;
 YamaTargetCandidate hunters[4];
} YamaTargetInput;

__attribute__((visibility("default"))) unsigned yama_target_select(const YamaTargetInput*in){
 unsigned eligible[4],count=0;
 if(!(in->candidate_mask&255u))return 255;
 for(unsigned pass=0;pass<3;pass++){
  count=0;
  for(unsigned k=0;k<4;k++){
   const YamaTargetCandidate*h=&in->hunters[k];
   if(!(in->candidate_mask&(1u<<k))||!h->present||
      (unsigned short)h->stage!=(unsigned short)in->stage)continue;
   if(pass<2&&h->priority<(pass?30000:50000))continue;
   eligible[count++]=k;
  }
  if(!count)continue;
  unsigned chosen=eligible[0];
  if(count==1)return chosen;
  if(pass<2){
   for(unsigned j=1;j<count;j++)if(in->hunters[chosen].cached_distance<in->hunters[eligible[j]].cached_distance)chosen=eligible[j];
   return chosen;
  }
  int zero_first=in->hunters[chosen].priority==0;
  for(unsigned j=1;j<count;j++)if(in->hunters[chosen].priority<in->hunters[eligible[j]].priority){chosen=eligible[j];zero_first=0;}
  return zero_first?255:chosen;
 }
 return 255;
}
__attribute__((visibility("default"))) unsigned yama_target_usable(const YamaTargetInput*in,unsigned selected){
 if(selected==255)return 0;
 /* Only four registry slots exist in this normalized contract. */
 if(selected>=4)return 0;
 const YamaTargetCandidate*h=&in->hunters[selected];
 return h->present&&(unsigned short)h->stage==(unsigned short)in->stage&&(h->flags&1u);
}
__attribute__((visibility("default"))) unsigned yama_target_remembered(unsigned selected){
 selected=(unsigned char)selected;return selected==255?255:selected&15u;
}
#endif
