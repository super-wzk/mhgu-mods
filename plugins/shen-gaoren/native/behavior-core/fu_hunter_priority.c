/* Task09AD2AF8. Inputs are supplied registry/parameter records, not GU fields.
 * Producer parameter-category selection and update scheduling are separate.
 * Keep the original strict cap: reject >=cap, do not saturate to cap. */
#ifndef SHEN_FU_HUNTER_PRIORITY_C
#define SHEN_FU_HUNTER_PRIORITY_C
typedef unsigned int PriorityU32;
typedef struct {
    PriorityU32 present,flags,player_action,entity_stage,player_stage,slot,mask;
    int old_priority,increment,cap,old_timer,table_timer;
} FuHunterPriorityInput;
typedef struct {int priority;PriorityU32 mask;int timer;} FuHunterPriorityOutput;
void shen_hunter_priority_add(const FuHunterPriorityInput *in,FuHunterPriorityOutput *out) {
    int value=in->old_priority;
    out->priority=value;out->mask=(unsigned char)in->mask;out->timer=(short)in->old_timer;
    if(!in->present || !(in->flags&1u) || (unsigned char)in->player_action==3)return;
    /* MIPS ADDU wraps without a signed overflow trap. */
    int sum=(int)((PriorityU32)value+(PriorityU32)in->increment);
    if(sum<in->cap)value=sum;
    out->priority=value;
    if(value>=9000 && (unsigned short)in->entity_stage==(unsigned short)in->player_stage) {
        out->mask=(unsigned char)(out->mask|(1u<<((unsigned char)in->slot&31u)));
        out->timer=(short)in->table_timer;
    }
}
#endif
