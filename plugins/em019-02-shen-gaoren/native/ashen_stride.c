/* Private Lao slots, using GU's own per-update movement and joint evaluation.
 * Time is measured in actor ticks at 60 Hz. Root gain is dimensionless. */
static int ash_locomotion(unsigned a) {
    if(ash_film.owner!=a || ash_film.stage!=ASH_DONE || ash.phase!=MARCH ||
       !ash_active(a) || FIELD(int,AW(a,5160),0x370)<=0)return 0;
    unsigned act=FIELD(u16,a,29664),clip=FIELD(u16,a,1204);
    return (act==0x102 && clip==3) || (act==2 && clip==2);
}
static void ash_rate(unsigned a,float speed) {
    union {float f;unsigned bits;} arg={.f=speed};
    ash_walk_rate(a,arg.bits);
}
static void ash_speed(unsigned a,unsigned enable) {
    unsigned s=AW(a,5160);
    if(!enable) {
        if(ash.rate>1.f && s && AF(s,920)==ash.rate)ash_rate(a,1.f);
        ash.ramp=ash.rate=ash.stride=0.f;
        return;
    }
    /* Ease in after a stop, ease out over the last two seconds of anger.
     * Native hits and non-walk actions always reclaim their own rate. */
    float dt=AF(a,28);
    if(dt>0.f)ash.ramp+=dt;
    if(ash.ramp>120.f)ash.ramp=120.f;
    float t=(ash.remaining<ash.ramp?ash.remaining:ash.ramp)/120.f;
    float k=t*t*(3.f-2.f*t);
    ash.rate=1.f+.8f*k;
    ash.stride=(1.f+2.f*k)/ash.rate;
    if(AF(s,920)!=ash.rate)ash_rate(a,ash.rate);
}

/* 71AD0 calls slot CC before extracting the root. 71E38..71E5C
 * scales the delta from that same update and restores the factor to one.
 * No world-coordinate writes, second motion evaluation or synthetic steps. */
static unsigned ash_orient(unsigned a) {
    unsigned caller=(unsigned)__builtin_return_address(0);
    unsigned r=AG(AshCall,0xca128)(a);
    if(caller==main_base+0x71ad4 && ash.stride>1.f && ash_locomotion(a)
       && AF(a,5032)==1.f && AF(AW(a,5160),920)==ash.rate) {
        AF(a,5032)=ash.stride;
        ash.applied=ash.stride;
    }
    return r;
}

/* Local rotations live at +60, local offsets at +80 in each A0-byte
 * joint. Work in model space so native yaw, map height and size stay GU's. */
typedef struct {float x,y,z;} AshVec;
typedef struct {AshVec v;float w;} AshQuat;
static inline AshVec add3(AshVec a,AshVec b){return (AshVec){a.x+b.x,a.y+b.y,a.z+b.z};}
static inline AshVec sub3(AshVec a,AshVec b){return (AshVec){a.x-b.x,a.y-b.y,a.z-b.z};}
static inline AshVec mul3(AshVec a,float f){return (AshVec){a.x*f,a.y*f,a.z*f};}
static inline float dot3(AshVec a,AshVec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline AshVec cross3(AshVec a,AshVec b){
    return (AshVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static inline float ash_sqrt(float v) {
    float r;__asm__("vsqrt.f32 %0,%1":"=t"(r):"t"(v));return r;
}
static inline AshQuat ash_inv(AshQuat a){return (AshQuat){mul3(a.v,-1.f),a.w};}
static inline AshQuat ash_unit(AshQuat q) {
    float d=dot3(q.v,q.v)+q.w*q.w;
    if(d<=0.f)return (AshQuat){{0,0,0},1};
    float f=1.f/ash_sqrt(d);
    return (AshQuat){mul3(q.v,f),q.w*f};
}
static inline AshQuat ash_mul(AshQuat a,AshQuat b){
    return (AshQuat){add3(add3(mul3(b.v,a.w),mul3(a.v,b.w)),cross3(a.v,b.v)),a.w*b.w-dot3(a.v,b.v)};
}
static inline AshVec ash_rotate(AshQuat q,AshVec v){
    AshVec h=mul3(cross3(q.v,v),2.f);
    return add3(v,add3(mul3(h,q.w),cross3(q.v,h)));
}
static inline AshVec ash_link(AshVec base,AshVec tip,float len){
    AshVec d=sub3(tip,base);
    float sq=dot3(d,d);
    return sq>0.f?add3(base,mul3(d,len/ash_sqrt(sq))):tip;
}
#define ASH_Q(j) FIELD(AshQuat,bones,0xa0*(j)+0x60)
#define ASH_T(j) FIELD(AshVec,bones,0xa0*(j)+0x80)
/* Extend longitudinal travel about the common clip 2/3 reference ankle.
 * FABRIK keeps native link lengths and the lifted/grounded height. At the
 * reach boundary reduce only the extra swing, never stretch the skeleton. */
static void ash_leg(unsigned bones,unsigned hip,unsigned count,float neutral,float gain) {
    AshVec p[4],dir[3];AshQuat rot[4];float len[3],reach=0.f;
    unsigned parent=AB(bones,hip*0xa0+0x91);
    AshVec pivot=ASH_T(hip);
    AshQuat basis={{0,0,0},1};
    while(parent!=255) {
        AshQuat q=ASH_Q(parent);
        pivot=add3(ASH_T(parent),ash_rotate(q,pivot));
        basis=ash_mul(q,basis);
        parent=AB(bones,parent*0xa0+0x91);
    }
    p[0]=pivot;
    AshQuat q=basis;
    for(unsigned i=0;i<=count;i++){
        rot[i]=q=ash_unit(ash_mul(q,ASH_Q(hip+i)));
        if(i==count)break;
        dir[i]=ash_rotate(q,ASH_T(hip+i+1));
        len[i]=ash_sqrt(dot3(dir[i],dir[i]));
        reach+=len[i];p[i+1]=add3(p[i],dir[i]);
    }
    AshVec goal=p[count],span=sub3(goal,pivot);
    float room=reach*reach-span.x*span.x-span.y*span.y;
    if(room<=0.f)return;
    float limit=ash_sqrt(room);
    float dz=span.z+(goal.z-neutral)*gain;
    goal.z=pivot.z+(dz>limit?limit:dz< -limit?-limit:dz);
    for(unsigned pass=0;pass<6;pass++){
        p[count]=goal;
        for(unsigned j=count;j>0;j--)p[j-1]=ash_link(p[j],p[j-1],len[j-1]);
        p[0]=pivot;
        for(unsigned j=0;j<count;j++)p[j+1]=ash_link(p[j],p[j+1],len[j]);
        AshVec error=sub3(p[count],goal);
        if(dot3(error,error)<.01f)break;
    }
    /* Shortest rotation for each link. Preserve absolute paw orientation. */
    for(unsigned i=0;i<count;i++) {
        AshVec end=sub3(p[i+1],p[i]);
        AshQuat delta=ash_unit((AshQuat){cross3(dir[i],end),len[i]*len[i]+dot3(dir[i],end)});
        AshQuat next=ash_mul(delta,rot[i]);
        ASH_Q(hip+i)=ash_unit(ash_mul(ash_inv(basis),next));
        basis=next;
    }
    ASH_Q(hip+count)=ash_unit(ash_mul(ash_inv(basis),rot[count]));
}
/* A8138 ends by dispatching slot 50. Keep the native local pose intact for
 * subsequent blending; only the world matrices consume the longer stride. */
static unsigned ash_world(unsigned a) {
    unsigned bones=AW(a,0x494);
    if(!(ash.applied>1.f) || !ash_locomotion(a) || AW(a,0x490)!=51 || !bones)
        return AG(AshCall,0x94e250)(a);
    static const u8 joints[]={6,7,8,13,14,15,34,35,36,37,40,41,42,43};
    AshQuat saved[sizeof(joints)];
    for(unsigned i=0;i<sizeof(joints);i++)saved[i]=ASH_Q(joints[i]);
    float gain=ash.applied-1.f;
    ash_leg(bones,6,2,461.f,gain);
    ash_leg(bones,13,2,461.f,gain);
    ash_leg(bones,34,3,-682.f,gain);
    ash_leg(bones,40,3,-682.f,gain);
    unsigned r=AG(AshCall,0x94e250)(a);
    for(unsigned i=0;i<sizeof(joints);i++)ASH_Q(joints[i])=saved[i];
    return r;
}
#undef ASH_Q
#undef ASH_T
