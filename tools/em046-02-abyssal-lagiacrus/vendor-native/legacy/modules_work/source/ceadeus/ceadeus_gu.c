/* Native service mapping reused from current WaterAbyssal, not a guest runner.
 * The lifecycle owner must mount the source bank and call only supported
 * source actions; an unsupported request returns0 without donor fallback. */
#include "ceadeus_gu.h"
#include "ceadeus_ai.h"
#include "ceadeus_hit_data.h"
#include "ceadeus_turn_math.h"
#include <string.h>

static uint32_t read32(const CeGu *g,uint32_t address) {
    uint32_t value;memcpy(&value,(void *)(g->guest_base+address),4);return value;
}
static uint8_t read8(const CeGu *g,uint32_t address) {
    return *(uint8_t *)(g->guest_base+address);
}
static uint16_t read16(const CeGu *g,uint32_t address) {
    uint16_t value;memcpy(&value,(void *)(g->guest_base+address),2);return value;
}
static float readf(const CeGu *g,uint32_t address) {
    float value;memcpy(&value,(void *)(g->guest_base+address),4);return value;
}
static uint32_t invoke(CeGu *g,uint32_t rva,const uint32_t *args,uint32_t n,
    const float *fp,uint32_t nf) {
    uint32_t result=0;
    if(g->failed)return 0;
    if(!g->call(g->call_context,rva,args,n,fp,nf,&result))g->failed=1;
    return result;
}
static void write32(CeGu *g,uint32_t address,uint32_t value) {
    memcpy((void *)(g->guest_base+address),&value,4);
}
static void writef(CeGu *g,uint32_t address,float value) {
    memcpy((void *)(g->guest_base+address),&value,4);
}
static uint16_t source_angle(float radians) {
    /* 205D138/205D318: two separate rounded operations, not a folded
     * radians-to-angle multiplier. Negative values also add +0.5. */
    return (uint16_t)(int32_t)(((radians*65536.0f)/6.2831854820251465f)+.5f);
}
static uint16_t target_yaw(CeGu *g,uint32_t record) {
    return source_angle(atan2f(readf(g,record+0x1d0)-readf(g,record+64),
        readf(g,record+0x1d8)-readf(g,record+72)));
}
static unsigned turn_base(CeGu *g,uint32_t table) {
    uint32_t record=read32(g,g->actor+0x1428);
    unsigned small=read8(g,record+0x338)!=0;
    float begin=small?0:readf(g,table),end=readf(g,table+(small?8:4));
    if((small && end<=0) || (!small && begin==0 && end==0))end=readf(g,g->actor+0x504);
    return ce_source_turn_base(begin,end,read16(g,table+(small?14:12)),readf(g,g->actor+0x50c));
}
static float source_interval(CeGu *g,float begin,float end) {
    uint32_t actor=g->actor;
    float previous=readf(g,actor+0x500),current=readf(g,actor+0x4fc);
    float fraction=ce_source_turn_fraction(begin,end,previous,current,
        readf(g,actor+0x504),readf(g,actor+0x508));
    if(!(read32(g,actor+0x13c0)&1)) {
        float blend=readf(g,actor+0x4f4),dt=readf(g,actor+28),rate=readf(g,actor+0x50c);
        if(blend>0 && blend-rate*dt>0)fraction=0;
        else if(blend>0 && blend-dt<0) {
            float elapsed=current>=previous?current-previous:
                (readf(g,actor+0x504)-previous)+(current-readf(g,actor+0x508));
            if(current>=begin && current<=end+elapsed && dt!=0)
                fraction=-fmaf(blend-dt,rate,-previous)/dt;
        }
    }
    return fraction;
}
static void turn_step(CeGu *g,uint32_t table) {
    uint32_t actor=g->actor,record=read32(g,actor+0x1428);
    unsigned small=read8(g,record+0x338)!=0,flags=read16(g,record+0x336);
    float begin=small?0:readf(g,table),end=readf(g,table+(small?8:4));
    uint32_t window=small?end>0:(begin!=0 || end!=0);
    if(!window)end=readf(g,actor+0x504);
    /* GU+4FC current, +500 previous. Do not copy the obsolete reversed
     * wiring from an earlier WaterAbyssal adapter. */
    float previous=readf(g,actor+0x500),rate=readf(g,actor+0x50c);
    float fraction=window?source_interval(g,begin,end):1;
    uint32_t yaw=read32(g,record+0x54),target=read32(g,record+0x200);
    unsigned speed=ce_source_turn_speed(turn_base(g,table),(int16_t)(target-yaw),
        flags,end,previous,rate,fraction);
    if(speed || small || !window)
        write32(g,record+0x54,ce_source_turn_yaw(yaw,target,flags,speed,readf(g,actor+28)));
}
static uint32_t turn_begin(CeGu *g,unsigned index,unsigned flags,int offset) {
    uint32_t record=read32(g,g->actor+0x1428),table=g->turn_table+64*index;
    uint32_t target=(uint32_t)target_yaw(g,record)+(uint32_t)offset;
    uint16_t bits=(uint16_t)flags;
    if(!g->turn_table){g->failed=1;return 0;}
    memcpy((void *)(g->guest_base+record+0x336),&bits,2);
    *(uint8_t *)(g->guest_base+record+0x338)=0;
    write32(g,record+0x200,target);
    uint32_t args[]={g->actor,table,(uint32_t)(int32_t)(int16_t)(target-read16(g,record+0x54))};
    invoke(g,0x77370,args,3,NULL,0);
    if(g->failed)return 0;
    turn_step(g,table);
    if(read8(g,record+0x338) && !(flags&8))invoke(g,0xc0644,args,1,NULL,0);
    return !g->failed;
}
static uint32_t turn_update(CeGu *g,unsigned index) {
    uint32_t actor=g->actor,record=read32(g,actor+0x1428),table=g->turn_table+64*index;
    if(!g->turn_table){g->failed=1;return 0;}
    float blend=readf(g,actor+0x4f4);
    if(blend>0 && !(read32(g,actor+0x13c0)&1) && blend-readf(g,actor+28)>=0)return 0;
    turn_step(g,table);
    uint32_t args[]={actor,table,0},complete=0;
    if(invoke(g,0xb0a84,args,1,NULL,0)) {
        int16_t delta=(int16_t)(read16(g,record+0x200)-read16(g,record+0x54));
        unsigned remaining=delta<0?(unsigned)-(int32_t)delta:(unsigned)delta;
        if(remaining>turn_base(g,table) && !(read16(g,record+0x336)&0x40)) {
            args[2]=(uint32_t)(int32_t)delta;invoke(g,0x77370,args,3,NULL,0);
        } else complete=1;
    }
    if(read8(g,record+0x338) && !(read16(g,record+0x336)&8))invoke(g,0xc0644,args,1,NULL,0);
    return complete && !g->failed;
}
static uint16_t aim_axis(uint16_t current,uint16_t target,unsigned speed,float dt) {
    unsigned step=(uint32_t)((float)speed*(dt*.5f));
    int16_t delta=(int16_t)(target-current);
    if((unsigned)abs((int)delta)<step)return target;
    return (uint16_t)(current+(delta>=0?(int)step:-(int)step));
}
static uint32_t service(void *context,uint32_t op,uint32_t a,uint32_t b,
    uint32_t c,float x,float y) {
    (void)c;
    CeGu *g=context;
    if(g->failed)return 0;
    uint32_t args[]={g->actor,a,b,2,0};
    float fp[]={x,y};
    switch(op) {
    case CE_SOURCE_EVENT:
    case CE_EVENT_PERIOD:
    case CE_DEMO_WAIT:
    case CE_DEMO_SURFACE_HOLD:
    case CE_DEMO_CLEAR_TIME:
    case CE_DEMO_VERTICAL:
    case CE_DEMO_FX:
    case CE_DEMO_BATTLE_INIT:
    case CE_RELOAD_SHARED22D8:
        if(!g->source_service){g->failed=1;return 0;}
        return g->source_service(g->source_context,op,a,b,c,x,y);
    case CE_SET_TARGET_POINT: {
        uint32_t record=read32(g,g->actor+0x1428);
        uint32_t area=read8(g,g->actor+0x1054);
        float pt[4];
        if(!ceadeus_source_point_species(g->species?g->species:20u,area,a,pt)){g->failed=1;return 0;}
        for(unsigned i=0;i<4;i++)writef(g,record+0x1d0+4*i,pt[i]);
        return 1;
    }
    case CE_HOLD_ROLL:g->roll_hold=1;return 1;
    case CE_SET_ROLL_ZERO: {
        uint32_t record=read32(g,g->actor+0x1428);
        write32(g,record+0x58,0);return 1;
    }
    case CE_REFRESH_TARGET:
        args[1]=0;return invoke(g,0xc46c8,args,2,NULL,0);
    case CE_ANGLE_LERP_INIT: {
        if(a>=3){g->failed=1;return 0;}
        uint32_t record=read32(g,g->actor+0x1428);
        uint16_t raw=read16(g,record+0x50+4*a);
        float deg=(float)raw*(360.f/65536.f);
        g->lerp_start[a]=deg;
        g->lerp_end[a]=b?(deg+x):x;
        return 1;
    }
    case CE_ANGLE_LERP_STEP: {
        if(a>=3){g->failed=1;return 0;}
        uint32_t record=read32(g,g->actor+0x1428);
        float deg=g->lerp_end[a];
        if(!b && y>x) {
            float prev=readf(g,g->actor+0x500);
            float t=(prev-x)/(y-x);
            if(t<0.f)t=0.f; else if(t>1.f)t=1.f;
            deg=fmaf(g->lerp_end[a]-g->lerp_start[a],t,g->lerp_start[a]);
        }
        uint16_t w=(uint16_t)(int32_t)((deg*65536.f/360.f)+.5f);
        write32(g,record+0x50+4*a,(uint32_t)w);
        return 1;
    }
    case CE_FLIP_ANGLES_180: {
        uint32_t record=read32(g,g->actor+0x1428);
        for(unsigned i=0;i<3;i++)write32(g,record+0x50+4*i,(read32(g,record+0x50+4*i)+0x8000u)&0xffffu);
        return 1;
    }
    case CE_AIM_SWEEP_YAW: {
        /* 3U 0247DDE8 -> 0247E058: track yaw toward target during vertical beam sweep. */
        uint32_t record=read32(g,g->actor+0x1428);
        uint16_t cur=read16(g,record+0x54),want=target_yaw(g,record);
        (void)a;
        write32(g,record+0x54,aim_axis(cur,want,64,readf(g,g->actor+28)));
        return 1;
    }
    case CE_DEMO_POSE: {
        static const float positions[5][3]={{4138,-2741,-7885},
            {4465,-2432,-3705},{4138,-1979,-7885},
            {-1655,-20442,-32},{-1655,-27000,-32}};
        uint32_t record=read32(g,g->actor+0x1428);
        if(a>=5){g->failed=1;return 0;}
        /* Source20FE190 sets current and previous together. GU keeps the
         * previous position at0, NOT at50 (which contains its angles). */
        for(unsigned i=0;i<3;i++) {
            writef(g,record+64+4*i,positions[a][i]);
            writef(g,record+4*i,positions[a][i]);
        }
        write32(g,record+12,0);write32(g,record+76,0);
        if(a!=1) {
            write32(g,record+0x50,0);
            /* Source20FE1E4: degree conversion, 55*65536/360 +.5. */
            write32(g,record+0x54,a==0?51200:a==2?53248:a==4?10012:0);
            write32(g,record+0x58,0);
        }
        return 1;
    }
    case CE_POSITION_SAVE: {
        /* Original247B6F4: variant1 saves its OWN position at2120.
         * This is the same source scratch as the5/7,8 saved target, but
         * it is neither a target rewrite nor a later target restore. */
        uint32_t record=read32(g,g->actor+0x1428);
        for(unsigned i=0;i<3;i++)g->saved_target[i]=readf(g,record+64+4*i);
        return 1;
    }
    case CE_TARGET_RAISE: {
        /* Original24796D4 saves XYZ before adding2000 and clamping at
         * source REC134. The runtime supplies classified source water,
         * never the host's land floor. No default height on a missing hit. */
        if(!g->surface_valid){g->failed=1;return 0;}
        uint32_t record=read32(g,g->actor+0x1428);
        for(unsigned i=0;i<3;i++)g->saved_target[i]=readf(g,record+0x1d0+4*i);
        float raised=g->saved_target[1]+x;
        if(raised>g->surface_ceiling)raised=g->surface_ceiling;
        writef(g,record+0x1d4,raised);return 1;
    }
    case CE_TARGET_RESTORE: {
        uint32_t record=read32(g,g->actor+0x1428);
        for(unsigned i=0;i<3;i++)writef(g,record+0x1d0+4*i,g->saved_target[i]);
        /* C6E14/C4BA8 uses16-byte target slots, with zero padding. */
        write32(g,record+0x1dc,0);return 1;
    }
    case CE_WEIGHTS_RESET: {
        /* Source25AC8E4. The GU layer stride is140, weight at4F8;
         * 954640 initializes it and951400/9514B8 consume it per layer.
         * Source REC448 maps to GU REC308 (B07D0 interpolation).
         * 53A444 is a getter, not a primary-weight setter. */
        uint32_t record=read32(g,g->actor+0x1428);
        writef(g,g->actor+0x4f8,1);fp[0]=0;
        invoke(g,0x53a454,args,1,fp,1);writef(g,record+0x308,0);
        return !g->failed;
    }
    case CE_PLAY_SECONDARY: {
        uint32_t record=read32(g,g->actor+0x1428);
        /* Same animation prohibition as25B9124/25AC954. The preceding
         * primary play has installed the actual rate, including rage. */
        if(read8(g,record+0x1a8)&4)return 1;
        float layer_fp[]={x,y,readf(g,g->actor+0x50c)};
        return invoke(g,0x53a1c4,args,3,layer_fp,3);
    }
    case CE_LAYER_WEIGHT:
        if(a==0){writef(g,g->actor+0x4f8,x);return 1;}
        return invoke(g,0x53a454,args,1,fp,1);
    case CE_PREVIOUS_FRAME:return read32(g,g->actor+0x500);
    case CE_ATTACK_ACTIVE: {
        /* Source REC+BC0+5 -> native GU slot998+5, also cleared by7E048. */
        uint32_t record=read32(g,g->actor+0x1428);
        return read8(g,record+0x99d+a*0xb8)!=0;
    }
    case CE_YAW_WINDOW: {
        /* Original25BB568. Apply only the completed portion of the source
         * interval; keep rate, dt and division rounding in source order. */
        uint32_t record=read32(g,g->actor+0x1428);
        float rate=readf(g,g->actor+0x50c),dt=readf(g,g->actor+28);
        float clock=(rate+rate)*(dt*.5f),fraction=source_interval(g,x,y);
        if(fraction!=0) {
            float angular=(float)(int32_t)a/(y-x);
            int32_t step=(int32_t)(angular*(clock*fraction));
            write32(g,record+0x54,read32(g,record+0x54)+(uint32_t)step);
        }
        return 1;
    }
    case CE_REQUEST_IMMEDIATE: {
        /* Source25B5CB8 ->25B5C48 uses accept-mode5 when active and
         * queues otherwise. GU76984 retains both cases and the death guard;
         * GU76A58 would incorrectly force dormant actors to accept. */
        invoke(g,0x76984,args,3,NULL,0);
        if(!g->failed && read8(g,g->actor+0x73e0)!=11) {
            unsigned offset=read8(g,g->actor+0x7420)?0x73e0:0x73e6;
            if(read8(g,g->actor+offset)!=a || read8(g,g->actor+offset+1)!=b)g->failed=1;
        }
        return !g->failed;
    }
    case CE_REQUEST_CONTINUATION: {
        /* Source25B5D20 ->25ACFF0 uses accept-mode1 then sets FE=1.
         * GU76A58 has the matching mode1 and73EA=1, with death guard.
         * Both source wrappers call the common action-exit service first. */
        invoke(g,0x76a58,args,3,NULL,0);
        if(!g->failed && read8(g,g->actor+0x73e0)!=11 &&
           (read8(g,g->actor+0x73e0)!=a || read8(g,g->actor+0x73e1)!=b))g->failed=1;
        return !g->failed;
    }
    case CE_BUDGET_INIT:g->retreat_remaining=x;g->retreat_previous=x;return 1;
    case CE_BUDGET_STEP:
        if(a || g->retreat_remaining>0) {
            g->retreat_previous=g->retreat_remaining;g->retreat_remaining-=readf(g,g->actor+28);
        }
        return a?(int32_t)g->retreat_remaining<=0:g->retreat_remaining<=0;
    case CE_CIRCLE_YAW: {
        uint32_t record=read32(g,g->actor+0x1428);
        /* Original247993C..998C truncates 80*(rate+rate) before dt*0.5. */
        float rate=readf(g,g->actor+0x50c);
        int32_t speed=(int32_t)(x*(rate+rate));
        int32_t step=(int32_t)((readf(g,g->actor+28)*.5f)*(float)speed);
        uint32_t yaw=read32(g,record+0x54);
        if(read16(g,g->actor+0x4b4)==41)yaw+=(uint32_t)step;
        else yaw-=(uint32_t)step;
        write32(g,record+0x54,yaw);return 1;
    }
    case CE_VERTICAL_STEP: {
        uint32_t record=read32(g,g->actor+0x1428);
        /* Source25A5F7C returns REC+A0 * REC+A4. Reuse the established
         * native monster size pair, not the model's authored axis scale. */
        float rate=readf(g,g->actor+0x50c),speed=x*(rate+rate);
        float scale=readf(g,record+0x1ac)*readf(g,record+0x1b0);
        speed*=scale;
        writef(g,record+68,fmaf(speed,readf(g,g->actor+28)*.5f,readf(g,record+68)));
        return 1;
    }
    case CE_TURN_BEGIN:return turn_begin(g,a,b,(int32_t)c);
    case CE_TURN_UPDATE:return turn_update(g,a);
    case CE_MOVE_CLEAR:memset(g->retreat_vector,0,sizeof g->retreat_vector);return 1;
    case CE_RETREAT_INIT: {
        uint32_t record=read32(g,g->actor+0x1428);
        /* Source computes this AFTER its initial angular step. The desired
         * yaw is recomputed from the positions, then kept for the retreat. */
        float angle=((float)target_yaw(g,record)*6.2831854820251465f)/65536.0f;
        float sine=sinf(angle),cosine=cosf(angle);
        g->retreat_vector[0]=fmaf(cosine,0,sine*x);g->retreat_vector[1]=0;
        g->retreat_vector[2]=fmaf(cosine,x,-(sine*0));
        g->retreat_remaining=y;g->retreat_previous=y;return 1;
    }
    case CE_RETREAT_STEP: {
        uint32_t record=read32(g,g->actor+0x1428);float dt=readf(g,g->actor+28);
        for(unsigned i=0;i<3;i++)writef(g,record+64+4*i,
            fmaf(g->retreat_vector[i]*x,dt*.5f,readf(g,record+64+4*i)));
        g->retreat_previous=g->retreat_remaining;g->retreat_remaining-=dt;
        return (int32_t)g->retreat_remaining<=0;
    }
    case CE_TURN_HEIGHT: {
        uint32_t record=read32(g,g->actor+0x1428);
        writef(g,record+68,ce_source_height(readf(g,record+68),readf(g,record+0x1d4),
            read8(g,record+0x338)?x:y,readf(g,g->actor+28)));return 1;
    }
    case CE_AIM_TARGET: {
        uint32_t record=read32(g,g->actor+0x1428);
        float dx=readf(g,record+0x1d0)-readf(g,record+64),
            dy=readf(g,record+0x1d4)-readf(g,record+68),
            dz=readf(g,record+0x1d8)-readf(g,record+72),dt=readf(g,g->actor+28);
        uint16_t pitch=source_angle(atan2f(-dy,sqrtf(fmaf(dx,dx,dz*dz)))),
            yaw=source_angle(atan2f(dx,dz));
        write32(g,record+0x50,aim_axis(read16(g,record+0x50),pitch,a,dt));
        write32(g,record+0x54,aim_axis(read16(g,record+0x54),yaw,b,dt));return 1;
    }
    case CE_AIM_YAW: {
        /* Source25BB350 ->25AF794 uses yaw only, with dt*0.5. Unlike
         * CE_AIM_TARGET it must leave pitch and pitch_hold untouched. */
        uint32_t record=read32(g,g->actor+0x1428);
        write32(g,record+0x54,aim_axis(read16(g,record+0x54),target_yaw(g,record),a,readf(g,g->actor+28)));
        return 1;
    }
    case CE_HOLD_PITCH:g->pitch_hold=1;return 1;
    case CE_RELAX_STEEP:
    case CE_RELAX_PITCH: {
        uint32_t record=read32(g,g->actor+0x1428);
        if(op==CE_RELAX_STEEP) {
            uint16_t low=read16(g,record+0x50);
            if(low<=4096 || low>=61440 || low==32768)return 1;
        }
        uint32_t value=ceadeus_relax_pitch(read32(g,record+0x50),readf(g,g->actor+28));
        memcpy((void *)(g->guest_base+record+0x50),&value,4);
        g->pitch_hold=1;return 1;
    }
    case CE_CURRENT_MOTION:return read16(g,g->actor+0x4b4);
    case CE_CROSS_FRAME:return invoke(g,0xb0a24,args,3,fp,2);
    case CE_RATE: {
        uint32_t record=read32(g,g->actor+0x1428);
        memcpy((void *)(g->guest_base+record+0x398),&x,4);
        fp[0]=(readf(g,record+0x38c)*readf(g,record+0x394))*x;
        return invoke(g,0x53a0f8,args,1,fp,1);
    }
    case CE_ATTACK: {
        if(a>=2 || b>=36){g->failed=1;return 0;}
        uint32_t record=read32(g,g->actor+0x1428),slot=record+0x998+a*0xb8;
        float start,duration;
        /* GU7DC2C truncates window times to shorts before construction.
         * Source25B5F90 retains fractional blend/previous-frame offsets.
         * Keep native constructor/owner/shape/history registration and
         * replace only its timing calculation with the original arithmetic. */
        uint32_t alive=ceadeus_hit_window(ce_hit_windows[b][0],ce_hit_windows[b][1],
            readf(g,g->actor+0x4f4),readf(g,g->actor+28),
            readf(g,g->actor+0x500),read8(g,g->actor+0x13c0)&1,&start,&duration);
        if(!alive) {
            invoke(g,0x7e048,args,2,NULL,0);
            memcpy((void *)(g->guest_base+slot+92),&start,4);
            memcpy((void *)(g->guest_base+slot+96),&duration,4);
            return 0;
        }
        args[3]=c|0x800;
        uint32_t result=invoke(g,0x7dc2c,args,4,NULL,0);
        if(g->failed)return 0;
        /* 7DC2C returns0 for an expired window as well as a missing row.
         * A skipped registration is not a failed bridge and must not poison
         * the next dispatch. Only initialized slots receive source extras. */
        if(!result)return 0;
        const unsigned char *extra=ce_hit_extras[b];float value=(float)extra[1];
        memcpy((void *)(g->guest_base+slot+92),&start,4);
        memcpy((void *)(g->guest_base+slot+96),&duration,4);
        memcpy((void *)(g->guest_base+slot+100),&value,4);
        *(uint8_t *)(g->guest_base+slot+58)=extra[0];
        memcpy((void *)(g->guest_base+slot+87),extra+2,3);
        return 1;
    }
    case CE_DISABLE_ATTACK:return invoke(g,0x7e048,args,2,NULL,0);
    case CE_PLAY_IF_DIFFERENT:
        if(read16(g,g->actor+0x4b4)==a)return 1;
        return invoke(g,0xafda4,args,3,fp,2);
    case CE_SET_MODE:return invoke(g,0xbc8b0,args,2,NULL,0);
    case CE_PLAY:return invoke(g,0xafda4,args,3,fp,2);
    case CE_PROGRESS_INIT: {
        uint32_t result=invoke(g,0x78b88,args,3,fp,1);
        if(!g->failed && (a&2))g->pitch_hold=1;
        return result;
    }
    case CE_PROGRESS_STEP: {
        uint32_t record=read32(g,g->actor+0x1428);
        unsigned flags=read16(g,record+0x334);
        uint32_t result=invoke(g,0x78f7c,args,3,NULL,0);
        /* Source881 is held each update, including the arrival update.
         * The post-collision owner reads it; next dispatch clears it. */
        if(!g->failed && (flags&2))g->pitch_hold=1;
        return result;
    }
    case CE_PROGRESS_REMAINING: {
        uint32_t record=read32(g,g->actor+0x1428);
        /* source REC+320 -> GU REC+1F0 is remaining approach distance. */
        memcpy((void *)(g->guest_base+record+0x1f0),&x,4);
        return 1;
    }
    case CE_DONE:return invoke(g,0xb0a84,args,1,NULL,0);
    case CE_MIXING:return invoke(g,0xb0a8c,args,1,NULL,0);
    case CE_COMPLETE: {
        uint32_t record=read32(g,g->actor+0x1428);
        args[1]=2;invoke(g,0xbc8b0,args,2,NULL,0);
        uint32_t status=invoke(g,0x816d0,args,1,NULL,0);
        args[1]=0;args[2]=status && (read8(g,record+0x1a8)&0x40)?5:4;
        invoke(g,0x76154,args,5,NULL,0);
        if(!g->failed && (read8(g,g->actor+0x73e0)!=0 ||
           read8(g,g->actor+0x73e1)!=args[2]))g->failed=1;
        invoke(g,0x82510,args,1,NULL,0);
        g->completed=!g->failed;
        return !g->failed;
    }
    default:g->failed=1;return 0;
    }
}

CE_API uint32_t ceadeus_gu_complete(CeGu *g) {
    uint32_t result=service(g,CE_COMPLETE,0,4,0,0,0);
    if(g->completed)g->action.phase=0;
    return result;
}

CE_API uint32_t ceadeus_gu_dispatch(CeGu *g,uint32_t category,uint32_t action) {
    /* A failed entry may already have changed native objects. Repeating its
     * tail on the next update would skip the failed operation. The lifecycle
     * owner must resolve/reset the actor instead of silently clearing this. */
    if(g->failed)return 0;
    g->completed=0;
    /* Source25AE3FC ->25A7784 clears the per-update hold before actions.
     * A frame-gated hold must be released on its first inactive update. */
    g->pitch_hold=0;g->roll_hold=0;
    uint32_t supported=ceadeus_action_run(&g->action,category,action,service,g);
    if(g->completed)g->action.phase=0;
    return supported && !g->failed;
}
