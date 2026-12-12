/* Source effect requests only, not a GU renderer or replacement damage.
 * Preserve factory+local ID: IDs from different FU effect families are not
 * interchangeable with GU PEL IDs. 09B99708 and the parent trail branches.
 */
typedef struct {
    unsigned factory,kind,pitch,yaw,owner_index;
    float scale,position[3];
} ShenFuEffectRequest;
typedef struct {unsigned count;ShenFuEffectRequest request[4];} ShenFuEffectPlan;
typedef struct {
    unsigned subtype,event_stage,view_stage,mode,pitch,yaw,owner_index;
    int counter,lifetime;
    float position[3];
} ShenFuEffectInput;
static void shen_fx_request(ShenFuEffectPlan *out,const ShenFuEffectInput *in,
                            unsigned factory,unsigned kind,float scale) {
    ShenFuEffectRequest *r=&out->request[out->count++];
    r->factory=factory;r->kind=kind;r->pitch=factory==0x09c9bf08u?in->pitch&65535u:0;
    r->yaw=factory==0x09c753d0u?0:in->yaw&65535u;
    r->owner_index=factory==0x09c9bf08u?in->owner_index&255u:0;
    r->scale=scale;
    for(unsigned j=0;j<3;j++)r->position[j]=in->position[j];
}
void shen_fu_projectile_contact_plan(ShenFuEffectPlan *out,const ShenFuEffectInput *in) {
    out->count=0;
    if(in->event_stage!=in->view_stage || (in->subtype!=3 && in->subtype!=8))return;
    /* Source3 has an additional preceding service08884C9C; source8 skips it.
     * Sound/feedback calls are separate consumers and are not replaced here. */
    shen_fx_request(out,in,0x09c753d0u,1,0x1.cccccep-2f);
    shen_fx_request(out,in,0x09c7f520u,4,0x1.cccccep-2f);
    shen_fx_request(out,in,0x09c7f520u,9,3.f);
    if((short)in->mode==0)shen_fx_request(out,in,0x09c7f520u,11,3.f);
}
void shen_fu_projectile_trail_plan(ShenFuEffectPlan *out,const ShenFuEffectInput *in) {
    out->count=0;
    if((in->subtype!=3 && in->subtype!=5 && in->subtype!=8) || in->event_stage!=in->view_stage ||
       (in->subtype==8 && in->counter<141) ||
       in->counter<4 || in->counter>=in->lifetime-5 || in->counter%3!=2)return;
    shen_fx_request(out,in,0x09c9bf08u,27,1.f);
}
