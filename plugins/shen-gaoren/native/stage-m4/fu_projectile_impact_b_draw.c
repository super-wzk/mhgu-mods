/* Source type4/9 camera-facing particles. Matrix helper shared, no host effect. */
#include "fu_projectile_draw.c"
typedef struct {unsigned kind;float scale;} ShenImpactBDrawInput;
void shen_impact_b_draw_parameters(const void*child,const ShenImpactBDrawInput*in,ShenProjectileDraw*out){
    unsigned kind=in->kind;
    pd_zero(out,sizeof(*out));if(!child || (kind!=4 && kind!=9))return;
    out->supported=1;out->rotation=3;out->billboard=1;
    out->mesh=kind==4?74:PD_AT(unsigned short,child,4)?81:59;
    out->draw_mode=kind==4?1:2;
    volatile float alpha=255.f*PD_AT(float,child,0x30);
    out->color=(((unsigned)alpha&255u)<<24)|(kind==4?0x111111u:0xffffffu);
    volatile float scalar=kind==4?PD_AT(float,child,0x3c):5.f*in->scale;
    for(unsigned j=0;j<3;j++)out->scale[j]=scalar*PD_AT(float,child,0x10+4*j);
    out->angles[2]=pd_angle(PD_AT(unsigned short,child,0x3a));
}
