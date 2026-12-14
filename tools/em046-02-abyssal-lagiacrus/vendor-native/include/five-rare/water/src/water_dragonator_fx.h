/* Source026 kind7 model and source028 kind8 group8000. Native uModel and PEL
 * allocation/bind/release reuse water_abyssal_native_models/water_effects. */
#include "dragonator_fx_data.h"
static uint32_t dragon_wave_resource,dragon_spray_resource;
static struct {uint32_t model;float timer,alpha_time,roll;unsigned phase;} dragon_wave[3];

static bool dragon_virtual(uint32_t object,unsigned slot,uint32_t a,uint32_t b,uint32_t d,uint32_t*r) {
    uint32_t pc=read32(read32(object)+slot);
    return pc && call(pc,(uint32_t[]){object,a,b,d},4,NULL,0,r);
}
static void dragon_fx_prepare(void) {
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager)return;
    const char *names[]={"water\\dragon\\wave","water\\dragon\\bank"};
    uint32_t *resources[]={&dragon_wave_resource,&dragon_spray_resource};
    for(unsigned i=0;i<2;i++)if(!*resources[i]) {
        memcpy((void*)(GB+dragon_scratch+64),names[i],strlen(names[i])+1);
        if(dragon_virtual(manager,48,MAIN+(i?0x1889fdc:0x21251c8),dragon_scratch+64,1,&r))
            *resources[i]=r;
    }
    if(log_line)log_line("[WaterDragonator] firing-resources model=%08x spray-bank=%08x source_kinds=(26/7,28/8) group=8000 layers=6\n",dragon_wave_resource,dragon_spray_resource);
}
static void dragon_wave_stop(unsigned i) {
    uint32_t o=dragon_wave[i].model,r=0;
    if(o && read32(o)==MAIN+0x176bbe0 && ((read32(o+12)&7u)-1u)<2u)
        dragon_virtual(o,64,0,0,0,&r);
    memset(&dragon_wave[i],0,sizeof dragon_wave[i]);
}
static void dragon_fx_reset(void) {
    uint32_t r=0;
    for(unsigned i=0;i<3;i++)dragon_wave_stop(i);
    if(dragon_wave_resource)invoke(0x887660,dragon_wave_resource,0,0,0,&r);
    if(dragon_spray_resource)invoke(0x887660,dragon_spray_resource,0,0,0,&r);
    dragon_wave_resource=dragon_spray_resource=0;
}
static void dragon_wave_begin(unsigned i) {
    uint32_t model=0,r=0,manager=read32(MAIN+0x2126f48);
    if(!manager || !dragon_wave_resource)return;
    dragon_wave_stop(i);
    if(!invoke(0x539820,4976,16,0,0,&model) || !model)return;
    invoke(0x53985c,model,8,0,0,&r);
    if(!call(MAIN+0x3ea218,(uint32_t[]){manager,model,19,MAIN+0x162b858,1},5,NULL,0,&r))return;
    dragon_wave[i].model=model;
    if(!dragon_virtual(model,164,3,0,0,&r) ||
       !dragon_virtual(model,88,dragon_wave_resource,0,0,&r)){dragon_wave_stop(i);return;}
    put32(model+256,4);putf(model+96,12);putf(model+100,12);putf(model+104,14);
    putf(model+344,0);
    uint32_t mats=read32(model+248),n=read32(model+252);
    for(unsigned k=0;mats && k<n;k++) {
        uint32_t mat=read32(mats+4*k);
        for(unsigned slot=0;mat && read32(mat+116) && slot<4;slot++) {
            uint32_t index=read32(mat+80+8*slot);
            if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
        }
    }
}
static void dragon_spray_begin(unsigned i) {
    uint32_t prior=water_fx_resource;
    water_fx_resource=dragon_spray_resource;
    float yaw=49153*(2*PI/65536),pos[3];
    memcpy(pos,dragon_anchor[i],12);
    /* Source235585C: local(0,0,-3200) rotated about shaft Y only. */
    pos[0]+=-3200*sinf(yaw);pos[2]+=-3200*cosf(yaw);
    const float angles[]={0,(49153+32768)*(2*PI/65536),i==1?-545*(2*PI/65536):0};
    bool ok=water_fx_post(0,pos,angles);
    water_fx_resource=prior;
    if(log_line)log_line("[WaterDragonator] firing-effect shaft=%u model=%08x spray=%u source_mask=8000\n",i,dragon_wave[i].model,ok);
}
static void dragon_fx_tick(float dt) {
    const float begins[]={45,51,47};
    for(unsigned i=0;i<3;i++) {
        if(dragon.fired && dragon.elapsed>=begins[i] && !(dragon.effects&(1u<<i))) {
            dragon.effects|=1u<<i;dragon_wave_begin(i);dragon_spray_begin(i);
        }
        if(!dragon_wave[i].model)continue;
        if(u8(s.actor+0x1054)!=3){dragon_wave_stop(i);continue;}
        if(!dragon_wave[i].phase)dragon_wave[i].phase=1;
        else dragon_wave[i].alpha_time+=dt;
        float t=dragon_wave[i].alpha_time;
        if(t>=12){dragon_wave_stop(i);continue;}
        unsigned alpha=dragon_wave_alpha[(unsigned)t];
        float distance=5000*dt+(i==1?2275:2675)*dragon_wave[i].timer/12;
        float yaw=(49153+32768)*(2*PI/65536),pitch=0,roll=(i==1?-545:0)*(2*PI/65536);
        /* Rx/Ry/Rz source order: localZ rotated by yaw, then pitch/roll. */
        float local[]={distance*sinf(yaw),0,distance*cosf(yaw)};
        float x=local[0]*cosf(roll),y=local[0]*sinf(roll);
        uint32_t o=dragon_wave[i].model,r=0;
        putf(o+64,dragon_anchor[i][0]+x);putf(o+68,dragon_anchor[i][1]+y);
        putf(o+72,dragon_anchor[i][2]+local[2]);putf(o+344,alpha/255.f);
        dragon_wave[i].roll+=256*dt;
        const float angles[]={pitch,yaw,roll+dragon_wave[i].roll*(2*PI/65536)};
        memcpy((void*)(GB+dragon_scratch+96),angles,12);
        invoke(0x8a7dc4,o,dragon_scratch+96,0,0,&r);
        dragon_wave[i].timer=fminf(4,dragon_wave[i].timer+dt);
    }
}
