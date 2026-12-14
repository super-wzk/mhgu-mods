/* Reuse the accepted native uModel/PEL ownership flow. Positions and timing
 * come from m14's source controller; no m07 shaft positions or camera event9. */
#include "tainted_facility_fx_source.h"
static struct {uint32_t model,resource[2];bool emitted;} facility_fx;
static bool facility_virtual(uint32_t object,unsigned slot,uint32_t a,uint32_t b,uint32_t d,uint32_t *r){
    uint32_t pc=read32(read32(object)+slot);
    return pc && call(pc,(uint32_t[]){object,a,b,d},4,NULL,0,r);
}
static void facility_wave_stop(void){
    uint32_t o=facility_fx.model,r=0;
    if(o && read32(o)==MAIN+0x176bbe0 && ((read32(o+12)&7u)-1u)<2u)
        facility_virtual(o,64,0,0,0,&r);
    facility_fx.model=0;
}
static void facility_fx_reset(void){
    facility_wave_stop();uint32_t r=0;
    for(unsigned i=0;i<2;i++)if(facility_fx.resource[i])invoke(0x887660,facility_fx.resource[i],0,0,0,&r);
    memset(&facility_fx,0,sizeof facility_fx);
}
static void facility_fx_prepare(void){
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager)return;
    const char *names[]={"water\\dragon\\wave","water\\dragon\\bank"};
    for(unsigned i=0;i<2;i++)if(!facility_fx.resource[i]){
        memcpy((void*)(GB+scratch+432),names[i],strlen(names[i])+1);
        if(facility_virtual(manager,48,MAIN+(i?0x1889fdc:0x21251c8),scratch+432,1,&r))facility_fx.resource[i]=r;
    }
}
static void facility_fx_begin(void){
    uint32_t manager=read32(MAIN+0x2126f48),model=0,r=0;
    facility_fx_prepare();facility_wave_stop();
    if(manager && facility_fx.resource[0] && invoke(0x539820,4976,16,0,0,&model) && model){
        invoke(0x53985c,model,8,0,0,&r);
        if(call(MAIN+0x3ea218,(uint32_t[]){manager,model,19,MAIN+0x162b858,1},5,NULL,0,&r)){
            facility_fx.model=model;
            if(facility_virtual(model,164,1,0,0,&r) && facility_virtual(model,88,facility_fx.resource[0],0,0,&r)){
                put32(model+256,4);putf(model+96,12);putf(model+100,12);putf(model+104,14);putf(model+344,0);
                uint32_t mats=read32(model+248),n=read32(model+252);
                for(unsigned k=0;mats && k<n;k++){
                    uint32_t mat=read32(mats+4*k);
                    for(unsigned slot=0;mat && read32(mat+116) && slot<4;slot++){
                        uint32_t index=read32(mat+80+8*slot);
                        if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
                    }
                }
            }else facility_wave_stop();
        }
    }
    float yaw=tainted_boat_angles[1][1]*(2*PI/65536),pos[3];
    memcpy(pos,tainted_boat_anchor[1],12);
    pos[0]-=3200*sinf(yaw);pos[2]-=3200*cosf(yaw);
    const float angles[]={tainted_boat_angles[1][0]*(2*PI/65536),yaw+PI,tainted_boat_angles[1][2]*(2*PI/65536)};
    uint32_t unit=tainted_fx_spawn(facility_fx.resource[1],1,0,pos,angles);
    if(log_line)log_line("[TaintedFacility] firing-wave model=%08x spray=%08x source=026/7+028/8 mask=8000 resources=%08x,%08x\n",facility_fx.model,unit,facility_fx.resource[0],facility_fx.resource[1]);
}
static void facility_fx_tick(void){
    if(!s.actor_valid || u8(s.actor+0x1054)!=1){facility_wave_stop();return;}
    if(!facility.fired[1])return;
    float time=facility.elapsed[1]-45;
    if(!facility_fx.emitted && time>=0){facility_fx.emitted=true;if(time<13)facility_fx_begin();}
    uint32_t o=facility_fx.model,r=0;
    if(!o)return;
    if(time>=13){facility_wave_stop();return;}
    /* Position uses the actual half-clock source samples; alpha uses the
     * source integer lookup, so do not interpolate its byte steps. */
    float at=fmaxf(0,time*2);unsigned j=(unsigned)fminf(at,25);
    for(unsigned i=0;i<3;i++){
        float v=tainted_wave_pose[j][i];
        if(j<25)v+=(tainted_wave_pose[j+1][i]-v)*(at-j);
        putf(o+64+4*i,v);
    }
    putf(o+344,tainted_wave_pose[j][4]);
    float roll=tainted_wave_pose[j][3]+(j<25?(tainted_wave_pose[j+1][3]-tainted_wave_pose[j][3])*(at-j):0);
    const float angles[]={tainted_boat_angles[1][0]*(2*PI/65536),(tainted_boat_angles[1][1]+32768)*(2*PI/65536),roll*(2*PI/65536)};
    memcpy((void*)(GB+scratch+464),angles,12);invoke(0x8a7dc4,o,scratch+464,0,0,&r);
}
