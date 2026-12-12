/* Developer-only FU floor geometry, ULUS-10391 SUB 09C39B20/09C3A320.
 * Finite float32 intermediates; projected area in signed-int32 truncation range.
 * Preserve the original unsigned-bit-pattern-to-float comparison, including
 * its +/-1 operations. This is NOT an epsilon/barycentric replacement.
 */
#pragma STDC FP_CONTRACT OFF
struct shen_xz { float a[2], b[2], c[2], p[2]; };
static unsigned shen_bits(float x) { union {float f; unsigned u;} v; v.f=x; return v.u; }
static float shen_uint_float(unsigned u) {
    if (!(u & 0x80000000u)) return (float)(int)u;
    float h=(float)(int)((u>>1)|(u&1u)); return h+h;
}
static float shen_cross(const float *a,const float *b,const float *p) {
    float dz=p[1]-a[1], dx=b[0]-a[0];
    float left=dx*dz;
    float ez=b[1]-a[1], ex=p[0]-a[0];
    float right=ex*ez;
    float lbits=shen_uint_float(shen_bits(left));
    float rbits=shen_uint_float(shen_bits(right));
    float plus=rbits+1.0f, minus=rbits-1.0f;
    if (lbits==plus) left=right;
    if (lbits==minus) left=right;
    return left-right;
}
unsigned shen_xz_area_bits(const struct shen_xz *q) {
    return shen_bits(shen_cross(q->a,q->b,q->c));
}
unsigned shen_xz_class(const struct shen_xz *q) {
    float area=shen_cross(q->a,q->b,q->c);
    if (area==0.0f) return 0;
    float e0=shen_cross(q->a,q->b,q->p);
    if (area<0.0f) {
        if (!(e0<=0.0f)) return 0;
        float e1=shen_cross(q->b,q->c,q->p);
        if (!(e1<=0.0f)) return 0;
        float e2=shen_cross(q->c,q->a,q->p);
        return e2<=0.0f ? 1u:0u;
    }
    if (e0<0.0f) return 0;
    float e1=shen_cross(q->b,q->c,q->p);
    if (e1<0.0f) return 0;
    float e2=shen_cross(q->c,q->a,q->p);
    return e2<0.0f ? 0u:2u;
}
unsigned shen_xz_accept(const struct shen_xz *q) {
    float area=shen_cross(q->a,q->b,q->c);
    unsigned cls=shen_xz_class(q);
    return (int)area>0 ? cls==2u:cls==1u;
}
