/* Source016/0 carried by the existing native231 factory and uModel.
 * The source rule executes from the native shell update, never an enemy
 * tick. Final endpoints are restored immediately before collision submit. */
#include "ceadeus_shell16.h"
static uint32_t shell16_tick_previous,shell16_collision_previous,shell16_scratch,shell16_model_resource;
static bool shell16_registered;
static struct {
    CeShell16 rule;CeShell16Pose pose;
    uint32_t object,ref,vtable,owner,model;
} shell16;
static bool shell16_virtual(uint32_t object,unsigned slot,uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t entry=read32(read32(object)+slot);
    return entry>=MAIN && invoke(entry-MAIN,object,b,c,d,r);
}
static bool shell16_model_live(void) {
    return shell16.model && read32(shell16.model)==MAIN+0x176bbe0 &&
        ((read32(shell16.model+12)&7u)-1u)<2u;
}
static bool shell16_owned(void) {
    return shell16.object && shell16.ref && read32(shell16.object)==shell16.vtable &&
        read32(shell16.object+4972)==shell16.ref && read32(shell16.ref+12)==shell16.owner &&
        (read32(shell16.ref+8)&255u)==0 && (read32(shell16.object+4)&0xfeu)!=0xfeu;
}
static void shell16_stop(void) {
    uint32_t r=0;
    if(shell16_model_live())shell16_virtual(shell16.model,64,0,0,0,&r);
    if(shell16_owned())invoke(0x3fbed0,shell16.object,1,0,0,&r);
    memset(&shell16,0,sizeof shell16);
}
static bool shell16_prepare_scratch(void) {
    if(shell16_scratch)return true;
    shell16_scratch=alloc_guest(512);return shell16_scratch && span(shell16_scratch,512);
}
static bool shell16_resources(void) {
    uint32_t manager=read32(MAIN+0x2126a64),sm=read32(MAIN+0x1892550),r=0;
    if(!manager || !sm || !shell16_scratch)return false;
    if(!shell16_model_resource) {
        const char name[]="ceadeus\\s016\\model";
        memcpy((void *)(GB+shell16_scratch+256),name,sizeof name);
        if(!shell16_virtual(manager,48,MAIN+0x21251c8,shell16_scratch+256,1,&r) || !r)return false;
        shell16_model_resource=r;
    }
    /* Registration queries preloaded resources; it does not load an ARC.
     * CE004 mounts the full source dependency tree in the enemy ARC. */
    if(!shell16_registered) {
        if(!invoke(0x48c388,sm,ce.actor,231,0,&r))return false;
        shell16_registered=true;
    }
    uint32_t root=read32(sm+28+231*4);
    return root && (read32(root+80)&17u)==1 && (read32(shell16_model_resource+80)&17u)==1;
}
static bool ce_visual_model_create_in_area(uint32_t resource,unsigned area,uint32_t *created) {
    uint32_t manager=read32(MAIN+0x2126f48),r=0,model=0;
    if(!manager || !invoke(0x539820,4976,16,0,0,&model) || !model ||
       !invoke(0x53985c,model,8,0,0,&r))return false;
    *created=model;
    uint32_t args[]={manager,model,19,MAIN+0x162b858,1};
    if(!guest_call(NULL,0x3ea218,args,5,NULL,0,&r) ||
       !shell16_virtual(model,164,area,0,0,&r) ||
       !shell16_virtual(model,88,resource,0,0,&r))return false;
    put32(model+256,4);
    /* Preserve the source UV material animation chosen by native autoplay. */
    uint32_t mats=read32(model+248),n=read32(model+252);
    for(unsigned i=0;mats && i<n;i++) {
        uint32_t mat=read32(mats+i*4),set=mat?read32(mat+116):0;
        for(unsigned slot=0;set && slot<4;slot++) {
            uint32_t index=read32(mat+80+8*slot);
            if(index!=UINT16_MAX && !invoke(0xb0cab0,mat,slot,index,0,&r))return false;
        }
    }
    return true;
}
static bool ce_visual_model_create(uint32_t resource,uint32_t *created) {
    return ce_visual_model_create_in_area(resource,read8(ce.actor+0x1054),created);
}
static void ce_visual_model_refresh(uint32_t model) {
    /* 539D74 is the per-frame carrier update, NOT a transform producer.
     * 539D58 is only its life1->2 initializer (C07710..C0771C).
     * Native shells call 93AF60 for themselves (492D48); these independent
     * carriers have no parent doing so. Consume the authored pose through
     * the real local/world/palette producer before bounds/draw submission. */
    uint32_t r=0;
    if(!invoke(0x93af60,model,0,0,0,&r) || !invoke(0x93a710,model,0,0,0,&r))ce.gu.failed=1;
}
static bool shell16_model_create(void) {
    return ce_visual_model_create(shell16_model_resource,&shell16.model);
}
static bool shell16_begin_sub(unsigned subtype,float scale) {
    if(shell16.object && !shell16_owned())shell16_stop();
    if(shell16.object || !shell16_resources())return false;
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0,r=0;
    if(!invoke(0x3faf28,64,16,0,0,&request) || !span(request,64))return false;
    memset((void *)(GB+request),0,64);
    put32(request,MAIN+0x17556a0);put32(request+4,231);put32(request+8,0);put32(request+12,ce.actor);
    memcpy((void *)(GB+request+16),(void *)(GB+ce.record+64),12);put32(request+52,read32(ce.record+84));
    uint16_t serial=65535;memcpy((void *)(GB+request+60),&serial,2);
    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5720))return false;
    shell16.object=object;shell16.owner=ce.actor;shell16.ref=read32(object+4972);shell16.vtable=read32(object);
    uint32_t angles[3];memcpy(angles,(void *)(GB+ce.record+80),12);
    ceadeus_shell16_init_sub(&shell16.rule,subtype,(uint16_t)read32(ce.actor+0x4b4),angles,scale>0.f?scale:1.f);
    /* Source init27E91E0 copies the creation position to both collision
     * endpoints without running27E94B0. Keep that state until first tick. */
    memcpy(shell16.pose.endpoint,(void *)(GB+ce.record+64),12);
    memcpy(shell16.pose.anchor,shell16.pose.endpoint,12);
    memcpy((void *)(GB+object+0x1000),shell16.pose.anchor,12);
    if(!shell16_model_create()){shell16_stop();return false;}
    uint32_t args[]={object,0,subtype==1u?1u:0u,UINT32_MAX,0x1f,2,65535};
    if(!invoke(0x4a2a50,object,0,0,0,&r) || !guest_call(NULL,0x4a2790,args,7,NULL,0,&r)) {
        shell16_stop();return false;
    }
    /* Source212F098 extras, same retained native slot layout as the body's
     * adapter. AutomaticFFFF serial must remain full-word0000FFFF. */
    uint32_t slot=object+5032;float repeat=0;
    *(uint8_t *)(GB+slot+58)=2;memcpy((void *)(GB+slot+100),&repeat,4);
    const uint8_t extras[]={0,70,0};memcpy((void *)(GB+slot+87),extras,3);
    return true;
}
static inline bool shell16_begin(void) { return shell16_begin_sub(0,1.f); }
static void shell16_apply(void *context,uint32_t op,uint32_t mode) {
    (void)context;uint32_t r=0,object=shell16.object;
    if(op==CE_S16_RETIRE){shell16_stop();return;}
    if(op==CE_S16_CLEAR) {if(!invoke(0x4a2a50,object,0,0,0,&r))ce.gu.failed=1;return;}
    if(op==CE_S16_REFRESH){float value=100;memcpy((void *)(GB+object+5128),&value,4);return;}
    if(op!=CE_S16_POSE)return;
    if(!invoke(0xc1660,ce.actor,3,shell16_scratch,0,&r)){ce.gu.failed=1;return;}
    float matrix[16];memcpy(matrix,(void *)(GB+shell16_scratch),sizeof matrix);
    if(!mode && !invoke(0x496f0,0,0,0,0,&r)){ce.gu.failed=1;return;}
    if(shell16.rule.subtype==1u || shell16.rule.subtype==18u || shell16.rule.subtype==19u) {
        float basis[16];
        ceadeus_shell16_pose_bone(&shell16.rule,mode,r,matrix,&shell16.pose,basis);
        memcpy((void *)(GB+shell16_scratch),basis,sizeof basis);
        if(!invoke(0x72ea8,shell16.model+80,shell16_scratch,0,0,&r)){ce.gu.failed=1;return;}
        memcpy(shell16.pose.quaternion,(void *)(GB+shell16.model+80),16);
    } else {
        ceadeus_shell16_pose(&shell16.rule,mode,r,matrix+12,matrix,&shell16.pose);
        memcpy((void *)(GB+shell16.model+80),shell16.pose.quaternion,16);
    }
    memcpy((void *)(GB+shell16.model+64),shell16.pose.model_position,12);put32(shell16.model+76,0);
    memcpy((void *)(GB+shell16.model+96),shell16.pose.scale,12);
    /* Source0 uses2279188 (model colour), rather than model154 multiplier. */
    /* Source stores ARGB big-endian; GU72C08 consumes RGBA little-endian.
     * Both reach the cloned material colour virtual (source44/GU2C).
     * Source model10035B94 virtual154 is237B820, an empty method: do not
     * multiply whole-model alpha as well. */
    put32(shell16_scratch+128,0x00ffffffu|(shell16.pose.alpha<<24));
    if(!invoke(0x72c08,shell16.model,shell16_scratch+128,0,0,&r))ce.gu.failed=1;
    memcpy((void *)(GB+object+64),shell16.pose.endpoint,12);
    memcpy((void *)(GB+object+0x1000),shell16.pose.anchor,12);
}
static void shell16_tick_hook(Cpu *c) {
    uint32_t object=c->r[0];
    if(object!=shell16.object || !object) {
        forward_shared(c,CE_HOST_SHELL16_TICK,shell16_tick_previous);return;
    }
    Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
    if(!shell16_owned()) {
        /* The separately registered model can outlive a recycled shell.
         * Retire it before dropping ownership; never retire the new shell. */
        shell16_stop();active_cpu=old;
        forward_shared(c,CE_HOST_SHELL16_TICK,shell16_tick_previous);return;
    }
    CeShell16Input in={.dt=readf(object+28),.fade_dt=readf(object+28),
        .owner_life=read32(shell16.owner+12)&7u,.owner_invalid=!private_actor(shell16.owner),
        .motion=(uint16_t)read32(shell16.owner+0x4b4)};
    if(!in.owner_invalid) {
        uint32_t args[]={shell16.owner,0,0};float fp[]={ce_s16_fade_frame(shell16.rule.subtype),0};
        if(!guest_call(NULL,0xb0a60,args,3,fp,2,&r))ce.gu.failed=1;
        in.cross510=r;
    }
    ceadeus_shell16_tick(&shell16.rule,&in,shell16_apply,NULL);
    if(shell16.object) {
        float lifetime=fmaxf(readf(object+28),1),zero=0;
        memcpy((void *)(GB+object+5652),&lifetime,4);memcpy((void *)(GB+object+5656),&zero,4);
        active_cpu=old;forward_shared(c,CE_HOST_SHELL16_TICK,shell16_tick_previous);
        if(shell16.object && !shell16_owned()) {
            active_cpu=c;shell16_stop();active_cpu=old;
        }
        return;
    }
    active_cpu=old;c->r[0]=0;
}
static void shell16_collision_hook(Cpu *c) {
    if(c->r[0]==shell16.object && shell16_owned()) {
        /* GU492D38 overwrites the tail after the motion callback. */
        memcpy((void *)(GB+shell16.object+64),shell16.pose.endpoint,12);
        memcpy((void *)(GB+shell16.object+0x1000),shell16.pose.anchor,12);
    }
    forward_shared(c,CE_HOST_SHELL16_COLLISION,shell16_collision_previous);
}

/* Source016/5 is a cinematic carrier: same source model pointer as0
 * (27ECC64..84), independently owned so combat016/0 is unchanged. */
static struct {CeShell16 rule;CeShell16Pose pose;uint32_t model,owner;} shell16_movie;
static void shell16_movie_stop(void) {
    uint32_t r=0;
    if(shell16_movie.model && read32(shell16_movie.model)==MAIN+0x176bbe0 &&
       ((read32(shell16_movie.model+12)&7u)-1u)<2u)
        shell16_virtual(shell16_movie.model,64,0,0,0,&r);
    memset(&shell16_movie,0,sizeof shell16_movie);
}
static void shell16_movie_apply(void *context,uint32_t op,uint32_t mode);
static bool shell16_movie_begin(void) {
    if(shell16_movie.model || !shell16_resources())return false;
    if(!ce_visual_model_create(shell16_model_resource,&shell16_movie.model)) {
        shell16_movie_stop();return false;
    }
    shell16_movie.owner=ce.actor;
    uint32_t angles[3];memcpy(angles,(void *)(GB+ce.record+80),12);
    ceadeus_shell16_init(&shell16_movie.rule,(uint16_t)read32(ce.actor+0x4b4),angles,1);
    shell16_movie_apply(NULL,CE_S16_POSE,0);
    if(shell16_movie.model)ce_visual_model_refresh(shell16_movie.model);
    return true;
}
static void shell16_movie_apply(void *context,uint32_t op,uint32_t mode) {
    (void)context;
    if(op==CE_S16_RETIRE){shell16_movie_stop();return;}
    if(op!=CE_S16_POSE)return;
    uint32_t r=0,model=shell16_movie.model;
    if(!invoke(0xc1660,shell16_movie.owner,3,shell16_scratch,0,&r)){ce.gu.failed=1;return;}
    float matrix[16],q[4];memcpy(matrix,(void *)(GB+shell16_scratch),64);
    /* Source25BE184 copies the full joint basis (including owner scale).
     * Rotate that basis before taking the local offset. Decomposing a scaled
     * joint directly as a quaternion loses the original cinematic position. */
    float h=5461.f*(6.2831854820251465f/65536.f),sn=sinf(h),cs=cosf(h);
    for(unsigned j=0;j<3;j++) {
        float y=matrix[4+j],z=matrix[8+j];
        matrix[4+j]=cs*y+sn*z;matrix[8+j]=cs*z-sn*y;
    }
    /* 3U 0x02480F58 passes offset (0,-50,0) to uShell016/5 (0x027E99B4),
     * matching combat uShell016/0/18/19 (-50 along tilted bone-3 Y). */
    float position[3];for(unsigned j=0;j<3;j++)position[j]=matrix[12+j]-50.f*matrix[4+j];
    h=(uint16_t)(uint32_t)(5461.f*shell16_movie.rule.spin)*(6.2831854820251465f/65536.f);
    sn=sinf(h);cs=cosf(h);
    for(unsigned j=0;j<3;j++) {
        float x=matrix[j],y=matrix[4+j];
        matrix[j]=cs*x+sn*y;matrix[4+j]=cs*y-sn*x;
    }
    float joint_scale[3];
    for(unsigned axis=0;axis<3;axis++) {
        unsigned k=4*axis;
        joint_scale[axis]=sqrtf(matrix[k]*matrix[k]+matrix[k+1]*matrix[k+1]+matrix[k+2]*matrix[k+2]);
        for(unsigned j=0;j<3;j++)matrix[k+j]/=joint_scale[axis];
    }
    memcpy((void *)(GB+shell16_scratch),matrix,64);
    if(!invoke(0x72ea8,model+80,shell16_scratch,0,0,&r)){ce.gu.failed=1;return;}
    memcpy(q,(void *)(GB+model+80),16);
    float time=shell16_movie.rule.elapsed;
    float xy=mode?(time<10?1-time/10:0):(time<3?(time/3)*.6000000238418579f:.6000000238418579f);
    float z=mode?(time<2?2+(time/2)*.4749999046325684f:2.4749999046325684f):
        (time<5?(time/5)*2.200000047683716f:2.200000047683716f);
    if(!mode){if(!invoke(0x496f0,0,0,0,0,&r)){ce.gu.failed=1;return;}xy=fmaf((float)(r&1),.1f,xy);}
    memcpy((void *)(GB+model+64),position,12);put32(model+76,0);
    memcpy((void *)(GB+model+80),q,16);
    float scale[3]={xy*joint_scale[0],xy*joint_scale[1],z*joint_scale[2]};memcpy((void *)(GB+model+96),scale,12);
    unsigned alpha=mode?((int)time>10?0:(unsigned)fmaf(-255.f,(float)(int)time/10.f,255.f)):((int)time>=2?255:(unsigned)(255.f*((float)(int)time/2.f)));
    put32(shell16_scratch+128,0x00ffffffu|(alpha<<24));
    if(!invoke(0x72c08,model,shell16_scratch+128,0,0,&r))ce.gu.failed=1;
}
static bool shell16_movie_tick(Cpu *c) {
    if(!shell16_movie.model || c->r[0]!=shell16_movie.model)return false;
    Cpu *old=active_cpu;active_cpu=c;
    if(!ce.demo.playing || !private_actor(shell16_movie.owner) ||
       read32(shell16_movie.model)!=MAIN+0x176bbe0 ||
       ((read32(shell16_movie.model+12)&7u)-1u)>=2u) {
        shell16_movie_stop();active_cpu=old;c->r[0]=0;return true;
    }
    uint32_t model=shell16_movie.model,r=0,args[]={shell16_movie.owner,0,0};float fp[]={920,0};
    CeShell16Input in={.dt=readf(model+28),.fade_dt=readf(model+28),
        .owner_life=read32(shell16_movie.owner+12)&7u,
        .motion=(uint16_t)read32(shell16_movie.owner+0x4b4)};
    if(!guest_call(NULL,0xb0a60,args,3,fp,2,&r))ce.gu.failed=1;
    in.cross510=r;ceadeus_shell16_tick(&shell16_movie.rule,&in,shell16_movie_apply,NULL);
    if(shell16_movie.model)ce_visual_model_refresh(shell16_movie.model);
    active_cpu=old;return true;
}
