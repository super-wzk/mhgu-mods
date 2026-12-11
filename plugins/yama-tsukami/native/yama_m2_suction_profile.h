/* Opt-in numerical profile; preserve old Entry/Runtime ABI and old roots.
 * Special clips and blends use the source rotation helper. Live actor scale
 * remains explicitly1; nonunit input is rejected by the special player. */
#include "yama_fu_suction_numeric.h"
#ifdef M2_NATURAL
#include "yama_fu_root_sample.c"
#define ENTRY_ROOT_SAMPLE(slot,time,k) yama_root_sample(recovery_slots[slot],time,k)
#endif
#ifdef M2_REMAINING
#include "yama_remaining_root_data.h"
#define YAMA_REMAINING_ROOT(slot,frame,k,other) (recovery_slots[slot]==52?remaining_roots[frame][k]: \
 (recovery_slots[slot]>=46&&recovery_slots[slot]<=48?rotation_roots[rotation_root_offsets[recovery_slots[slot]-46]+(frame)][k]:  (recovery_slots[slot]==2?ground_roots[ground_root_offsets[0]+(frame)][k]:  (recovery_slots[slot]==51?ground_roots[ground_root_offsets[1]+(frame)][k]:  (recovery_slots[slot]==53?ground_roots[ground_root_offsets[2]+(frame)][k]:  (recovery_slots[slot]==54?ground_roots[ground_root_offsets[3]+(frame)][k]:(other)))))))
#define YAMA_REMAINING_CLIP(id) ((id)==2||(id)==51||(id)==52||(id)==53||(id)==54||((id)>=46&&(id)<=48))
#else
#define YAMA_REMAINING_ROOT(slot,frame,k,other) (other)
#define YAMA_REMAINING_CLIP(id) 0
#endif
#ifdef M2_BUGS
#include "yama_release_root_data.h"
/* Only new release tracks use independent original-key interpolation.
 * Retain the accepted installed root path for all existing tracks. */
#define ENTRY_ROOT_VALUE(slot,frame,k) YAMA_REMAINING_ROOT(slot,frame,k,((recovery_slots[slot]==49||recovery_slots[slot]==50)?release_roots[release_root_offsets[recovery_slots[slot]-49]+(frame)][k]:pose_external_frames[(root_offsets[slot]+frame)*48+1].p[k]))
#define YAMA_RELEASE_ROOT_CLIP(id) ((id)>=40&&(id)<=45||(id)==49||(id)==50)
#else
#define YAMA_RELEASE_ROOT_CLIP(id) ((id)>=40&&(id)<=45)
#endif
#define ENTRY_ROOT_ROTATION(yaw,ss,cc) do { \
 if(YAMA_REMAINING_CLIP(recovery_slots[s->ch[0].slot])||YAMA_RELEASE_ROOT_CLIP(recovery_slots[s->ch[0].slot])|| \
    (s->ch[0].mode&&(YAMA_REMAINING_CLIP(recovery_slots[s->ch[0].oldslot])||YAMA_RELEASE_ROOT_CLIP(recovery_slots[s->ch[0].oldslot])))) \
  suction_root_rotation(yaw,ss,cc); \
 else {float a=((yaw)&65535)*0.00009587380255199969f;*(ss)=sn(a);*(cc)=cs(a);} \
 }while(0)
#define YAMA_ACTION_ELAPSED(s) suction_action_elapsed((s)->starts[0],(s)->blends[0])
