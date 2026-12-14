/* Private fog identity survives a water->land switch, when mStart must
 * contain the source distance rather than the admission marker. */
static uint32_t tainted_fog_object;
static void water_fog_update(Cpu *c){
    uint32_t p=c->r[0];bool active=env_private();
    bool ours=active && (p==tainted_fog_object || env_f32(p+0x188)==-72033.f);
    TaintedView view={.area=UINT32_MAX};
    if(ours){
        tainted_fog_object=p;view=tainted_view();
#if defined(TAINTED_ENV_ABLATION) && TAINTED_ENV_ABLATION != 2 && TAINTED_ENV_ABLATION != 4 && TAINTED_ENV_ABLATION != 8 && TAINTED_ENV_ABLATION != 9
        /* Submit a finite, zero-density linear fog through the native update.
         * Skipping update would leave the previous frame/area's fog bound. */
        env_putu(p+0x180,1);env_putf(p+0x188,0.f);
        env_putf(p+0x18c,750000.f);env_putf(p+0x194,0.f);
        original(c,MAIN+0x8eded4);env_putf(p+0x5c,0.f);
        return;
#endif
        if(view.area<2){
            const float *v=tainted_fog[view.area][view.water];
            bool exponential=(unsigned)v[0]==2;
            /* GU 8EE170 selects FDistanceFogLinear only for type 1.
             * Type 0 selects the base FDistanceFog slot. */
            env_putu(p+0x180,exponential?4:1);env_put(p+0x1a0,v+4,12);
            env_putf(p+0x194,v[3]);env_putf(p+0x188,exponential?-72033.f:v[1]);
            env_putf(p+0x18c,exponential?640000.f:v[2]);env_putf(p+0x190,20.f);
        }
    }else if(!active)tainted_fog_object=0;
    original(c,MAIN+0x8eded4);
    if(ours && view.area<2){
        const float *v=tainted_fog[view.area][view.water];env_putf(p+0x5c,v[3]);
        static unsigned seen;unsigned bit=1u<<(view.area*2+view.water);
        if(host_log && !(seen&bit)){
            seen|=bit;
            host_log("[TaintedVisual] fog area=%u water=%u source_type=%u target_type=%u source_density=%.6f rgb=(%.6f,%.6f,%.6f) depth_lut=%u\n",
                view.area,view.water,(unsigned)v[0],env_u32(p+0x180),v[3],v[4],v[5],v[6],(unsigned)v[0]==2?128:0);
        }
    }
}
