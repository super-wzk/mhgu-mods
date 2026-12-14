/* Scoped to the tagged source Sun; ImagePlane otherwise uses BSBlendAlpha.
 * Native 87A8A0 consumes ctx+108/118 and copies them into its draw record.
 * Index 0x1F4 is the package's BSBlendBlendAlpha, not a new GPU state. */
static _Thread_local uint32_t tainted_sun_context;
static void tainted_sun_blend(uint32_t ctx){
    if(ctx!=tainted_sun_context || !ctx)return;
    env_putu(ctx+0x108,0x0f09b1f4u);
    env_putu(ctx+0x118,env_u32(ctx+0x11a4));
    env_putu(ctx+0x10c,(env_u32(ctx+0x10c)&0x1fffu)|0x2000u);
    static bool logged;
    if(!logged && host_log){logged=true;host_log("[TaintedSun] source_blend=BSBlendBlendAlpha native_word=0f09b1f4 native_handle=%08x rgba_state=1 revision=T002-r21\n",env_u32(ctx+0x118));}
}
/* Original25DB9A8: camera azimuth relative to mSunPos, not hunter yaw. */
static void tainted_sun_draw(Cpu *c){
    uint32_t p=c->r[0],ctx=c->r[1];
    uint32_t previous=tainted_sun_context;
    if(env_f32(p+0x4c)==-72014.f && env_private()){
#if defined(TAINTED_ENV_ABLATION) && TAINTED_ENV_ABLATION != 3 && TAINTED_ENV_ABLATION != 8 && TAINTED_ENV_ABLATION != 9
        return;
#endif
        TaintedView v=tainted_view();
        if(v.area<2 && v.camera){
            tainted_sun_context=ctx;
            float x=env_f32(v.camera+0x40),z=env_f32(v.camera+0x48);
            float sx=v.area?0.f:40000.f,sz=v.area?-10000.f:40000.f;
            float a=(atan2f(x-sx,z-sz)-atan2f(x-env_f32(v.camera+0x60),z-env_f32(v.camera+0x68)))/3.1415927410125732f;
            if(a>=1.f)a-=2.f;
            if(a<=-1.f)a+=2.f;
            unsigned w=env_u32(ctx+204)-env_u32(ctx+196),h=env_u32(ctx+208)-env_u32(ctx+200);
            float value[]={4.f*(v.area*2+v.water)+a+1.f,(float)w,(float)h,-72014.f};
            env_put(p+0x40,value,sizeof value);
            static unsigned seen;unsigned bit=1u<<(v.area*2+v.water);
            if(!(seen&bit) && host_log){seen|=bit;host_log("[TaintedSun] area=%u water=%u size=%ux%u angle=%.6f native_plane=1 six_source_colors=1\n",v.area,v.water,w,h,a);}
        }
    }
    original(c,MAIN+0x8b5178);
    tainted_sun_context=previous;
}
