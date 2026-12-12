/* Restricted local-pose consumer. Include after fu_pose_clock.c.
 * Requires one active primary channel; object capacity may be larger.
 * Native 954A68 reads root tracks; 951954's flags select 956AA0 or 955C84.
 * Does not advance GU clocks, evaluate hierarchy/collision, or move the world.
 * Root reference is an absolute sample, never an inferred displacement.
 */
typedef unsigned int PoseU32;
#include "motion_diagnostic.h"
#define POSE_FIELD(type,obj,off) (*(volatile type *)((unsigned char *)(obj)+(off)))
/* GU allocates channel capacity separately from active clips (constructor
 * 939754 defaults to four). Accept one active primary channel, not only a
 * one-channel allocation. Secondary clips remain unsupported. */
static int shen_gu_primary_only(void *workspace) {
    PoseU32 count=POSE_FIELD(PoseU32,workspace,0x4a4);
    if(count<1 || count>4)return 0;
    for(PoseU32 i=1;i<count;i++)
        if(POSE_FIELD(unsigned short,workspace,0x4b4+i*0x140)!=65535)return 0;
    return 1;
}

typedef struct {
    float saved_root[3], final_root[3], final_frame;
    PoseU32 queries, root_rebase;
} GuPoseReceipt;
/* A completed behavior may request idle before the next decision call.
 * The logic/clock still consumes that idle. During this scheduling bridge,
 * retain the last local pose instead of flashing idle frame zero. Explicit
 * idle behaviors, waiting at entry, and death still sample normally. */
static unsigned shen_gu_bridge_hold;
#ifdef SHEN_FULL_QUEST
#include "gu_idle_blend.c"
#endif
int shen_gu_pose_consume(void *workspace, PoseU32 main_base,
                        const FuPoseClock *clock, float ticks_per_frame,
                        GuPoseReceipt *receipt) {
    FuPosePlan plan;
    if(!__builtin_isfinite(ticks_per_frame) || !(ticks_per_frame>0)
       || !shen_fu_pose_plan(clock,&plan))return 0;
    if(!shen_gu_primary_only(workspace)
       || POSE_FIELD(unsigned short,workspace,0x4b4)==65535
       || POSE_FIELD(float,workspace,0x4f4)!=0
       || (POSE_FIELD(PoseU32,workspace,0x4bc)&~4u)!=1u)return 0;
    float frames[2];
    for(PoseU32 i=0;i<plan.count;i++) {
        frames[i]=plan.pose[i]/ticks_per_frame;
        if(!__builtin_isfinite(frames[i]) || frames[i]<0
           || frames[i]>POSE_FIELD(float,workspace,0x504))return 0;
    }
    if(shen_gu_bridge_hold) {
        for(PoseU32 j=0;j<3;j++)
            receipt->saved_root[j]=receipt->final_root[j]=POSE_FIELD(float,workspace,0x580+4*j);
        receipt->final_frame=frames[plan.count-1];
        receipt->queries=receipt->root_rebase=0;
        return 1;
    }
    float from=POSE_FIELD(float,workspace,0x514),to=POSE_FIELD(float,workspace,0x518);
    unsigned short flags=POSE_FIELD(unsigned short,workspace,0x4b6);
    /* Only the disabled root-aggregation path: no GU root-loop correction.
     * FU supplies its two absolute queries itself; native completion bits
     * must not run an additional GU wrap path during these point samples. */
    POSE_FIELD(unsigned short,workspace,0x4b6)=0;
    for(PoseU32 i=0;i<plan.count;i++) {
        POSE_FIELD(float,workspace,0x514)=frames[i];
        POSE_FIELD(float,workspace,0x518)=frames[i];
        ((void (*)(void *))(main_base+0x954a68))(workspace);
        for(PoseU32 j=0;j<3;j++) {
            float root=POSE_FIELD(float,workspace,0x580+4*j);
            if(!i)receipt->saved_root[j]=root;
            receipt->final_root[j]=root;
        }
        /* Preserve 951954's native pose-dispatch decision. Real enemies can
         * contribute scale mode through external +4AC even when the selected
         * motion itself has only root-disable/nonloop options. Do not clear
         * those flags or run 951954 wholesale (it would apply root motion twice). */
        PoseU32 pose_entry=(POSE_FIELD(PoseU32,workspace,0x4a8)&0x82004140u)
            ?0x955c84u:0x956aa0u;
        ((void (*)(void *))(main_base+pose_entry))(workspace);
    }
    POSE_FIELD(float,workspace,0x514)=from;
    POSE_FIELD(float,workspace,0x518)=to;
    POSE_FIELD(unsigned short,workspace,0x4b6)=flags;
#ifdef SHEN_FULL_QUEST
    shen_idle_blend_apply(workspace);
#endif
    receipt->final_frame=frames[plan.count-1];
    receipt->queries=plan.count;receipt->root_rebase=plan.root_rebase;
    return 1;
}

#ifdef SHEN_FULL_QUEST
/* Query the outgoing clip while its native cache is still installed. The
 * point sampler runs with root aggregation disabled: neither world movement
 * nor a second clock update is permitted here. Preserve the displayed pose
 * through a suppressed scheduling bridge, but retain the resampled old pose
 * for the subsequent explicit transition. */
static void shen_idle_before_play(void *obj,unsigned base,unsigned fu,unsigned starts) {
    ShenIdleBlend *s=&shen_idle_blend;
    unsigned old=s->source_fu;
    if(s->owner!=(unsigned)obj || !s->source_valid
       || !((fu==1 && old!=1) || (old==1 && (fu==4 || fu==5 || fu==6))))return;
    unsigned count=POSE_FIELD(unsigned,obj,0x490);
    unsigned char *bones=(unsigned char *)POSE_FIELD(unsigned,obj,0x494);
    if(!bones || !count || count>64)return;
    for(unsigned j=0;j<count;j++)for(unsigned k=0;k<12;k++)
        s->displayed[j][k]=POSE_FIELD(float,bones+j*0xa0,0x60+4*k);
    if(s->remaining) {
        for(unsigned j=0;j<count;j++)for(unsigned k=0;k<12;k++)s->from[j][k]=s->displayed[j][k];
        s->interrupted++;
    } else {
        FuPoseClock clock=s->source_clock;GuPoseReceipt receipt;
        clock.increment=0;
        float root[3];for(unsigned k=0;k<3;k++)root[k]=POSE_FIELD(float,obj,0x580+4*k);
        shen_idle_resampling=1;
        int ok=shen_gu_pose_consume(obj,base,&clock,s->source_ratio,&receipt);
        shen_idle_resampling=0;
        if(ok) {
            for(unsigned j=0;j<count;j++)for(unsigned k=0;k<12;k++)
                s->from[j][k]=POSE_FIELD(float,bones+j*0xa0,0x60+4*k);
            s->resamples++;s->captured_tick=clock.current;
        }
        for(unsigned j=0;j<count;j++)for(unsigned k=0;k<12;k++)
            POSE_FIELD(float,bones+j*0xa0,0x60+4*k)=s->displayed[j][k];
        for(unsigned k=0;k<3;k++)POSE_FIELD(float,obj,0x580+4*k)=root[k];
        if(!ok)return;
    }
    s->captured_starts=starts;s->captures++;
}
#endif
