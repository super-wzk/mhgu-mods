/* JP231B38C and2325E00: model controllers, measured with original PPC.
 * Rendering/ownership stays with GU uModel. No actor animation is modified. */
typedef struct {
    unsigned selector,alpha_phase,scale_phase,spin;
    float age,timer,scale[3],alpha;
    uint32_t angles[3];
} WaterLanceModelRule;
static void water_lance_model_rule_begin(WaterLanceModelRule *s,unsigned selector,unsigned random,
                                      unsigned pitch,unsigned yaw,unsigned spin) {
    *s=(WaterLanceModelRule){.selector=selector,.age=(float)(random&3),
        .timer=5,.scale={.4f,.4f,1},.spin=spin,.angles={pitch,yaw,0}};

}
static bool water_lance_model_rule_step(WaterLanceModelRule *s,float dt) {
    if(s->alpha_phase==2)return false;
    if(!s->alpha_phase) {
        if(s->age>0)s->age-=dt;
        else {s->age=0;s->alpha_phase=1;}
    } else {
        s->age+=dt;unsigned end=s->selector==4?28:s->selector==6?18:20;
        unsigned frame=(unsigned)s->age;
        const unsigned char *curve=s->selector==4?water_lance_model4_alpha:s->selector==6?water_lance_model6_alpha:water_lance_model0_alpha;
        s->alpha=(float)curve[frame<end?frame:end]/255;
        if(s->age>=end)s->alpha_phase++;
    }
    s->timer-=dt;
    if(s->scale_phase<2) {
        s->scale[0]+=(s->scale_phase?-.01f:.12f)*dt;s->scale[1]=s->scale[0];
        if(s->timer<0) {if(!s->scale_phase)s->timer=14;s->scale_phase++;}
    }
    return true;
}
