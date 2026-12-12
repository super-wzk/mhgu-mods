/* Local-pose adaptation for explicit idle after the suppressed scheduling
 * bridge. FU low idle09D1B2C4..318 explicitly requests1001/1201/1401
 * with blend10. 09AC5680 halves it; 08863E70 installs count=5+1.
 * 0886381C..D0 samples the new
 * pose at a held cursor, mixes with eased weight, then advances on the last
 * blend update. No seconds, world/root interpolation or GU blend flags.
 * Low-idle exits to FU4/5/6 use the original target table's blend6,
 * halved by09AC5328 to3 and installed as four updates by08863E70.
 * Capture the old clip at its current source cursor BEFORE GU replaces its
 * cache. FU08863F18..3C samples that cursor into the previous-pose buffer;
 * an interrupted mix instead retains the displayed mixed pose (3F48..6C).
 * GU still consumes one converted local-pose layer; FU root/layer parity is
 * not asserted by this local transition adapter.
 */
typedef struct {
    unsigned owner,starts,previous_fu,remaining,total,transitions,samples,count;
    float from[64][12];
    float displayed[64][12];
    unsigned captured_starts,captures,resamples,interrupted,source_fu,source_valid;
    FuPoseClock source_clock;
    float source_ratio,captured_tick;
} ShenIdleBlend;
ShenIdleBlend shen_idle_blend;
static unsigned shen_idle_resampling;
static float idle_sqrt(float v){float r;__asm__("vsqrt.f32 %0,%1":"=t"(r):"t"(v));return r;}
static void idle_normalize(float *v,unsigned count) {
    float n=0;for(unsigned k=0;k<count;k++)n+=v[k]*v[k];n=idle_sqrt(n);
    if(n>0)for(unsigned k=0;k<count;k++)v[k]/=n;
}
static void idle_cross(const float *a,const float *b,float *v) {
    v[0]=a[1]*b[2]-a[2]*b[1];v[1]=a[2]*b[0]-a[0]*b[2];v[2]=a[0]*b[1]-a[1]*b[0];
}
static void idle_axes(const float *q,float *x,float *y) {
    x[0]=1-2*(q[1]*q[1]+q[2]*q[2]);x[1]=2*(q[0]*q[1]+q[2]*q[3]);x[2]=2*(q[0]*q[2]-q[1]*q[3]);
    y[0]=2*(q[0]*q[1]-q[2]*q[3]);y[1]=1-2*(q[0]*q[0]+q[2]*q[2]);y[2]=2*(q[1]*q[2]+q[0]*q[3]);
}
static void idle_quaternion(const float *x,const float *y,const float *z,float *q) {
    float t=x[0]+y[1]+z[2],v;
    if(t>0){v=2*idle_sqrt(t+1);q[3]=v*.25f;q[0]=(y[2]-z[1])/v;q[1]=(z[0]-x[2])/v;q[2]=(x[1]-y[0])/v;}
    else if(x[0]>y[1] && x[0]>z[2]){v=2*idle_sqrt(1+x[0]-y[1]-z[2]);q[0]=v*.25f;q[3]=(y[2]-z[1])/v;q[1]=(y[0]+x[1])/v;q[2]=(z[0]+x[2])/v;}
    else if(y[1]>z[2]){v=2*idle_sqrt(1+y[1]-x[0]-z[2]);q[1]=v*.25f;q[3]=(z[0]-x[2])/v;q[0]=(y[0]+x[1])/v;q[2]=(z[1]+y[2])/v;}
    else{v=2*idle_sqrt(1+z[2]-x[0]-y[1]);q[2]=v*.25f;q[3]=(x[1]-y[0])/v;q[0]=(z[0]+x[2])/v;q[1]=(z[1]+y[2])/v;}
    idle_normalize(q,4);
}
static void shen_idle_blend_prepare(void *obj,unsigned starts,unsigned fu,unsigned bridge,unsigned have_pose) {
    ShenIdleBlend *s=&shen_idle_blend;
    if(!have_pose || s->owner!=(unsigned)obj) {
        s->owner=(unsigned)obj;s->starts=starts;s->previous_fu=fu;
        s->remaining=s->total=s->transitions=s->samples=s->count=0;return;
    }
    if(bridge || starts==s->starts)return;
    s->starts=starts;s->remaining=0;
    unsigned count=POSE_FIELD(unsigned,obj,0x490);
    unsigned duration=fu==1 && s->previous_fu!=1 ? 10u/2u+1u :
        s->previous_fu==1 && (fu==4 || fu==5 || fu==6) ? 6u/2u+1u : 0u;
    if(duration && count && count<=64) {
        unsigned char *bones=(unsigned char *)POSE_FIELD(unsigned,obj,0x494);
        if(bones) {
            s->count=count;s->remaining=s->total=duration;s->transitions++;
            if(s->captured_starts!=starts)
                for(unsigned j=0;j<count;j++)for(unsigned k=0;k<12;k++)s->from[j][k]=POSE_FIELD(float,bones+j*0xa0,0x60+4*k);
        }
    }
    s->previous_fu=fu;
}
static void shen_idle_blend_apply(void *obj) {
    ShenIdleBlend *s=&shen_idle_blend;
    if(shen_idle_resampling || s->owner!=(unsigned)obj || !s->remaining)return;
    if(s->count!=POSE_FIELD(unsigned,obj,0x490)){s->remaining=0;return;}
    float w=(float)(s->total-s->remaining+1u)/(float)s->total;
    w=3*w*w-2*w*w*w;
    if(s->remaining>1) {
        unsigned char *bones=(unsigned char *)POSE_FIELD(unsigned,obj,0x494);
        for(unsigned j=0;j<s->count;j++) {
            float *to=(float *)(bones+j*0xa0+0x60),*from=s->from[j];
            float ax[3],ay[3],bx[3],by[3],x[3],y[3],z[3];
            idle_axes(from,ax,ay);idle_axes(to,bx,by);
            for(unsigned k=0;k<3;k++){x[k]=ax[k]*(1-w)+bx[k]*w;y[k]=ay[k]*(1-w)+by[k]*w;}
            idle_normalize(x,3);idle_normalize(y,3);idle_cross(x,y,z);idle_normalize(z,3);idle_cross(z,x,y);
            idle_quaternion(x,y,z,to);
            for(unsigned k=4;k<12;k++)to[k]=from[k]*(1-w)+to[k]*w;
        }
    }
    s->remaining--;s->samples++;
}
