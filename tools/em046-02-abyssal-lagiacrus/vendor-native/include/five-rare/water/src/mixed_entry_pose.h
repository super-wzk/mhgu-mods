/* Undo only L001's established land skeleton binding at the model handoff.
 * GU's ordinary ten-frame blend then starts from the same visible pose. */
#include "mixed_entry_basis.h"
static void mixed_quat_product(float out[4],const float a[4],const float b[4]) {
    float q[4]={a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1],
                a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
                a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3],
                a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};
    memcpy(out,q,sizeof q);
}
static void mixed_entry_convert_pose(float source[37][12],const float land[37][12]) {
    for(unsigned i=0;i<37;i++) {
        const float *p=land[mixed_entry_basis[i].land],*q=mixed_entry_basis[i].before;
        memcpy(source[i],p,48);
        mixed_quat_product(source[i],q,p);
        mixed_quat_product(source[i],source[i],mixed_entry_basis[i].after);
        /* Rotate position by the inverse parent bind correction (XYZW).
         * Source/land walk scales are unit; retain the sampled scale. */
        float v[3]={p[8],p[9],p[10]};
        float t[3]={2*(q[1]*v[2]-q[2]*v[1]),2*(q[2]*v[0]-q[0]*v[2]),2*(q[0]*v[1]-q[1]*v[0])};
        source[i][8]=v[0]+q[3]*t[0]+q[1]*t[2]-q[2]*t[1];
        source[i][9]=v[1]+q[3]*t[1]+q[2]*t[0]-q[0]*t[2];
        source[i][10]=v[2]+q[3]*t[2]+q[0]*t[1]-q[1]*t[0];
    }
}
