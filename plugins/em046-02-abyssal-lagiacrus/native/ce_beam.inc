/* The SDK attack is an opaque ID. Only the GU 48C4F0 carrier provides
 * the native attack scaling and the live shell reference. */
typedef struct {
    float previous[3],current[3],radius,duration;
    uint16_t power,amount;
    uint32_t status;
} CeSweep;
_Static_assert(sizeof(CeSweep)==40,"WorldCapsuleSweep ABI");
extern uint32_t abyssal_attack_spawn(uint32_t,uint32_t,const void*,uint32_t,uint16_t,uint8_t);
extern bool abyssal_attack_sweep(uint32_t,uint32_t,const CeSweep*,uint32_t);
extern void abyssal_attack_cancel(uint32_t,uint32_t);
static bool ce_local;
static uint32_t ce_root;
static struct {
    uint32_t owner,id,slot,targets;
    CeSweep sweep;
    bool live;
} beam;
static void ce_cancel_beam(void){
    if(beam.id)abyssal_attack_cancel(beam.owner,beam.id);
    beam.id=0;
}
uint32_t ce_shell_root(uint32_t actor){
    if(!actor || actor!=ce.actor || !ce_root || (read32(ce_root+80)&0x51)!=1)return 0;
    return ce_root;
}
static void ce_sweep_beam(void){
    if(!beam.live || !ce_local || !shell16_owned() || beam.owner!=shell16.owner ||
       !read8(beam.owner+0x7420) || !(readf(shell16.object+28)>0))return;
    if(!beam.id){
        uint32_t root=ce_shell_root(beam.owner);
        if(!root || read32(shell16.object+4996)!=root)return;
        uint32_t hds=((uint32_t(*)(uint32_t))(MAIN+0x48aa10))(root);
        uint32_t hts=((uint32_t(*)(uint32_t))(MAIN+0x48aa60))(root);
        if(!hds||!hts||(read32(hds+80)&0x51)!=1||(read32(hts+80)&0x51)!=1)return;
        const void *row=((const void*(*)(uint32_t,unsigned))read32(read32(hds)+68))(hds,beam.slot);
        if(!row)return;
        beam.id=abyssal_attack_spawn(beam.owner,hts,row,1,65535,beam.targets);
        if(!beam.id)return;
        init_log("[Ceadeus] beam actor=%x id=%u subtype=%u row=%u\n",beam.owner,beam.id,shell16.rule.subtype,beam.slot);
    }
    /* 016 uses the two ends of a single capsule every update. The SDK
     * submits those same two world-space points to GU's segment solver. */
    memcpy(beam.sweep.previous,shell16.pose.anchor,12);
    memcpy(beam.sweep.current,shell16.pose.endpoint,12);
    if(!abyssal_attack_sweep(beam.owner,beam.id,&beam.sweep,1))ce_cancel_beam();
}
