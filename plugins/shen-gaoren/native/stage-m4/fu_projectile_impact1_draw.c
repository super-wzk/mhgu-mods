/* FU09C75DC4: common mesh78,4x4 atlas, camera-facing rotationZ. */
#include "fu_projectile_draw.c"
void shen_impact1_draw_parameters(const void*child,ShenProjectileDraw*out){
    pd_zero(out,sizeof(*out));if(!child)return;
    out->supported=1;out->mesh=78;out->rotation=3;out->billboard=1;out->draw_mode=2;
    volatile float alpha=255.f*PD_AT(float,child,0x24);
    out->color=(((unsigned)alpha&255u)<<24)|0xffffffu;
    for(unsigned j=0;j<3;j++)out->scale[j]=PD_AT(float,child,0x28)*PD_AT(float,child,4*j);
    out->angles[2]=pd_angle(PD_AT(unsigned short,child,0x36));
    int frame=PD_AT(short,child,0x30);out->uv[0]=(float)(frame&3)*.25f;out->uv[1]=(float)(frame>>2)*.25f;
}
