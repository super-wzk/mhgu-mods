/* Native playback and dynamic-bank adapter for the already converted source
 * body clips. This is a body/aim consumer, not an equipment animation channel.
 * No new persistent guest scratch or global camera owner is introduced. */
#include "water_bow_aim.h"
#include "../build/weapon-bow/body/water_bow_body_data.h"
#include "../build/weapon-bow/motion-development/water_bow_roots.h"
static unsigned water_bow_logical(uint32_t actor) {
    unsigned peer=water_bow_net_motion(actor);if(peer)return peer;
    return owned(actor) && water_bow_active() && !forced(actor) &&
        u8(actor+0x1054)==s.area && water_bow_type(actor) &&
        u16(actor+0x4b4)==bow_motion.bank*256+bow_motion.clip?bow_motion.motion:0;
}

static inline bool water_bow_motions_bind(uint32_t actor) {
    if(bow_motion.resource && bow_motion.resource==bow_motion.validated &&
       bow_motion.bank>=8 && bow_motion.bank<16 &&
       u32(actor+0xf04+4*bow_motion.bank)==bow_motion.resource)return true;
    if(!bow_motion.resource) {
        static const char path[]="player\\mot\\water\\bow_body";
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        if(!active_cpu || in_call || !fn)return false;
        uint32_t sp=active_cpu->r[13],out=(sp-64)&~15u;
        if(!span(out,64))return false;
        uint8_t saved[64];memcpy(saved,(void*)(GB+out),64);
        memcpy((void*)(GB+out),path,sizeof path);active_cpu->r[13]=out;
        uint32_t args[]={manager,MAIN+0x2125210,out,1},r=0;
        bool ok=call(fn,args,4,NULL,0,&bow_motion.resource);
        memcpy((void*)(GB+out),saved,64);active_cpu->r[13]=sp;
        if(!ok || !bow_motion.resource)return false;
        if(!(read32(bow_motion.resource+0x50)&1)) {
            invoke(0x887660,bow_motion.resource,0,0,0,&r);bow_motion.resource=0;return false;
        }
    }
    uint32_t r=0;
    if(bow_motion.resource!=bow_motion.validated) {
        for(unsigned clip=0;clip<70;clip++)
            if(!invoke(0xb49e54,bow_motion.resource,clip,0,0,&r) || !r)return false;
        bow_motion.validated=bow_motion.resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(actor+0xf04+4*bank);
        if(value==bow_motion.resource){bow_motion.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,actor,bow_motion.resource,available,0,&r) ||
       u32(actor+0xf04+available*4)!=bow_motion.resource)return false;
    bow_motion.bank=available;return true;
}
static inline bool water_bow_motions_stop_aim(uint32_t actor);
static inline bool water_bow_motions_play(uint32_t actor,unsigned motion,float blend,float start) {
    unsigned clip=water_bow_clip(motion);uint32_t r=0;
    if(clip==~0u || !water_bow_motions_bind(actor))return false;
    /*JP227873C clears secondary channels before playing channel0;
     *2864D14 then restores weights1/0. GU954640 changes only the selected
     *channel, so a previous aim overlay otherwise survives into melee,
     *evade, draw/recovery and ordinary idle. AIM_PAIR can reapply it below. */
    if(!water_bow_motions_stop_aim(actor))return false;
    uint32_t args[]={actor,0,bow_motion.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(actor+0x4b4)!=bow_motion.bank*256+clip)return false;
    bow_motion.motion=motion;bow_motion.clip=clip;bow_motion.previous=start;s.plays++;return true;
}
static inline bool water_bow_motions_aim(uint32_t actor,unsigned up,unsigned down,int8_t aim) {
    WaterBowAimPose p=water_bow_aim_pose(up,down,aim,f32(actor+0x500),bow_motion.aim_enabled);
    if(p.play) {
        unsigned clip=water_bow_clip(p.motion);uint32_t r=0;
        if(clip==~0u || u32(actor+0x4a4)<2 || !water_bow_motions_bind(actor))return false;
        uint32_t args[]={actor,1,bow_motion.bank*1000+clip,0};float fp[]={0,(float)p.frame,1};
        bow_motion.overlay_call=true;
        bool ok=call(MAIN+0x53a06c,args,4,fp,3,&r);
        bow_motion.overlay_call=false;
        if(!ok || !r || u16(actor+0x5f4)!=bow_motion.bank*256+clip)return false;
    }
    /* JP2864D04 writes current-pose298 + channel*140. GU954704's
     * corresponding current-pose weight is4F8 (channel1:638). 510/650
     * instead belong to the outgoing pose; GU951CB8 advances those during
     * crossfade cleanup. Writing them leaves both current poses at100%.
     * Preserve the source's signed-extreme behavior (no added clamp). */
    putf(actor+0x4f8,p.base_weight);putf(actor+0x638,p.aim_weight);
    bow_motion.aim_enabled=p.enabled;return true;
}
static inline bool water_bow_motions_stop_aim(uint32_t actor) {
    /*53A1C4 -> actor virtualC4(channel1). Same native channel owner as body
     * playback; no detached pose or second model controller is fabricated. */
    uint32_t r=0,args[]={actor,65535,0};float fp[]={0,0,1};
    if(!call(MAIN+0x53a1c4,args,3,fp,3,&r))return false;
    putf(actor+0x4f8,1);putf(actor+0x638,0);bow_motion.aim_enabled=false;
    return true;
}
