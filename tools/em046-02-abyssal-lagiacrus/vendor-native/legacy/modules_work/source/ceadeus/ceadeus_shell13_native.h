/* Original013/2/3/4 visuals: independently registered native uModel clock.
 * GU vtable+24 is continuous; +18 initializes life1->2 only.
 * No extra collision shell: these source013 subtypes have no attack slot. */
#include "ceadeus_shell13.h"
static bool ce_wall_model_tick(Cpu *c);
static uint32_t shell13_model_resource,shell13_tick_previous;
static struct {CeShell13 rule;CeShell13Pose pose;uint32_t model,owner,subtype;} shell13;
static bool shell13_model_live(void) {
    return shell13.model && read32(shell13.model)==MAIN+0x176bbe0 &&
        ((read32(shell13.model+12)&7u)-1u)<2u;
}
static void shell13_stop(void) {
    uint32_t r=0;
    if(shell13_model_live())shell16_virtual(shell13.model,64,0,0,0,&r);
    memset(&shell13,0,sizeof shell13);
}
static bool shell13_resources(void) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager || !shell16_scratch)return false;
    if(!shell13_model_resource) {
        const char name[]="ceadeus\\s013\\model";
        memcpy((void *)(GB+shell16_scratch+256),name,sizeof name);
        if(!shell16_virtual(manager,48,MAIN+0x21251c8,shell16_scratch+256,1,&r) || !r)return false;
        shell13_model_resource=r;
    }
    return (read32(shell13_model_resource+80)&17u)==1;
}
static bool shell13_begin_kind(unsigned subtype) {
    if(shell13.model || !shell13_resources())return false;
    if(!ce_visual_model_create(shell13_model_resource,&shell13.model)) {shell13_stop();return false;}
    shell13.owner=ce.actor;shell13.subtype=subtype;uint32_t angles[3],r=0;
    memcpy(angles,(void *)(GB+ce.record+80),12);
    ceadeus_shell13_init(&shell13.rule,(uint16_t)read32(ce.actor+0x4b4),angles);
    memcpy((void *)(GB+shell13.model+64),(void *)(GB+ce.record+64),12);
    /* Source2278E7C sets material0 to ARGB FFC19A7B. This converted
     * model has exactly one material, so GU72C08 reaches the same set. */
    if(read32(shell13.model+252)!=1){shell13_stop();return false;}
    put32(shell16_scratch+128,0xff7b9ac1u);
    if(!invoke(0x72c08,shell13.model,shell16_scratch+128,0,0,&r)){shell13_stop();return false;}
    return true;
}
static bool shell13_begin(void){return shell13_begin_kind(2);}
static void shell13_apply(void *context,uint32_t op,uint32_t mode) {
    (void)context;uint32_t r=0;
    if(op==CE_S13_RETIRE){shell13_stop();return;}
    /*27AE840/27AE858 refresh/clear shell presentation lists. This
     * subtype has neither attached effects nor collision registrations. */
    if(op!=CE_S13_POSE)return;
    if(!invoke(0xc1660,shell13.owner,3,shell16_scratch,0,&r)){ce.gu.failed=1;return;}
    float matrix[16];uint32_t angles[3];
    memcpy(matrix,(void *)(GB+shell16_scratch),sizeof matrix);
    memcpy(angles,(void *)(GB+ce.record+80),sizeof angles);
    ceadeus_shell13_pose(&shell13.rule,mode,matrix+12,angles,&shell13.pose);
    if(shell13.subtype==3 || shell13.subtype==4) {
        /*27E364C: live joint rotation, normalize row axes205CB18(1,1,1),
         * offset(0,-400,1050), local X5000 then the authored Y spin. */
        for(unsigned row=0;row<3;row++) {
            float *v=matrix+row*4,length=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
            for(unsigned j=0;j<3;j++)v[j]/=length;
        }
        for(unsigned j=0;j<3;j++)shell13.pose.position[j]=matrix[12+j]-400.f*matrix[4+j]+1050.f*matrix[8+j];
        memcpy((void *)(GB+shell16_scratch),matrix,64);
        if(!invoke(0x72ea8,shell13.model+80,shell16_scratch,0,0,&r))return;
        float base[4];memcpy(base,(void *)(GB+shell13.model+80),16);
        float a=0x5000*(3.1415927410125732f/65536.f),sn=sinf(a),cs=cosf(a);
        float x=base[0]*cs+base[3]*sn,y=base[1]*cs+base[2]*sn,
              z=base[2]*cs-base[1]*sn,w=base[3]*cs-base[0]*sn;
        a=(float)(uint16_t)shell13.rule.spin*(3.1415927410125732f/65536.f);sn=sinf(a);cs=cosf(a);
        shell13.pose.quaternion[0]=x*cs-z*sn;shell13.pose.quaternion[1]=y*cs+w*sn;
        shell13.pose.quaternion[2]=z*cs+x*sn;shell13.pose.quaternion[3]=w*cs-y*sn;
    }
    memcpy((void *)(GB+shell13.model+64),shell13.pose.position,12);put32(shell13.model+76,0);
    memcpy((void *)(GB+shell13.model+80),shell13.pose.quaternion,16);
    memcpy((void *)(GB+shell13.model+96),shell13.pose.scale,12);
    /* Source22791F8 writes model154; GU895DDC passes158 to886BB4. */
    float alpha=(float)shell13.pose.alpha/255.f;
    memcpy((void *)(GB+shell13.model+0x158),&alpha,4);
}
static void shell13_tick_hook(Cpu *c) {
    if(ce_wall_model_tick(c))return;
    if(shell16_movie_tick(c)){if(shell16_movie.model)forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);return;}
    if(shell16.model && c->r[0]==shell16.model && shell16_model_live()) {
        Cpu *old=active_cpu;active_cpu=c;
        ce_visual_model_refresh(shell16.model);active_cpu=old;
        forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);return;
    }
    if(!shell13.model || c->r[0]!=shell13.model) {
        forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);return;
    }
    Cpu *old=active_cpu;active_cpu=c;
    if(!shell13_model_live()) {memset(&shell13,0,sizeof shell13);active_cpu=old;return;}
    uint32_t model=shell13.model,r=0;float dt=readf(model+28);
    if(shell13.subtype==4 && !ce.demo.playing){shell13_stop();active_cpu=old;c->r[0]=0;return;}
    CeShell13Input in={.dt=dt*.5f,.fade_dt=dt,.owner_invalid=!private_actor(shell13.owner)};
    if(!in.owner_invalid) {
        in.motion=(uint16_t)read32(shell13.owner+0x4b4);
        uint32_t args[]={shell13.owner,0,0};float fp[]={shell13.subtype==3?666:shell13.subtype==4?880:470,0};
        if(!guest_call(NULL,0xb0a60,args,3,fp,2,&r))ce.gu.failed=1;
        in.cross470=r;
    }
    ceadeus_shell13_tick(&shell13.rule,&in,shell13_apply,NULL);
    if(shell13.model)ce_visual_model_refresh(shell13.model);
    active_cpu=old;
    if(shell13.model)forward_shared(c,CE_HOST_SHELL13_TICK,shell13_tick_previous);
    else c->r[0]=0;
}
