/* FU09C837E4 and09C84AC8: mesh35, no angle, camera-facing, alpha curve. */
#include "fu_projectile_draw.c"
void shen_impact11_draw_parameters(const void*child,ShenProjectileDraw*out){
    pd_zero(out,sizeof(*out));if(!child)return;
    out->supported=1;out->mesh=35;out->rotation=3;out->billboard=1;out->draw_mode=1;
    volatile float alpha=255.f*PD_AT(float,child,0x30);
    out->color=(((unsigned)alpha&255u)<<24)|0x111111u;
    for(unsigned j=0;j<3;j++)out->scale[j]=PD_AT(float,child,0x3c)*PD_AT(float,child,0x10+4*j);
}
