/* JP v96 2328524 /2328660 /23289E8. Native PEL children, not a renderer.
 * Original two groups, at most15 successful posts EACH (not a reusable pool).
 * The owner rotation is snapshotted; anchors continue to follow boneFF/3.
 * Source205CC98's rotation is the existing X->Y->Z shell rotation adapter. */
static struct {
    bool active;
    uint16_t motion;
    int8_t wait[2];
    unsigned count[2],runs,posts,failed;
    unsigned code,bone[2];
    float remaining,offset[3],degrees[3],scale;
    uint32_t child[2][15];
} body31;

static float source_effect_time(void) {
    /* Reuse sMhGame's quest clock, advanced by3F83A8 only when the
     * in-quest scene is not paused (6BCB54). Core+48 is wall time. */
    uint32_t game=read32(MAIN+0x188ca48);
    return game?(float)u32(game+52)*60.f+f32(game+56):0;
}
static bool source_effect_period(unsigned period) {
    uint32_t core=read32(MAIN+0x2126764);
    if(!period || !core || !(f32(ab.actor+0x1c)>0))return false;
    float now=source_effect_time()*.5f;
    float before=now-f32(core+104)*.5f;
    return (uint32_t)(now/(float)period)!=(uint32_t)(fmaxf(before,0)/(float)period);
}
static bool source_bone_offset(unsigned bone,const float offset[3],float position[3]) {
    uint32_t scratch=effect_scratch+448,r=0;
    /* C1660 copies the completed world matrix (joint+16). 53AB88
     * reconstructs the model-space pose from joint+96/+128 instead. */
    if(!invoke(0xc1660,ab.actor,bone,scratch,0,&r))return false;
    float matrix[16];memcpy(matrix,(void*)(GB+scratch),sizeof matrix);
    for(unsigned i=0;i<3;i++)position[i]=matrix[12+i]+
        offset[0]*matrix[i]+offset[1]*matrix[4+i]+offset[2]*matrix[8+i];
    return true;
}
#include "water_abyssal_common_water_data.h"
static struct {
    uint32_t handle;
    unsigned bone,kind;
    float remaining,offset[3];
} common_water[32];

static bool source_effect_camera_position(float position[3]) {
    /* Source2122D50 ->2121AC8: sGameCamera (RTTI1001DBAC), active
     * camera+40, NOT the hunter or monster. Reuse WaterSwim's native camera. */
    uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
    if(!camera)return false;
    memcpy(position,(void*)(GB+camera+64),12);return true;
}
static void source14_single_visibility(uint32_t handle) {
    float camera[3];if(!source_effect_camera_position(camera))return;
    float alpha=camera[1]<0?1.f:0.f;uint32_t r=0;
    /* Same native per-view multipliers as persistent body electricity. */
    uint32_t draw=read32(handle+336);
    if(draw)call(0x9bcd00,&draw,1,&alpha,1,&r);
}
static void source_fx_scale(uint32_t handle,float scale) {
    if(!source_fx_live(handle))return;
    for(unsigned i=0;i<2;i++) {
        uint32_t draw=read32(handle+336+4*i);
        if(draw && span(draw+96,16)) {
            for(unsigned axis=0;axis<3;axis++)memcpy((void*)(GB+draw+96+axis*4),&scale,4);
            put32(draw+108,0);
        }
    }
}
static void source_fx_transform(uint32_t handle,const float position[3],
                                const float *degrees,float scale) {
    if(!source_fx_live(handle))return;
    uint32_t scratch=effect_scratch+448,r=0;
    memcpy((void*)(GB+scratch),position,12);put32(scratch+12,0);
    invoke(0x32a45c,handle,scratch,0,0,&r);
    if(degrees) {
        memcpy((void*)(GB+scratch),degrees,12);
        invoke(0x32a4c4,handle,scratch,0,0,&r);
    }
    /* GU32AA44/32AC64: native particle/model instance transform scale.
     * The two proof-effect draw objects are at+336/+340; native owns them. */
    if(scale!=1)source_fx_scale(handle,scale);
}
static void source_common_water_stop(void) {
    for(unsigned i=0;i<32;i++)if(common_water[i].handle) {
        uint32_t r=0;
        if(source_fx_live(common_water[i].handle))invoke(0x32a400,common_water[i].handle,0,0,0,&r);
        memset(&common_water[i],0,sizeof common_water[i]);
    }
}
static void source_bone_effect_rotation(uint32_t h,unsigned bone,bool keep_scale) {
    /* Source33 follows the completed bone orientation. joint+96 is local:
     * it omits parent/owner yaw and pitch. Reuse GU's world-matrix getter
     * and the matrix-to-quaternion function used by8A7DC4 itself. */
    uint32_t matrix=effect_scratch+448,r=0;
    if(!invoke(0xc1660,ab.actor,bone,matrix,0,&r))return;
    float *m=(float*)(GB+matrix);
    float scales[3];
    for(unsigned axis=0;axis<3;axis++) {
        float *v=m+4*axis;
        float length=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
        if(length==0)return;
        scales[axis]=length;
        for(unsigned i=0;i<3;i++)v[i]/=length;
    }
    for(unsigned draw=0;draw<2;draw++) {
        uint32_t object=u32(h+336+4*draw);
        if(object) {
            invoke(0x72ea8,object+80,matrix,0,0,&r);
            if(keep_scale)memcpy((void*)(GB+object+96),scales,12);
        }
    }
}
static void source_common_water_rotation(uint32_t h,unsigned bone) {
    source_bone_effect_rotation(h,bone,false);
}
static void source_roar_post(unsigned selector) {
    /* JP233E2BC: full bone2 matrix and transformed local offset, updated
     * until the native child expires. PEL follow alone is not this transform. */
    unsigned i=0;while(i<32 && common_water[i].handle)i++;
    if(i==32)return;
    const float offset[3]={0,-50,100};float position[3];
    if(!source_bone_offset(2,offset,position))return;
    uint32_t h=source_post_fx_pose(selector,position,NULL,1);
    if(!h)return;
    common_water[i].handle=h;common_water[i].bone=2;
    common_water[i].kind=0x300;common_water[i].remaining=INFINITY;
    memcpy(common_water[i].offset,offset,12);
    source_bone_effect_rotation(h,2,true);
}
static void source_common_water_tick(float dt,bool valid) {
    if(!valid){source_common_water_stop();return;}
    if(!(dt>0))return;
    for(unsigned i=0;i<32;i++)if(common_water[i].handle) {
        uint32_t h=common_water[i].handle,r=0;
        common_water[i].remaining-=dt;
        if(common_water[i].remaining<0 || !source_fx_live(h)) {
            if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
            memset(&common_water[i],0,sizeof common_water[i]);continue;
        }
        if(common_water[i].kind==0x203 || common_water[i].kind==0x206) {
            if(common_water[i].kind==0x203)source14_single_visibility(h);
            continue; /* Source14 snapshots bone1; it does not follow. */
        }
        if(common_water[i].kind==0x301 || common_water[i].kind==0x305) {
            /* JP22EFAC4..22EFAD8 skips transform updates for kinds3/5.
             * Both position and orientation are snapshots of emission.
             * Turning the owner must not rotate already emitted water. */
            continue;
        }
        float position[3];
        if(!source_bone_offset(common_water[i].bone,common_water[i].offset,position))continue;
        source_fx_transform(h,position,NULL,common_water[i].kind>=0x100?
            f32(ab.record+0x1ac)*f32(ab.record+0x1b0):1);
        /* Source33 kinds3/4 use the bone matrix,5/6 only world position.
         * Native particle draw objects use the same quaternion as uModel. */
        if(common_water[i].kind<=4 || common_water[i].kind>=0x100)
            source_bone_effect_rotation(h,common_water[i].bone,common_water[i].kind==0x300);
    }
}
static void source_common_water_events(bool valid) {
    if(!valid || !(f32(ab.actor+0x1c)>0))return;
    unsigned clip=u16(ab.actor+0x4b4);
    for(unsigned e=0;e<sizeof common_water_events/sizeof common_water_events[0];e++) {
        if(common_water_events[e].clip!=clip)continue;
        bool fire=false;
        if(!frame_crossed(common_water_events[e].frame,&fire) || !fire)continue;
        unsigned i=0;while(i<32 && common_water[i].handle)i++;
        if(i==32)return;
        const float zero[3]={0,0,0};float bone[3],position[3];
        unsigned joint=common_water_events[e].bone;
        /* Original20D5E68 tests the un-offset bone against water plane. */
        if(!source_bone_offset(joint,zero,bone) || bone[1]>0 ||
           !source_bone_offset(joint,common_water_events[e].offset,position))continue;
        float scale=common_water_events[e].scale*f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
        uint32_t h=source_post_fx_pose(1335+common_water_events[e].kind-3,position,NULL,scale);
        if(!h)continue;
        common_water[i].handle=h;common_water[i].bone=joint;
        common_water[i].kind=common_water_events[e].kind;
        common_water[i].remaining=common_water_events[e].life;
        memcpy(common_water[i].offset,common_water_events[e].offset,12);
        source_fx_transform(h,position,NULL,common_water_events[e].scale*
            f32(ab.record+0x1ac)*f32(ab.record+0x1b0));
        if(common_water_events[e].kind<=4)source_common_water_rotation(h,joint);
    }
}
static void body31_stop(void) {
    for(unsigned g=0;g<2;g++)for(unsigned i=0;i<15;i++) {
        uint32_t h=body31.child[g][i],r=0;
        if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
        body31.child[g][i]=0;
    }
    body31.active=false;
}
static bool body31_anchor(unsigned group,float position[3]) {
    if(body31.bone[group]==255)memcpy(position,(void*)(GB+ab.record+64),12);
    else {
        uint32_t r=0,scratch=effect_scratch+448;
        if(!invoke(0xc1708,ab.actor,body31.bone[group],scratch,0,&r))return false;
        memcpy(position,(void*)(GB+scratch),12);
    }
    for(unsigned i=0;i<3;i++)position[i]+=body31.offset[i];
    return true;
}
static void body31_post(unsigned group,const float position[3]) {
    if(body31.count[group]>=15)return;
    const unsigned selectors[4][2]={{1324,1325},{1314,1315},{1326,1327},{1328,1328}};
    const int8_t waits[4][2]={{4,4},{2,2},{7,7},{5,80}};
    uint32_t effect=source_post_fx_pose(selectors[body31.code][group],position,body31.degrees,body31.scale);
    if(!effect){body31.failed++;return;}
    body31.child[group][body31.count[group]++]=effect;body31.posts++;
    source_fx_transform(effect,position,body31.degrees,body31.scale);
    body31.wait[group]=waits[body31.code][group];
}
static void body31_begin_at(unsigned code,unsigned bone0,unsigned bone1,
                            float lifetime,float scale,const float offset[3]) {
    body31_stop();body31.active=true;body31.motion=u16(ab.actor+0x4b4);
    body31.code=code;body31.bone[0]=bone0;body31.bone[1]=bone1;
    body31.scale=scale*f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
    body31.remaining=lifetime;body31.runs++;body31.count[0]=body31.count[1]=0;
    uint32_t angles[3];
    for(unsigned i=0;i<3;i++) {
        angles[i]=u32(ab.record+80+i*4);
        body31.degrees[i]=(float)(uint16_t)angles[i]*(360.f/65536.f);
    }
    memcpy(body31.offset,offset,12);
    ab_shell_rotate(body31.offset,angles);
    for(unsigned g=0;g<2;g++) {
        body31.wait[g]=2;float position[3];
        if(body31_anchor(g,position))body31_post(g,position);
    }
    if(log_line && body31.runs<=12)log_line(
        "[WaterFx] source31 start clip=%u code=%u anchors=%u/%u lifetime=%.0f scale=%.2f native_children=1\n",
        body31.motion,code,bone0,bone1,lifetime,body31.scale);
}
static void body31_begin(float forward) {
    const float offset[3]={-150,0,forward};
    body31_begin_at(1,255,3,255,1,offset);
}
static void body31_tick(float dt,bool valid) {
    if(!body31.active)return;
    if(!valid || u16(ab.actor+0x4b4)!=body31.motion) {body31_stop();return;}
    if(!(dt>0) || !isfinite(dt))return;
    body31.remaining-=dt;
    if(body31.remaining<0) {
        body31_stop();return;
    }
    for(unsigned g=0;g<2;g++) {
        float position[3];if(!body31_anchor(g,position))continue;
        for(unsigned i=0;i<body31.count[g];i++) {
            uint32_t h=body31.child[g][i];
            if(source_fx_live(h))source_fx_transform(h,position,NULL,1);
            else body31.child[g][i]=0;
        }
        body31.wait[g]=(int8_t)(int)((float)body31.wait[g]-dt);
        if(body31.wait[g]<0)body31_post(g,position);
    }
}
static void source_frame31_tick(bool valid) {
    /* Original242FA68's reachable source31 posts. Native frame service and
     * PEL objects are shared with all existing attacks; no second clock. */
    if(!valid || !(f32(ab.actor+0x1c)>0))return;
    unsigned clip=u16(ab.actor+0x4b4),code=0,bone0=0,bone1=0,frame=0;
    float scale=1,lifetime=0;bool fire=false;
    switch(clip) {
    case 37:frame=38;code=2;bone0=bone1=103;lifetime=24;break;
    case 57:frame=16;bone0=bone1=142;lifetime=5;scale=1.6f;break;
    case 69:frame=114;code=2;bone0=bone1=103;lifetime=24;scale=1.2f;break;
    case 71:frame=2;code=2;bone0=142;bone1=103;lifetime=24;scale=1.2f;break;
    case 73:frame=178;code=2;bone0=142;bone1=103;lifetime=24;scale=1.2f;break;
    case 79:frame=10;code=3;bone0=bone1=2;lifetime=26;break;
    default:return;
    }
    if(frame_crossed((float)frame,&fire) && fire) {
        const float offset[3]={0,0,code==3?100.f:0};
        body31_begin_at(code,bone0,bone1,lifetime,scale,offset);
    }
}
static void source_wave_begin(void);
static void source_wave_kind_begin(unsigned kind);
static void source14_single_post(unsigned kind,float scale) {
    unsigned slot=0;while(slot<32 && common_water[slot].handle)slot++;
    if(slot==32)return;
    const float zero[3]={0,0,0};float position[3],degrees[3];
    if(!source_bone_offset(1,zero,position))return;
    for(unsigned i=0;i<3;i++)degrees[i]=(float)u16(ab.record+80+4*i)*(360.f/65536.f);
    uint32_t h=source_post_fx_pose(kind==3?1388:1389,position,degrees,scale);
    if(!h)return;
    source_fx_transform(h,position,degrees,scale);
    common_water[slot].handle=h;common_water[slot].kind=0x200+kind;
    common_water[slot].remaining=INFINITY; /* Native finite EFL owns expiry. */
    if(kind==3)source14_single_visibility(h);
}
/* Source32 kinds5/8/9 follow the joint's POSITION; their entry rotation is
 * retained (2329E70..2329ED8). A normal bone-attached PEL would also rotate
 * the effect with the joint. Use the existing world-post/transform service. */
static struct { uint32_t handle; unsigned bone; } source32_follow[16];
static void source32_follow_tick(bool valid) {
    const float zero[3]={0,0,0};
    for(unsigned i=0;i<16;i++)if(source32_follow[i].handle) {
        uint32_t h=source32_follow[i].handle,r=0;
        if(!valid || !source_fx_live(h)) {
            if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
            source32_follow[i].handle=0;continue;
        }
        float position[3];
        if(source_bone_offset(source32_follow[i].bone,zero,position))
            source_fx_transform(h,position,NULL,1);
    }
}
static void source32_frame_post(unsigned selector,unsigned bone,float forward,bool follow) {
    unsigned slot=0;
    if(follow) {
        while(slot<16 && source32_follow[slot].handle)slot++;
        if(slot==16)return;
    }
    const float zero[3]={0,0,0};float position[3],degrees[3],offset[3]={0,0,forward};
    if(!source_bone_offset(bone,zero,position))return;
    uint32_t angles[3];
    for(unsigned axis=0;axis<3;axis++) {
        angles[axis]=u32(ab.record+80+4*axis);
        degrees[axis]=(float)(uint16_t)angles[axis]*(360.f/65536.f);
    }
    /* 2329B24 uses owner Euler to rotate the authored offset; the bone
     * only supplies translation. 232A08C applies relative model size. */
    ab_shell_rotate(offset,angles);
    for(unsigned axis=0;axis<3;axis++)position[axis]+=offset[axis];
    uint32_t h=source_post_fx_pose(selector,position,degrees,
        f32(ab.record+0x1ac)*f32(ab.record+0x1b0));
    if(follow && h) {source32_follow[slot].handle=h;source32_follow[slot].bone=bone;}
}
static uint32_t source32_death_children[2];
static void source_close_charge_fx(bool strong,bool final) {
    /* Original2425BA8 /24287C8: the normal79/91 handlers post kind5,
     * bone142 at124/106. Strong variants have their own source14/39 events.
     * 2329730 selects em069_0a7;2329E70 follows translation only. */
    bool fire=false;
    if(strong) {
        if(frame_crossed(final?40:80,&fire) && fire)black_fx_begin(7);
    } else if(frame_crossed(final?106:124,&fire) && fire)
        source32_frame_post(1342,142,0,true);
}
static void source32_death_stop(void) {
    for(unsigned i=0;i<2;i++) {
        uint32_t h=source32_death_children[i],r=0;
        if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
        source32_death_children[i]=0;
    }
}
static void source32_death_tick(bool valid) {
    /* 2329CD0 retires the controller when either original child ends.
     * Kind7 keeps its entry pose; the bone-follow branch is5/8/9/10 only. */
    if(!valid || ((source32_death_children[0] || source32_death_children[1]) &&
        (!source_fx_live(source32_death_children[0]) ||
         !source_fx_live(source32_death_children[1]))))source32_death_stop();
}
/* Source9/22EEE08:090 has two children with accumulating offsets;
 * 091 has one, with normalized bone axes. Both snapshot the world pose.
 * GU owns finite particle lifetime; these children do not follow the bone. */
static void source9_post(unsigned kind,unsigned bone,const float offset[3],float scale) {
    uint32_t scratch=effect_scratch+448,r=0;
    if(!invoke(0xc1660,ab.actor,bone,scratch,0,&r))return;
    float matrix[16],position[3];memcpy(matrix,(void*)(GB+scratch),sizeof matrix);
    for(unsigned i=0;i<3;i++)position[i]=matrix[12+i]+
        offset[0]*matrix[i]+offset[1]*matrix[4+i]+offset[2]*matrix[8+i];
    if(kind==10)for(unsigned axis=0;axis<3;axis++) {
        float *v=matrix+4*axis;
        float length=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
        if(length==0)return;
        for(unsigned i=0;i<3;i++)v[i]/=length;
    }
    const float offsets[3][3]={{40,-10,70},{-40,-10,70},{0,-10,30}};
    for(unsigned child=0;child<(kind==9?2u:1u);child++) {
        const float *local=offsets[kind==9?child:2];
        for(unsigned i=0;i<3;i++)position[i]+=local[0]*matrix[i]+
            local[1]*matrix[4+i]+local[2]*matrix[8+i];
        uint32_t h=source_post_fx_pose(kind==9?1380:1381,position,NULL,scale);
        if(h)source_common_water_rotation(h,bone);
    }
}
/* Source8 kinds6/8/33/34 follow bone2 until their native children finish.
 * Kinds5/32 keep the muzzle world pose with caller pitch0/owner yaw.
 * Reuse the existing finite-child follower; do not invent particle lifetimes. */
static void source8_post(unsigned kind,const float offset[3]) {
    unsigned bone=(kind==5 || kind==32)?3:2;
    unsigned selector=kind==5?1384:kind==6?1383:kind==8?1382:
                      kind==32?1385:kind==33?1386:1387;
    float relative=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
    float local[3];memcpy(local,offset,12);
    bool follow=kind!=5 && kind!=32;
    bool bone_rotation=kind==6 || kind==33;
    uint32_t owner_angles[3]={u32(ab.record+80),u32(ab.record+84),u32(ab.record+88)};
    if(!follow){owner_angles[0]=0;owner_angles[2]=0;}
    float angles[3];
    for(unsigned axis=0;axis<3;axis++)angles[axis]=
        (float)(uint16_t)owner_angles[axis]*(360.f/65536.f);
    for(unsigned child=0;child<(kind==33?2u:1u);child++) {
        /* 22EA4D0/22EB1B0 accumulate the mirrored second offset. */
        if(child){local[0]=0;local[1]*=2;local[2]*=2;}
        unsigned i=0;
        if(follow){while(i<32 && common_water[i].handle)i++;if(i==32)return;}
        float position[3],rotated[3],zero[3]={0,0,0};
        if(!source_bone_offset(bone,bone_rotation?local:zero,position))return;
        /* 22EA33C starts kinds8/34 in owner orientation. On subsequent
         * updates22EAFA0 replaces that pose with the completed bone pose. */
        if(!bone_rotation) {
            memcpy(rotated,local,12);ab_shell_rotate(rotated,owner_angles);
            for(unsigned axis=0;axis<3;axis++)position[axis]+=rotated[axis];
        }
        uint32_t h=source_post_fx_pose(selector+child,position,bone_rotation?NULL:angles,relative);
        if(!h)continue;
        if(follow) {
            if(bone_rotation)source_common_water_rotation(h,bone);
            common_water[i].handle=h;common_water[i].bone=bone;
            common_water[i].kind=0x100+kind;common_water[i].remaining=INFINITY;
            memcpy(common_water[i].offset,local,12);
        }
    }
}
#include "water_abyssal_source8_data.h"
#include "water_abyssal_source9_data.h"
static void source_frame_native_tick(bool valid) {
    if(!valid || !(f32(ab.actor+0x1c)>0))return;
    unsigned clip=u16(ab.actor+0x4b4);bool fire=false;
    for(unsigned i=0;i<sizeof source8_events/sizeof source8_events[0];i++)
        if(source8_events[i].clip==clip && frame_crossed(source8_events[i].frame,&fire) && fire)
            source8_post(source8_events[i].kind,source8_events[i].offset);
    for(unsigned i=0;i<sizeof source9_events/sizeof source9_events[0];i++)
        if(source9_events[i].clip==clip && frame_crossed(source9_events[i].frame,&fire) && fire)
            source9_post(source9_events[i].kind,source9_events[i].bone,
                         source9_events[i].offset,source9_events[i].scale);
    if(clip==111 && frame_crossed(306,&fire) && fire) {
        const float zero[3]={0,0,0};float position[3],degrees[3];
        if(source_bone_offset(1,zero,position)) {
            source32_death_stop();
            for(unsigned axis=0;axis<3;axis++)degrees[axis]=
                (float)u16(ab.record+80+4*axis)*(360.f/65536.f);
            float scale=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
            for(unsigned i=0;i<2;i++)source32_death_children[i]=
                source_post_fx_pose(1340+i,position,degrees,scale);
        }
    }
    if((clip==51 || clip==52) && frame_crossed(2,&fire) && fire)
        attack_arm(0,clip==51?12:13,0);
    if(clip==57 && frame_crossed(16,&fire) && fire)
        source_static_shell(3,UINT16_MAX,NULL,NULL);
    if(clip==45 && frame_crossed(104,&fire) && fire)source32_frame_post(1331,1,0,false);
    if(clip==77) {
        if(frame_crossed(74,&fire) && fire)source32_frame_post(1329,147,0,true);
        if(frame_crossed(86,&fire) && fire)source32_frame_post(1330,147,0,true);
        if(frame_crossed(92,&fire) && fire) {
            /* 2431758: owner yaw, relative scale, then a vertical capsule.
             * Native231 owns the original003/04 hit window and damage. */
            float scale=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
            float lower[3]={0,0,700.f*scale},upper[3];
            uint32_t angles[3]={0,u32(ab.record+84),0};
            ab_shell_rotate(lower,angles);
            for(unsigned i=0;i<3;i++)lower[i]+=f32(ab.record+64+4*i);
            memcpy(upper,lower,12);
            lower[1]-=500.f*scale;upper[1]+=500.f*scale;
            source_static_shell(4,UINT16_MAX,lower,upper);
            source_wave_begin();
        }
    }
    if(clip==79 && frame_crossed(2,&fire) && fire)source32_frame_post(1333,2,100,false);
    if(clip==208 && frame_crossed(20,&fire) && fire)black_fx_begin(0);
    if(clip==208) {
        /* The original220..400 calls20D2F84(kind5), but that factory only
         * accepts0/1/7 and returns for5. Do not add an invented stream.
         * r27-208-kind5-noop.json executes that original factory branch. */
        const float offset[3]={0,210,-30};
        float relative=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
        bool alternate=u8(ab.actor+0x73e1)==15;
        /* 20D31C0 ->22FD310: separate single-child060/062 controller.
         * Original parameter1 omits the two early single effects. */
        if(!alternate && frame_crossed(40,&fire) && fire)source14_single_post(3,relative);
        if(!alternate && frame_crossed(80,&fire) && fire)source14_single_post(6,relative);
        if(frame_crossed(540,&fire) && fire)source14_single_post(6,alternate?.6f*relative:1.f);
        for(unsigned frame=80;frame<=100;frame+=10)
            if(frame_crossed((float)frame,&fire) && fire)
                source9_post(10,1,offset,relative*(alternate && frame>=90?1.5f:2.f));
    }
    /* Source2427E14..7C: source68 parameter0 (action31), frame70.
     * Other side-turn variants have their separate electrical pulse path. */
    if(clip==68 && u8(ab.actor+0x73e1)==31 &&
       frame_crossed(70,&fire) && fire)source_wave_kind_begin(2);
    if(clip==68 && u8(ab.actor+0x73e1)!=31 &&
       frame_crossed(2,&fire) && fire)black_fx_begin(0);
    if(clip==206) {
        if(frame_crossed(130,&fire) && fire)source_post_fx(1332,NULL);
        /* Source25B9770 mode3 includes both endpoints. It posts one child
         * each active update, not once per crossed integer animation frame. */
        float frame=f32(ab.actor+0x500);
        if(frame>=142 && frame<=206 && f32(ab.actor+0x1c)>0)source_post_fx(1332,NULL);
    }
}
#include "water_abyssal_breath.h"
static void source_rage_breath_tick(bool valid) {
    /* Original242F6CC: rage, exclusions, submerged mouth, periodic32
     * query, then pitch variant. A033 is wholly underwater, plane0. */
    if(!valid || !source_effect_period(32))return;
    unsigned clip=u16(ab.actor+0x4b4);uint32_t rage=0;
    if(clip==53 || (clip>=74 && clip<=76) || clip==78 || clip==79 ||
       clip==206 || clip==208 || clip==210 ||
       !invoke(0x8172c,ab.actor,0,0,0,&rage) || !rage)return;
    const float offset[3]={0,-35,85};float position[3];
    if(!source_bone_offset(3,offset,position) || position[1]>=0)return;
    /* Source25A6C34 initializes record860 to zero. Keep that source state,
     * independently of GU's owner orientation. No nonzero source writer or
     * retained GU counterpart is confirmed yet; do not invent one. */
    bool variant5=source_breath_variant5(ab.source_breath_vector);
    uint32_t effect=source_post_fx_pose(variant5?1334:1333,position,NULL,
        variant5?f32(ab.record+0x1ac)*f32(ab.record+0x1b0):1);
    if(effect && variant5)source_fx_transform(effect,position,NULL,
        f32(ab.record+0x1ac)*f32(ab.record+0x1b0));
    if(effect) {
        source_bone_effect_rotation(effect,2,!variant5);
        unsigned i=0;while(i<32 && common_water[i].handle)i++;
        if(i<32) {
            common_water[i].handle=effect;common_water[i].bone=2;
            common_water[i].kind=variant5?0x305:0x301;
            common_water[i].remaining=INFINITY;
        }
    }
    if(effect && ++ab.source_breath_posts<=8 && log_line)log_line(
        "[WaterFx] rage breath=%u clip=%u vector=(%.3f,%.3f,%.3f) pitch=%u kind=%u source_reset860=1 dynamic_writer_unmapped=1\n",
        ab.source_breath_posts,clip,ab.source_breath_vector[0],ab.source_breath_vector[1],
        ab.source_breath_vector[2],source_breath_pitch(ab.source_breath_vector),variant5?5u:3u);
}
static void source_area_visual(const float position[3]) {
    /* 27DBB10 ->20D3280 ->22FD3EC(code4). Species69 override
     * 22FB934/22FB964/22FBACC loads1000A4E8 -> em069_052,
     * rather than the default em001_010. Original emission scale2. */
    uint32_t h=source_post_fx_pose(1313,position,NULL,2);
    if(h)source_fx_transform(h,position,NULL,2);
}
