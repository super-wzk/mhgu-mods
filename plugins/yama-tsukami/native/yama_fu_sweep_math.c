/* FU sweep VFPU arithmetic, matching OrientationVfpu + SweepVfpu.
 * This is the existing host-float oracle contract, NOT PSP LUT equivalence.
 * No memory/branch emulation. Caller initializes ps=pt=0xe4, pd=fault=0,
 * cc/v=0, and supplies only mathematical VFPU instructions.
 * ys_vector returns 1 on success, 0 on sticky fault; unknown instructions
 * fault without consuming prefixes. Load/store and branch belong to caller.
 * Build without fast-math, with -ffp-contract=off. Volatile rounding barriers
 * additionally prohibit fusion of the individual float32 operations.
 */
#include <stdint.h>

#ifndef YAMA_SWEEP_VM_MATH_DEFINED
#define YAMA_SWEEP_VM_MATH_DEFINED
typedef struct YamaSweepVM {
    float v[128];
    uint32_t ps, pt, pd;
    uint32_t cc[8];
    uint32_t fault;
} YamaSweepVM;
#endif

/* These fault codes are confined to this math component. */
enum { YS_MATH_OPCODE=1, YS_MATH_FORM=2, YS_MATH_ASIN_DOMAIN=3 };

static uint32_t ysm_bits(float x) { union { float f; uint32_t u; } q; q.f=x; return q.u; }
static float ysm_float(uint32_t x) { union { float f; uint32_t u; } q; q.u=x; return q.f; }
static float ysm_add(float a,float b) { volatile float x=a+b; return x; }
static float ysm_sub(float a,float b) { volatile float x=a-b; return x; }
static float ysm_mul(float a,float b) { volatile float x=a*b; return x; }
static float ysm_div(float a,float b) { volatile float x=a/b; return x; }
static float ysm_abs(float a) { return ysm_float(ysm_bits(a)&0x7fffffffU); }
static float ysm_neg(float a) { return ysm_float(ysm_bits(a)^0x80000000U); }
static float ysm_sqrt(float x) {
#if defined(__arm__)
    float y; __asm__("vsqrt.f32 %0, %1" : "=t"(y) : "t"(x)); return y;
#else
    return __builtin_sqrtf(x);
#endif
}
static double ysm_sqrt64(double x) {
#if defined(__arm__)
    double y; __asm__("vsqrt.f64 %P0, %P1" : "=w"(y) : "w"(x)); return y;
#else
    return __builtin_sqrt(x);
#endif
}

/* asin(x)*2/pi, as in the Python oracle's double asin followed by float32.
 * Range reduction gives |z|<=1/2. Sum terms k=0..31 of asin(z):
 * c[k+1]/c[k]=(2k+1)^2/((2k+2)(2k+3)). The analytic omitted tail is
 * < (1/2)^65/(1-1/4) < 3.62e-20 radians (roundoff is separate).
 * No libm dependency on ARM; f64 is intentional only inside this operation.
 * Accuracy is checked against the oracle; not a claim of correctly rounded
 * libm equivalence for every binary32 input or PSP hardware equivalence.
 */
static float ysm_asin(float x) {
    double a=(double)ysm_abs(x), z, term, sum, zz;
    int reduced=a>0.5;
    z=reduced?ysm_sqrt64((1.0-a)*0.5):a;
    term=sum=z; zz=z*z;
    for(int k=1;k<32;k++) {
        double j=(double)(2*k-1);
        term=term*zz;
        term=term*(j*j/((double)(2*k)*(double)(2*k+1)));
        sum=sum+term;
    }
    if(reduced)sum=1.57079632679489661923-2.0*sum;
    if(ysm_bits(x)>>31)sum=-sum;
    /* Keep Python's *2 then /pi order, rather than multiply rounded 2/pi. */
    return (float)((sum*2.0)/3.14159265358979323846);
}

static unsigned ysm_index(unsigned r,unsigned n,unsigned i) {
    if(n==1)return r;
    unsigned base=r&28, col=r&3;
    unsigned start=n==3?((r>>6)&1):((r>>5)&2);
    return r&32?base+((start+i)&3)+col*32:base+col+((start+i)&3)*32;
}
static void ysm_prefix(const float in[4],float out[4],uint32_t p,unsigned n) {
    static const float c[8]={0.0f,1.0f,2.0f,0.5f,3.0f,1.0f/3.0f,0.25f,1.0f/6.0f};
    for(unsigned i=0;i<n;i++) {
        unsigned lane=(p>>(2*i))&3, ab=(p>>(8+i))&1;
        float x=(p&(1U<<(12+i)))?c[lane+ab*4]:in[lane];
        if(ab && !(p&(1U<<(12+i))))x=ysm_abs(x);
        if(p&(1U<<(16+i)))x=ysm_neg(x);
        out[i]=x;
    }
}
static void ysm_read(YamaSweepVM *v,unsigned r,unsigned n,uint32_t p,float out[4]) {
    float a[4]={0,0,0,0};
    for(unsigned i=0;i<n;i++)a[i]=v->v[ysm_index(r,n,i)];
    ysm_prefix(a,out,p,n);
}
static void ysm_write(YamaSweepVM *v,unsigned r,unsigned n,const float x[4]) {
    for(unsigned i=0;i<n;i++) {
        if(v->pd&(1U<<(8+i)))continue;
        unsigned sat=(v->pd>>(2*i))&3;
        float a=x[i];
        if(sat==1 || sat==3) {
            float lo=sat==1?0.0f:-1.0f;
            if(a<lo)a=lo;
            if(a>1.0f)a=1.0f;
        }
        v->v[ysm_index(r,n,i)]=a;
    }
}
static void ysm_consume(YamaSweepVM *v) { v->ps=v->pt=0xe4; v->pd=0; }
static int ysm_fail(YamaSweepVM *v,uint32_t reason) { v->fault=reason; return 0; }
static float ysm_half(uint32_t h) {
    uint32_t sign=(h&0x8000U)<<16, e=(h>>10)&31, f=h&1023;
    if(e==31)return ysm_float(sign|0x7f800000U|(f?0x400000U:0));
    if(!e) {
        if(!f)return ysm_float(sign);
        e=113;
        while(!(f&1024)) { f<<=1; --e; }
        return ysm_float(sign|(e<<23)|((f&1023)<<13));
    }
    return ysm_float(sign|((e+112)<<23)|(f<<13));
}
static uint32_t ysm_compare(float a,float b,unsigned cond) {
    uint32_t aa=ysm_bits(a)&0x7fffffffU;
    switch(cond) {
    case 0:return 0; case 1:return a==b; case 2:return a<b; case 3:return a<=b;
    case 4:return 1; case 5:return a!=b; case 6:return a>=b; case 7:return a>b;
    case 8:return a==0; case 9:return aa>0x7f800000U;
    case 10:return aa==0x7f800000U; case 11:return aa>=0x7f800000U;
    case 12:return a!=0; case 13:return aa<=0x7f800000U;
    case 14:return aa!=0x7f800000U; default:return aa<0x7f800000U;
    }
}

int ys_vector(YamaSweepVM *v,uint32_t op) {
    if(v->fault)return 0;
    unsigned d=op&127,s=(op>>8)&127,t=(op>>16)&127;
    unsigned n=1+((op>>7)&1)+2*((op>>15)&1), wn=n;
    uint32_t tag=op&0xffff0000U, mode=op&0xff800000U;
    float a[4]={0},b[4]={0},x[4]={0};
    if((op>>24)>=0xdc && (op>>24)<=0xde) {
        if((op>>24)==0xdc)v->ps=op&0xfffff;
        else if((op>>24)==0xdd)v->pt=op&0xfffff;
        else v->pd=op&0xfffff;
        return 1;
    }
    if(mode==0xdf800000U) {
        if(v->pd)return ysm_fail(v,YS_MATH_FORM);
        v->v[t]=ysm_half(op&65535); ysm_consume(v); return 1;
    }
    if(tag==0xd0060000U || tag==0xd0070000U) {
        for(unsigned i=0;i<n;i++)x[i]=tag==0xd0060000U?0.0f:1.0f;
    } else if((op&0xffe00000U)==0xd0600000U) {
        unsigned c=(op>>16)&31;
        if(c<7 || c>9)return ysm_fail(v,YS_MATH_FORM);
        static const float pi[3]={0.78539816339744830962f,1.57079632679489661923f,3.14159265358979323846f};
        for(unsigned i=0;i<n;i++)x[i]=pi[c-7];
    } else if(mode==0x6c000000U) {
        ysm_read(v,s,n,v->ps,a); ysm_read(v,t,n,v->pt,b);
        unsigned any=0,all=1;
        for(unsigned i=0;i<n;i++) { v->cc[i]=ysm_compare(a[i],b[i],op&15); any|=v->cc[i]; all&=v->cc[i]; }
        v->cc[4]=any; v->cc[5]=all; ysm_consume(v); return 1;
    } else if((op&0xffe00000U)==0xd2800000U) {
        /* vi2f: outside the Python shim; pinned PPSSPP 77106069bf68,
         * InterpreterVFPU.cpp Int_Vi2f. S prefix acts on float bits BEFORE
         * interpreting them as int32. Convert, then scale, then D prefix. */
        ysm_read(v,s,n,v->ps,a);
        float mult=ysm_float((127U-((op>>16)&31))<<23);
        for(unsigned i=0;i<n;i++) {
            union { uint32_t u; int32_t i; } q; q.u=ysm_bits(a[i]);
            volatile float converted=(float)q.i;
            x[i]=ysm_mul(converted,mult);
        }
    } else if((op&0xfff00000U)==0xd2a00000U) {
        ysm_read(v,s,n,v->ps,a); ysm_read(v,d,n,v->pt,b);
        unsigned imm=(op>>16)&7,tf=(op>>19)&1;
        for(unsigned i=0;i<n;i++)x[i]=v->cc[imm==6?i:imm]==!tf?a[i]:b[i];
    } else if(tag==0xd04a0000U || tag==0xd0440000U) {
        float zero[4]={0,0,0,0};
        ysm_read(v,s,n,tag==0xd0440000U?v->ps|0xf0000:v->ps,a);
        ysm_prefix(zero,b,(v->pt&~255U)|(tag==0xd0440000U?0xf055:0xf000),n);
        for(unsigned i=0;i<n;i++) {
            if(tag==0xd0440000U)x[i]=ysm_add(a[i],b[i]);
            else { uint32_t q=ysm_bits(ysm_sub(a[i],b[i])); x[i]=!(q&0x7f800000U)?0.0f:(q>>31?-1.0f:1.0f); }
        }
    } else if(tag==0xd0000000U || tag==0xd0010000U || tag==0xd0020000U ||
              tag==0xd0100000U || tag==0xd0110000U || tag==0xd0160000U || tag==0xd0170000U) {
        if(n!=1 && tag>=0xd0100000U)return ysm_fail(v,YS_MATH_FORM);
        ysm_read(v,s,n,v->ps,a);
        if(tag==0xd0170000U && ysm_abs(a[0])>1.0f)return ysm_fail(v,YS_MATH_ASIN_DOMAIN);
        for(unsigned i=0;i<n;i++) {
            if(tag==0xd0000000U)x[i]=a[i];
            else if(tag==0xd0010000U)x[i]=ysm_abs(a[i]);
            else if(tag==0xd0020000U)x[i]=ysm_neg(a[i]);
            else if(tag==0xd0100000U)x[i]=ysm_div(1.0f,a[i]);
            else if(tag==0xd0110000U)x[i]=ysm_div(1.0f,ysm_sqrt(a[i]));
            else if(tag==0xd0160000U)x[i]=ysm_sqrt(a[i]);
            else x[i]=ysm_asin(a[i]);
        }
    } else if(mode==0x60000000U || mode==0x60800000U || mode==0x64000000U ||
              mode==0x64800000U || mode==0x65000000U) {
        ysm_read(v,s,n,v->ps,a); ysm_read(v,t,mode==0x65000000U?1:n,v->pt,b);
        if(mode==0x64800000U) {
            wn=1; x[0]=0.0f;
            for(unsigned i=0;i<n;i++)x[0]=ysm_add(x[0],ysm_mul(a[i],b[i]));
        } else for(unsigned i=0;i<n;i++) {
            if(mode==0x60000000U)x[i]=ysm_add(a[i],b[i]);
            else if(mode==0x60800000U)x[i]=ysm_sub(a[i],b[i]);
            else x[i]=ysm_mul(a[i],b[mode==0x65000000U?0:i]);
        }
    } else if(mode==0xf2800000U) {
        if(n!=3 || v->ps!=0xe4 || v->pt!=0xe4 || v->pd)return ysm_fail(v,YS_MATH_FORM);
        ysm_read(v,s,3,v->ps,a); ysm_read(v,t,3,v->pt,b);
        for(unsigned i=0;i<3;i++)x[i]=ysm_sub(ysm_mul(a[(i+1)%3],b[(i+2)%3]),ysm_mul(a[(i+2)%3],b[(i+1)%3]));
    } else return ysm_fail(v,YS_MATH_OPCODE);
    ysm_write(v,d,wn,x); ysm_consume(v); return 1;
}
