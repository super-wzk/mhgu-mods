/* FU09CA3A38 type27: source bank1 mesh2, camera-facing rotationZ,
 * direct RGBA, no UV scroll, depth writes disabled. GU transport is external.
 */
#include "fu_projectile_draw.c"
void shen_trail27_draw_parameters(const void *child,ShenProjectileDraw *out) {
    pd_zero(out,sizeof(*out));if(!child)return;
    out->supported=1;out->mesh=2;out->rotation=3;out->billboard=1;
    out->draw_mode=2;out->color=PD_AT(unsigned,child,0x20);
    for(unsigned j=0;j<3;j++) {
        out->scale[j]=PD_AT(float,child,0x40+4*j)*PD_AT(float,child,0x14);
        out->angles[j]=pd_angle(PD_AT(unsigned short,child,4+2*j));
    }
}
