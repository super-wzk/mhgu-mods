/* Restricted movement + pose adapter, shared by offline and runtime callers.
 * Include after fu_pose_clock, gu_pose_consumer, gu_pose_hierarchy,
 * fu_root_interval. No GU autonomous clock advancement.
 * Native 954A68 owns world displacement; adapter never writes XYZ directly.
 * Runtime caller defers final matrices/callbacks to the original wrapper.
 * Copy-in/out, collision and lifecycle remain external obligations.
 * Unblended single-channel path only. Saved pose root is retained as evidence,
 * never treated as the preceding entity position or another world delta.
 */
typedef struct { PoseU32 owner, serial, have_serial; } GuRootState;
typedef struct {
    FuPoseClock clock;
    float ticks_per_frame;
    PoseU32 serial, slot;
} GuRootRequest;
typedef struct {
    GuPoseReceipt pose;
    float from, to, local_delta[3], world_delta[3];
    float next;
    PoseU32 next_flags;
} GuRootReceipt;
static int shen_gu_root_step_impl(void *workspace, PoseU32 main_base, GuRootState *state,
                     const GuRootRequest *req, GuRootReceipt *out, unsigned defer_hierarchy) {
    FuPosePlan plan;FuRootInterval interval;
    float ratio=req->ticks_per_frame;
    if(SHEN_BAD(workspace,(state->have_serial && (state->owner!=(PoseU32)workspace
        || req->serial!=state->serial+1u)),301)
       || SHEN_BAD(workspace,!__builtin_isfinite(ratio) || !(ratio>0),302)
       || SHEN_BAD(workspace,!shen_fu_pose_plan(&req->clock,&plan),303)
       || SHEN_BAD(workspace,!shen_fu_root_interval(req->clock.current,req->clock.increment,&interval),304)
       || !shen_gu_hierarchy_valid(workspace,main_base)
       || SHEN_BAD(workspace,!shen_gu_primary_only(workspace),305)
       || SHEN_BAD(workspace,POSE_FIELD(unsigned short,workspace,0x4b4)!=req->slot || req->slot==65535,306)
       || SHEN_BAD(workspace,POSE_FIELD(float,workspace,0x4f4)!=0,307)
       || SHEN_BAD(workspace,(POSE_FIELD(PoseU32,workspace,0x4bc)&~4u)!=1u,308)
       || SHEN_BAD(workspace,POSE_FIELD(float,workspace,0x13a8)!=1,309)
       /* Wrapper 72170 can add another root/velocity displacement. Its
        * eligibility is unsupported until that path is connected explicitly. */
       || SHEN_BAD(workspace,(POSE_FIELD(PoseU32,workspace,0x13c0)&0x8002)==0x8000,310))return 0;
    float end=POSE_FIELD(float,workspace,0x504);
    float from=interval.from/ratio,to=interval.to/ratio;
    if(!__builtin_isfinite(end) || !(end>0)
       || !__builtin_isfinite(from) || !__builtin_isfinite(to)
       || from<0 || to>end) {shen_diag_bad(workspace,311);return 0;}
    for(PoseU32 i=0;i<plan.count;i++) {
        float t=plan.pose[i]/ratio;
        if(!__builtin_isfinite(t) || t<0 || t>end) {shen_diag_bad(workspace,312);return 0;}
    }
    float before[3];
    for(PoseU32 i=0;i<3;i++)before[i]=POSE_FIELD(float,workspace,0x40+i*4);
    float old_from=POSE_FIELD(float,workspace,0x514);
    float old_to=POSE_FIELD(float,workspace,0x518);
    unsigned short old_flags=POSE_FIELD(unsigned short,workspace,0x4b6);
    POSE_FIELD(unsigned short,workspace,0x4b6)=0;
    /* Reset native root baseline to this call's FU interval start. This also
     * prevents stale prior-clip/end-of-loop roots from becoming displacement. */
    POSE_FIELD(float,workspace,0x514)=from;
    POSE_FIELD(float,workspace,0x518)=from;
    ((void (*)(void *))(main_base+0x954a68))(workspace);
    shen_diag_mark(workspace,15);
    float baseline[3];
    for(PoseU32 i=0;i<3;i++)baseline[i]=POSE_FIELD(float,workspace,0x580+i*4);
    POSE_FIELD(PoseU32,workspace,0x4bc)&=~1u;
    POSE_FIELD(float,workspace,0x514)=to;
    POSE_FIELD(float,workspace,0x518)=to;
    ((void (*)(void *))(main_base+0x954a68))(workspace);
    shen_diag_mark(workspace,16);
    for(PoseU32 i=0;i<3;i++) {
        out->local_delta[i]=POSE_FIELD(float,workspace,0x580+i*4)-baseline[i];
        out->world_delta[i]=POSE_FIELD(float,workspace,0x40+i*4)-before[i];
    }
    POSE_FIELD(PoseU32,workspace,0x4bc)|=1u;
    POSE_FIELD(float,workspace,0x514)=old_from;
    POSE_FIELD(float,workspace,0x518)=old_to;
    POSE_FIELD(unsigned short,workspace,0x4b6)=old_flags;
    /* All consumer preconditions checked above, before the first write. */
    int pose_ok=defer_hierarchy
        ?shen_gu_pose_consume(workspace,main_base,&req->clock,ratio,&out->pose)
        :shen_gu_pose_hierarchy(workspace,main_base,&req->clock,ratio,&out->pose);
    if(!pose_ok) {
        shen_diag_bad(workspace,313);return 0;
    }
    shen_diag_mark(workspace,17);
    out->from=interval.from;out->to=interval.to;
    out->next=plan.next;out->next_flags=plan.flags;
    state->owner=(PoseU32)workspace;state->serial=req->serial;state->have_serial=1;
    return 1;
}

int shen_gu_root_step(void *workspace, PoseU32 main_base, GuRootState *state,
                     const GuRootRequest *req, GuRootReceipt *out) {
    return shen_gu_root_step_impl(workspace,main_base,state,req,out,0);
}

/* Same interval service for the FU forward handler's distance budget.
 * Query-only: root aggregation stays disabled and XYZ is never written.
 * The subsequent motion phase re-establishes its own baseline. */
int shen_gu_root_measure(void *workspace,PoseU32 main_base,const FuPoseClock *clock,
    float ratio,float *local_z) {
    FuRootInterval interval;
    if(!__builtin_isfinite(ratio) || !(ratio>0)
       || !shen_fu_root_interval(clock->current,clock->increment,&interval)
       || !shen_gu_primary_only(workspace)
       || (POSE_FIELD(PoseU32,workspace,0x4bc)&~4u)!=1u
       || POSE_FIELD(float,workspace,0x4f4)!=0)return 0;
    float a=interval.from/ratio,b=interval.to/ratio;
    float end=POSE_FIELD(float,workspace,0x504);
    if(!__builtin_isfinite(a) || !__builtin_isfinite(b) || !__builtin_isfinite(end)
       || a<0 || b>end)return 0;
    float old_a=POSE_FIELD(float,workspace,0x514),old_b=POSE_FIELD(float,workspace,0x518);
    unsigned short flags=POSE_FIELD(unsigned short,workspace,0x4b6);
    POSE_FIELD(unsigned short,workspace,0x4b6)=0;
    POSE_FIELD(float,workspace,0x514)=a;POSE_FIELD(float,workspace,0x518)=a;
    ((void (*)(void *))(main_base+0x954a68))(workspace);
    float first=POSE_FIELD(float,workspace,0x588);
    POSE_FIELD(float,workspace,0x514)=b;POSE_FIELD(float,workspace,0x518)=b;
    ((void (*)(void *))(main_base+0x954a68))(workspace);
    *local_z=POSE_FIELD(float,workspace,0x588)-first;
    POSE_FIELD(float,workspace,0x514)=old_a;POSE_FIELD(float,workspace,0x518)=old_b;
    POSE_FIELD(unsigned short,workspace,0x4b6)=flags;
    return 1;
}
