/* Same native uModel constructor/registration/material path already used by
 * water_abyssal_native_modesns.h (GU49406C/49779C). LS has independent owners
 * and resources: no dependency on the monster's actor or effect controller. */
#include "water_sns_model_rules.h"
static uint32_t sns_model_resources[2];
static struct {uint32_t actor,model;WaterSnsModelRule rule;} sns_models[32];
static bool water_sns_model_virtual(uint32_t object,unsigned slot,uint32_t b,uint32_t c,uint32_t d) {
    uint32_t fn=read32(read32(object)+slot),r=0;
    return fn>=MAIN && invoke(fn-MAIN,object,b,c,d,&r);
}
static bool water_sns_model_live(uint32_t model) {
    return model && read32(model)==MAIN+0x176bbe0 && ((read32(model+12)&7u)-1u)<2u;
}
static void water_sns_modesns_stop(uint32_t a) {
    for(unsigned i=0;i<32;i++)if(sns_models[i].model && (!a || sns_models[i].actor==a)) {
        if(water_sns_model_live(sns_models[i].model))water_sns_model_virtual(sns_models[i].model,64,0,0,0);
        memset(&sns_models[i],0,sizeof sns_models[i]);
    }
    if(!a)for(unsigned i=0;i<2;i++)if(sns_model_resources[i]) {
        uint32_t r=0;invoke(0x887660,sns_model_resources[i],0,0,0,&r);sns_model_resources[i]=0;
    }
}
static void water_sns_modesns_prewarm(void) {
    const char *names[]={"water\\lsfx\\wake","water\\lsfx\\finish"};
    for(unsigned i=0;i<2;i++)if(!sns_model_resources[i])
        sns_model_resources[i]=water_sns_audio_load(MAIN+0x21251c8,names[i]);
}
static uint32_t water_sns_model_create(uint32_t a,unsigned which) {
    uint32_t model=0,r=0,manager=read32(MAIN+0x2126f48);
    if(!manager || !sns_model_resources[which] ||
       !invoke(0x539820,4976,16,0,0,&model) || !model)return 0;
    if(!invoke(0x53985c,model,8,0,0,&r))return 0;
    uint32_t args[]={manager,model,19,MAIN+0x162b858,1};
    if(!call(MAIN+0x3ea218,args,5,NULL,0,&r))return 0;
    if(!water_sns_model_virtual(model,164,u8(a+0x1054),0,0) ||
       !water_sns_model_virtual(model,88,sns_model_resources[which],0,0)) {
        water_sns_model_virtual(model,64,0,0,0);return 0;
    }
    put32(model+256,4);putf(model+344,0);
    uint32_t mats=read32(model+248),n=read32(model+252);
    for(unsigned i=0;mats && i<n;i++) {
        uint32_t mat=read32(mats+i*4),set=mat?read32(mat+116):0;
        for(unsigned slot=0;set && slot<4;slot++) {
            uint32_t index=read32(mat+80+8*slot);
            if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
        }
    }
    return model;
}
static void water_sns_model_pose(unsigned i) {
    uint32_t model=sns_models[i].model,a=sns_models[i].actor,r=0;
    WaterSnsModelRule *s=&sns_models[i].rule;
    float pos[3];if(water_sns_fx_position(a,s->selector==10?1:2,0,pos))memcpy((void*)(GB+model+64),pos,12);
    memcpy((void*)(GB+model+96),s->scale,12);putf(model+344,s->alpha);
    if(s->selector!=10) {
        put32(scratch+944,((unsigned)(s->alpha*255+.5f)<<24)|0xffffff);
        invoke(0x72c08,model,scratch+944,0,0,&r);
    }
    float x=(uint16_t)s->angles[0]*(PI/65536),y=(uint16_t)s->angles[1]*(PI/65536),z=(uint16_t)s->angles[2]*(PI/65536);
    float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
    /* JP205C350(yaw),205C1A0(pitch),205C350(event Y offset),
     * 205C500(animated Z). The event offset is not a Z angle. */
    float offset=s->selector==10?0:(uint16_t)s->spin*(PI/65536);
    float so=sinf(offset),co=cosf(offset);
    float qx=sx*(cy*co+sy*so),qy=cx*(sy*co+cy*so);
    float qz=sx*(-sy*co+cy*so),qw=cx*(cy*co-sy*so);
    float q[]={qx*cz+qy*sz,qy*cz-qx*sz,qz*cz+qw*sz,qw*cz-qz*sz};
    memcpy((void*)(GB+model+80),q,sizeof q);
}
static void water_sns_model_spawn(uint32_t a,const WaterSnsModelEvent *e) {
    unsigned i=0;while(i<32 && sns_models[i].model)i++;if(i==32)return;
    uint32_t model=water_sns_model_create(a,e->selector==10?1:0);if(!model)return;
    uint32_t random=0;invoke(0x496f0,0,0,0,0,&random);
    sns_models[i].actor=a;sns_models[i].model=model;
    water_sns_model_rule_begin(&sns_models[i].rule,e->selector,random,u16(a+0xfe8)+e->pitch,u16(a+0xfec),e->spin);
    water_sns_model_pose(i);
}
static void water_sns_modesns_tick(uint32_t a,float dt) {
    for(unsigned i=0;i<32;i++)if(sns_models[i].model && sns_models[i].actor==a) {
        if(!water_sns_model_live(sns_models[i].model) || !water_sns_model_rule_step(&sns_models[i].rule,dt)) {
            if(water_sns_model_live(sns_models[i].model))water_sns_model_virtual(sns_models[i].model,64,0,0,0);
            memset(&sns_models[i],0,sizeof sns_models[i]);continue;
        }
        water_sns_model_pose(i);
        if(sns_models[i].rule.selector==0 && sns_models[i].rule.scale_phase==1 &&
           sns_models[i].rule.timer==10)water_sns_fx_wake_child(a);
        if(sns_models[i].rule.selector!=10)sns_models[i].rule.angles[2]+=256;
    }
}
