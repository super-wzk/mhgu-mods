/* Observe the active native fog draw once; r72 prepares source fog upstream.
 * 885844 builds the view buffer at context+0xd7c, index 0x16f.
 * 8867f0/886810 copy projection[10]/[14] into view[17].z/[18].z.
 * 8ee224..8ee23c binds fog hash 0x7c82c215 at context+0x12ac.
 */
static bool fog_trace_done;
static void water_fog_trace(Cpu *c) {
    uint32_t object=c->r[0],ctx=c->r[1];
    bool sample=!fog_trace_done && env.area==3 && env_private();
    uint32_t view=0;float projection[16]={0};
    if(sample) {
        view=env_u32(ctx+0xd7c)&~15u;
        if(view)memcpy(projection,(void*)(UINT64_C(0x10000000000)+view+0xf0),sizeof projection);
    }
    original(c,MAIN+0x8ee1e8);
    if(!sample || !view || !host_log)return;
    fog_trace_done=true;
    uint32_t bound=env_u32(ctx+0x12ac)&~15u;
    float a=projection[10],b=projection[14];
    host_log("[WaterFogTrace] draw_observer=1 area=3 object=%08x ctx=%08x type=%u view_before=%08x view_after=%08x A=%.9g B=%.9g Wz=%.9g Ww=%.9g d_z0=%.9g d_z05=%.9g d_z1=%.9g fog_bound=%08x density_cpu=%.9g coeff_cpu=%.9g\n",
        object,ctx,env_u32(object+0x180),view,env_u32(ctx+0xd7c)&~15u,
        a,b,projection[11],projection[15],b/a,b/(a+0.5f),b/(a+1.0f),bound,
        env_f32(object+0x5c),env_f32(object+0x6c));
    if(bound)host_log("[WaterFogTrace] bound_fog rgba=(%.9g,%.9g,%.9g,%.9g) params=(%.9g,%.9g,%.9g,%.9g)\n",
        env_f32(bound),env_f32(bound+4),env_f32(bound+8),env_f32(bound+12),
        env_f32(bound+16),env_f32(bound+20),env_f32(bound+24),env_f32(bound+28));
    host_log("[WaterFogTrace] projection=(%.9g,%.9g,%.9g,%.9g;%.9g,%.9g,%.9g,%.9g;%.9g,%.9g,%.9g,%.9g;%.9g,%.9g,%.9g,%.9g)\n",
        projection[0],projection[1],projection[2],projection[3],projection[4],projection[5],projection[6],projection[7],
        projection[8],projection[9],projection[10],projection[11],projection[12],projection[13],projection[14],projection[15]);
}
