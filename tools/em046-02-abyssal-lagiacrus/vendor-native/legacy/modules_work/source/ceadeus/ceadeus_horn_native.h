/* Private em020 (single horn) & em070 (dual left/right horn) policy on the
 * already constructed GU embedded carve child (actor+0x7720). */
#include "ceadeus_goldbeard_data.h"
static uint32_t horn_physics_previous,horn_mask_previous;

static bool ce_horn_resources(void) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager || !shell16_scratch)return false;
    if(!ce.horn_resource) {
        const char name[]="enemy\\em058\\em058_00\\mod\\em058_00_tail";
        memcpy((void *)(GB+shell16_scratch+256),name,sizeof name);
        if(!shell16_virtual(manager,48,MAIN+0x21251c8,shell16_scratch+256,1,&r) || !r)return false;
        if((read32(r+80)&17u)!=1)return false;
        ce.horn_l_res=r;
        if(!invoke(0x7083c,ce.actor,r,0,0,&r))return false;
        ce.horn_resource=1;
    }
    if(ce_is_goldbeard() && !ce.horn_r_res) {
        const char rname[]="ceadeus\\em070\\r_horn";
        memcpy((void *)(GB+shell16_scratch+256),rname,sizeof rname);
        if(!shell16_virtual(manager,48,MAIN+0x21251c8,shell16_scratch+256,1,&r) || !r)return false;
        if((read32(r+80)&17u)!=1)return false;
        ce.horn_r_res=r;
    }
    return read32(ce.actor+0x7720+0xfc)!=0 && (!ce_is_goldbeard() || ce.horn_r_res!=0);
}
static void ce_horn_destroy_model(uint32_t *slot) {
    uint32_t m=*slot,r=0;
    if(m && read32(m)==MAIN+0x176bbe0 && ((read32(m+12)&7u)-1u)<2u)
        shell16_virtual(m,64,0,0,0,&r);
    *slot=0;
}
static void ce_horn_release(void) {
    uint32_t r=0;
    ce_horn_destroy_model(&ce.horn_l_attached);
    ce_horn_destroy_model(&ce.horn_r_attached);
    ce_horn_destroy_model(&ce.horn_l_static);
    if(ce.horn_r_res)invoke(0x887660,ce.horn_r_res,0,0,0,&r);
    ce.horn_r_res=0;ce.horn_l_res=0;
}
static void ce_horn_apply_materials(uint32_t model) {
    uint32_t mats=read32(model+248),n=read32(model+252);
    if(!mats || !n)return;
    if(n>3u)n=3u;
    unsigned area=read8(ce.actor+0x1054);
    bool movie=read8(ce.actor+0x73e0)==13u;
    float fresnel_f0=0.1f,reflect_rgb[3]={0.f,0.f,0.f};
    ce_visual_lut_params_species(2u,true,&fresnel_f0,reflect_rgb);
    for(unsigned slot=0;slot<n;slot++) {
        uint32_t mat=read32(mats+4u*slot);
        if(!mat)continue;
        uint32_t globals=ce_visual_cb(mat,0x16d);
        if(!globals)continue;
        /* 3U em070_l_horn/r_horn: slot 0 = solid horn, slot 1 = cap light (FAlbedoMapConstant,
         * fConstantColor at $Globals+208), slot 2 = m02_l_add/r_add (diffuse=0, emission=0). */
        if(slot==2u) {
            float zero=0.f;
            for(unsigned j=0;j<3;j++) {
                memcpy((void *)(GB+globals+4+4*j),&zero,4);
                memcpy((void *)(GB+globals+192+4*j),&zero,4);
            }
            continue;
        }
        if(slot==1u) {
            float lin[3];
            ce_visual_glow_linear(ce.glow_rgb,lin);
            memcpy((void *)(GB+globals+208),lin,12);
            continue;
        }
        float emission=movie || area==0?0.f:77.f*(0.5f/255.f);
        for(unsigned j=0;j<3;j++)memcpy((void *)(GB+globals+192+4*j),&emission,4);
        if(slot==0u) {
            memcpy((void *)(GB+globals+160),&fresnel_f0,4);
            uint32_t cbmat=ce_visual_cb(mat,0x214);
            if(cbmat)memcpy((void *)(GB+cbmat+16),reflect_rgb,12);
        }
    }
}
static void ce_horn_attached_place(uint32_t model,const float joint[16],const float q[4],
                                   const float scale[3],const float bind_root[3],uint32_t vis_mask) {
    float pos[3];
    for(unsigned i=0;i<3;i++)pos[i]=joint[12+i]
        -bind_root[0]*joint[i]-bind_root[1]*joint[4+i]-bind_root[2]*joint[8+i];
    memcpy((void *)(GB+model+64),pos,12);put32(model+76,0);
    memcpy((void *)(GB+model+80),q,16);
    memcpy((void *)(GB+model+96),scale,12);
    put32(model+0x110,vis_mask);
    put32(model+0x158,0x3f800000);
    ce_horn_apply_materials(model);
    ce_visual_model_refresh(model);
}
static void ce_horn_attached_sync(void) {
    /* 3U em070 body MOD only contains broken horn stumps (groups 4 & 14);
     * the intact left (group 12) and right (group 2) horns live exclusively
     * in em070_l_horn and em070_r_horn, attached to head bone 3 until broken. */
    if(!ce_is_goldbeard() || !ce.ready || !ce.actor || !ce.record || !shell16_scratch)return;
    if(ce.horn_stage>=1)ce_horn_destroy_model(&ce.horn_l_attached);
    if(ce.horn_stage>=2)ce_horn_destroy_model(&ce.horn_r_attached);
    if(ce.horn_stage>=2)return;
    unsigned area=read8(ce.actor+0x1054);
    if(area<1u || area>3u || !read32(ce.actor+0x494) || !read32(ce.actor+0x498))return;
    uint32_t r=0;
    if(!invoke(0xc1660,ce.actor,3,shell16_scratch,0,&r))return;
    float joint[16],rot[16],scale[3],q[4];
    memcpy(joint,(void *)(GB+shell16_scratch),64);
    memcpy(rot,joint,64);
    for(unsigned row=0;row<3;row++) {
        float *axis=rot+row*4,len=sqrtf(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
        if(!(len>1e-4f) || !isfinite(len))return;
        scale[row]=len;
        for(unsigned i=0;i<3;i++)axis[i]/=len;
    }
    memcpy((void *)(GB+shell16_scratch),rot,64);
    if(!invoke(0x72ea8,shell16_scratch+64,shell16_scratch,0,0,&r))return;
    memcpy(q,(void *)(GB+shell16_scratch+64),16);
    if(ce.horn_stage<1 && !ce.horn_l_attached && ce.horn_l_res) {
        if(ce_visual_model_create(ce.horn_l_res,&ce.horn_l_attached) && ce.horn_l_attached)
            put32(ce.horn_l_attached+0x110,1u<<12);
    }
    if(ce.horn_stage<2 && !ce.horn_r_attached && ce.horn_r_res) {
        if(ce_visual_model_create(ce.horn_r_res,&ce.horn_r_attached) && ce.horn_r_attached)
            put32(ce.horn_r_attached+0x110,1u<<2);
    }
    if(ce.horn_l_attached)
        ce_horn_attached_place(ce.horn_l_attached,joint,q,scale,ce_gb_l_horn_bind_root,1u<<12);
    if(ce.horn_r_attached)
        ce_horn_attached_place(ce.horn_r_attached,joint,q,scale,ce_gb_r_horn_bind_root,1u<<2);
}
static void ce_horn_visibility(void) {
    uint32_t word=read32(ce.actor+0x110);
    if(ce_is_goldbeard()) {
        /* 3U 0x10215778 em070 visibility table:
         *   left horn  (mask 0x0004, breaks first at stage>=1): intact=12+13, broken=14
         *   right horn (mask 0x0002, breaks second at stage>=2): intact=2+3, broken=4 */
        word&=~((1u<<2)|(1u<<3)|(1u<<4)|(1u<<12)|(1u<<13)|(1u<<14));
        if(ce.horn_stage<1)word|=(1u<<12)|(1u<<13);
        else word|=(1u<<14);
        if(ce.horn_stage<2)word|=(1u<<2)|(1u<<3);
        else word|=(1u<<4);
    } else {
        word=(word&~((1u<<3)|(1u<<4)))|(1u<<(ce.horn.accepted?4:3));
    }
    put32(ce.actor+0x110,word);
}
static void ce_horn_freeze_left_visual(void) {
    if(!ce.horn_l_res || ce.horn_l_static || !ce.horn.started)return;
    uint32_t child=ce.actor+0x7720,model=0;
    if(!ce_visual_model_create(ce.horn_l_res,&model) || !model)return;
    ce.horn_l_static=model;
    memcpy((void *)(GB+model+64),(void *)(GB+child+64),12);put32(model+76,0);
    memcpy((void *)(GB+model+80),(void *)(GB+child+80),16);
    memcpy((void *)(GB+model+96),(void *)(GB+child+96),12);
    put32(model+0x110,(1u<<12)|(1u<<14));
    put32(model+0x158,0x3f800000);
    ce_visual_model_refresh(model);
}
static void ce_horn_accept(void) {
    ce.horn.requested=true;
    if(ce_is_goldbeard()) {
        if(ce.horn_stage>=2)return;
        if(ce.horn_stage==1) {
            /* Stage 1 -> 2 (right horn break after HP<=65% native vt+234 gate):
             * preserve left horn visual on seabed, rebind carve child to r_horn,
             * and trigger a fresh native 2-carve child lifecycle. */
            if(!ce.horn_r_res)return;
            ce_horn_freeze_left_visual();
            uint32_t r=0,child=ce.actor+0x7720;
            if(!invoke(0x7083c,ce.actor,ce.horn_r_res,0,0,&r))return;
            *(uint8_t *)(GB+child+0x1470)=0;
            put32(ce.record+0x3b4,read32(ce.record+0x3b4)&~2u);
            uint32_t args[]={ce.actor,0,0,3,0};
            if(!guest_call(NULL,0xc2330,args,5,NULL,0,&r) || !(read32(ce.record+0x3b4)&2))return;
            memset(&ce.horn,0,sizeof ce.horn);
            ce.horn.requested=true;ce.horn.accepted=true;
            ce.horn_stage=2;
            ce_horn_destroy_model(&ce.horn_r_attached);
        } else {
            uint32_t result=0,args[]={ce.actor,0,0,3,0};
            if(!guest_call(NULL,0xc2330,args,5,NULL,0,&result) || !(read32(ce.record+0x3b4)&2))return;
            ce.horn.accepted=true;
            ce.horn_stage=1;
            ce_horn_destroy_model(&ce.horn_l_attached);
        }
    } else {
        if(ce.horn.accepted)return;
        uint32_t result=0,args[]={ce.actor,0,0,3,0};
        if(!guest_call(NULL,0xc2330,args,5,NULL,0,&result) || !(read32(ce.record+0x3b4)&2))return;
        ce.horn.accepted=true;
        ce.horn_stage=1;
    }
    for(unsigned i=0;i<3;i++)ce.horn.target[i]=readf(ce.record+64+4*i);
    CeWaterGround ground=ce_water_ground(read8(ce.actor+0x1054),ce.wall_bits[3],
        ce.horn.target[0],ce.horn.target[1],ce.horn.target[2]);
    if(isfinite(ground.water) && ce.horn.target[1]>ground.water)ce.horn.target[1]=ground.water;
    ce.horn.yaw=read32(ce.record+0x54);
    /* Source25BE22C water target has zero height offset. GU donor adds20. */
    memcpy((void *)(GB+ce.actor+0x8b60),ce.horn.target,12);
    ce_horn_visibility();
}
static void ce_horn_mask_hook(Cpu *c) {
    if(ce.ready && c->r[0]==ce.actor && private_actor(c->r[0]) && c->r[1]==2) {
        c->r[0]=ce.horn.accepted;return;
    }
    forward_shared(c,CE_HOST_HORN_MASK,horn_mask_previous);
}
static bool ce_horn_start(uint32_t child) {
    uint32_t r=0;
    if(!read32(child+0xfc) || !read32(ce.actor+0x494) || !read32(ce.actor+0x498))return false;
    if(!invoke(0xc1660,ce.actor,3,shell16_scratch,0,&r))return false;
    float joint[16];memcpy(joint,(void *)(GB+shell16_scratch),64);
    const float *bind_root=ce_horn_bind_root;
    uint32_t child_groups=(1u<<2)|(1u<<4);
    if(ce_is_goldbeard()) {
        if(ce.horn_stage>=2) {
            bind_root=ce_gb_r_horn_bind_root;
            child_groups=(1u<<2)|(1u<<4);
        } else {
            bind_root=ce_gb_l_horn_bind_root;
            child_groups=(1u<<12)|(1u<<14);
        }
    }
    for(unsigned i=0;i<3;i++)ce.horn.position[i]=joint[12+i]
        -bind_root[0]*joint[i]-bind_root[1]*joint[4+i]-bind_root[2]*joint[8+i];
    for(unsigned row=0;row<3;row++) {
        float *axis=joint+row*4,length=sqrtf(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
        for(unsigned i=0;i<3;i++)axis[i]/=length;
    }
    memcpy((void *)(GB+shell16_scratch),joint,64);
    if(!invoke(0x72ea8,child+80,shell16_scratch,0,0,&r))return false;
    ce.horn.started=true;
    *(uint8_t *)(GB+child+0x1470)=2;
    *(uint8_t *)(GB+child+0x139c)=1;
    put32(child+0x110,(read32(child+0x110)&~((1u<<2)|(1u<<4)|(1u<<12)|(1u<<14)))|child_groups);
    put32(child+0x1484,0x437f0000);put32(child+0x1488,0x437f0000);
    put32(child+0x148c,0);put32(child+0x14d0,0);
    float scale=readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
    for(unsigned i=0;i<3;i++)memcpy((void *)(GB+child+96+4*i),&scale,4);
    put32(child+0x158,0x3f800000);
    return true;
}
static void ce_horn_physics_hook(Cpu *c) {
    uint32_t child=c->r[0];
    if(!ce.ready || child!=ce.actor+0x7720 || c->r[1]!=ce.actor || !private_actor(ce.actor)) {
        forward_shared(c,CE_HOST_HORN_PHYSICS,horn_physics_previous);return;
    }
    Cpu *old=active_cpu;active_cpu=c;
    if(ce.horn.requested && !ce.horn.accepted)ce_horn_accept();
    if(!ce.horn.accepted){active_cpu=old;c->r[0]=0;return;}
    if(!ce.horn.started) {
        if(!ce_horn_start(child)){active_cpu=old;c->r[0]=0;return;}
        memcpy((void *)(GB+child+64),ce.horn.position,12);
        active_cpu=old;c->r[0]=0;return;
    }
    unsigned state=read8(child+0x1470);
    float dt=readf(ce.actor+28),position[3],q[4];
    ce_horn_step(&ce.horn,dt,state==2,position,q);
    memcpy((void *)(GB+child+64),position,12);
    memcpy((void *)(GB+child+0x1460),position,12);
    memcpy((void *)(GB+child+0x1440),position,12);
    memcpy((void *)(GB+child+80),q,16);
    const float identity[4]={0,0,0,1};
    memcpy((void *)(GB+child+0x14a0),q,16);
    memcpy((void *)(GB+child+0x14b0),identity,16);
    memcpy((void *)(GB+child+0x14c0),identity,16);
    float scale=readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
    for(unsigned i=0;i<3;i++)memcpy((void *)(GB+child+96+4*i),&scale,4);
    put32(child+0x158,0x3f800000);
    if(state==2 && ce.horn.elapsed>=CE_HORN_SOURCE_DURATION*2.f) {
        *(uint8_t *)(GB+child+0x1470)=3;
        ce.horn.phase_y=ce.horn.phase_x=0;
    } else if(state>=3) {
        /* Native state3 creates AC780->ABA9C once; state4 owns actual carve
         * update/exhaustion/cancel. Never synthesize an interaction/count. */
        forward_shared(c,CE_HOST_HORN_PHYSICS,horn_physics_previous);
    }
    active_cpu=old;c->r[0]=0;
}
