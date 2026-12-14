/* JP231B38C and2325E00: model controllers, measured with original PPC.
 * Rendering/ownership stays with GU uModel. No actor animation is modified. */
typedef struct {
    unsigned selector,alpha_phase,scale_phase,spin;
    float age,timer,scale[3],alpha;
    uint32_t angles[3];
} WaterSnsModelRule;
static void water_sns_model_rule_begin(WaterSnsModelRule *s,unsigned selector,unsigned random,
                                      unsigned pitch,unsigned yaw,unsigned spin) {
    *s=(WaterSnsModelRule){.selector=selector,.age=selector==10?0:(float)(random&3),
        .timer=selector==10?6:5,.scale={.4f,.4f,1},.spin=spin,.angles={pitch,yaw,0}};
    if(selector==10) {
        s->angles[0]=0; /* JP23263C4 writes (0, random yaw, 0), independent of hunter pitch. */
        s->angles[1]=random;
        for(unsigned i=0;i<3;i++)s->scale[i]=.02f;
    }
}
static bool water_sns_model_rule_step(WaterSnsModelRule *s,float dt) {
    if(s->selector==10) {
        s->timer-=dt;if(s->timer<0)return false;
        s->age+=dt;
        float t=s->age<=3?s->age/3:(s->age-3)/3;
        for(unsigned i=0;i<3;i++) {
            float middle=i==1?.3f:.6f,last=i==1?2.5f:3.5f;
            s->scale[i]=s->age<=3?.02f+(middle-.02f)*t:middle+(last-middle)*t;
        }
        s->alpha=(float)water_sns_model10_alpha[(unsigned)s->age]/255;
        s->angles[1]+=8192;
        return true;
    }
    if(s->alpha_phase==2)return false;
    if(!s->alpha_phase) {
        if(s->age>0)s->age-=dt;
        else {s->age=0;s->alpha_phase=1;}
    } else {
        s->age+=dt;unsigned end=s->selector==11?18:20;
        unsigned frame=(unsigned)s->age;
        s->alpha=(float)(s->selector==11?water_sns_model11_alpha[frame<end?frame:end]:
                         water_sns_model0_alpha[frame<end?frame:end])/255;
        if(s->age>=end)s->alpha_phase++;
    }
    s->timer-=dt;
    if(s->scale_phase<2) {
        s->scale[0]+=(s->scale_phase?-.01f:.12f)*dt;s->scale[1]=s->scale[0];
        if(s->timer<0) {if(!s->scale_phase)s->timer=14;s->scale_phase++;}
    }
    return true;
}
