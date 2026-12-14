/* JP96 uEffect018 2304308/230430C, rescue-only group17 of qe000_004.
 * Native uModel construction/list registration/lifetime reuse the water
 * project's water_abyssal_native_models.h (GU49406C/49779C). */
#ifndef JHEN_RESCUE_ROPE_H
#define JHEN_RESCUE_ROPE_H
static uint32_t g_sand_rope_resource,g_sand_rope_model,g_sand_rope_scratch;

static bool jhen_rope_virtual(Cpu *cpu,uint32_t object,unsigned offset,
                              uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t entry=read32(read32(object)+offset);
    return entry>=MAIN && guest_invoke4(cpu,entry-MAIN,object,b,c,d,r);
}

static void jhen_rope_stop(Cpu *cpu,bool release) {
    uint32_t r=0,model=g_sand_rope_model;
    if (model && read32(model)==MAIN+0x176BBE0u &&
        ((read32(model+12u)&7u)-1u)<2u)
        jhen_rope_virtual(cpu,model,64u,0,0,0,&r);
    g_sand_rope_model=0;
    if (release && g_sand_rope_resource &&
        guest_invoke4(cpu,0x887660u,g_sand_rope_resource,0,0,0,&r))
        g_sand_rope_resource=0;
}

static bool jhen_rope_prepare(Cpu *cpu) {
    (void)cpu;
    if(!g_sand_rope_scratch)g_sand_rope_scratch=alloc_guest(128u);
    if(!g_sand_rope_scratch)return false;
    if(!g_sand_rope_resource)
        g_sand_rope_resource=jhen_cached_asset(0x1b011d88u,0x58a15856u);
    return g_sand_rope_resource && (read8(g_sand_rope_resource+0x50u)&0x51u)==1u;
}

static void jhen_rope_update(Cpu *cpu) {
    uint32_t p=g_sand.player,r=0;
    bool visible=jhen_sand_owned(p) && !g_sand.restoring &&
        ((g_sand.phase==JHEN_SAND_RESCUE && readf32(p+0x500u)>20.f) ||
         g_sand.phase==JHEN_SAND_PULL ||
         (g_sand.phase==JHEN_SAND_CLIMB && readf32(p+0x500u)<=90.f));
    if (!visible) {jhen_rope_stop(cpu,!is_jhen_quest());return;}
    if (!jhen_rope_prepare(cpu)) return;
    uint32_t model=g_sand_rope_model;
    if (!model) {
        uint32_t manager=read32(MAIN+0x2126F48u);
        if (!manager || !guest_invoke4(cpu,0x539820u,4976u,16u,0,0,&model) || !model) return;
        if (!guest_invoke4(cpu,0x53985Cu,model,8u,0,0,&r)) return;
        uint32_t args[]={manager,model,19u,MAIN+0x162B858u,1u};
        if (!guest_call(cpu,0x3EA218u,args,5u,NULL,0u,&r)) return;
        g_sand_rope_model=model;
        if (!jhen_rope_virtual(cpu,model,164u,1u,0,0,&r) ||
            !jhen_rope_virtual(cpu,model,88u,g_sand_rope_resource,0,0,&r) ||
            read32(model+0xF0u)!=g_sand_rope_resource) {
            jhen_rope_stop(cpu,false);return;
        }
        write32(model+0x100u,4u);
        uint32_t visibility[4]={1u<<17,0u,0u,0u};
        write_bytes(model+0x110u,visibility,sizeof(visibility));
    }
    /* The source late effect update takes the real bone0 WORLD position.
     * Do not substitute the player's physical origin/rope animation root. */
    uint32_t joints=read32(p+0x494u),map=read32(p+0x498u);
    if (!joints || !map) return;
    unsigned ordinal=read8(map);
    if (ordinal>=read32(p+0x490u)) return;
    float start[3];
    for (unsigned i=0;i<3;i++) start[i]=readf32(joints+160u*ordinal+64u+4*i);
    float dx=(g_sand.index&1u?137.f:-137.f)-start[0];
    float dy=80.f-start[1],dz=1983.f-start[2];
    float horizontal=sqrtf(dx*dx+dz*dz),length=sqrtf(dx*dx+dy*dy+dz*dz);
    float rotation[4]={-atan2f(dy,horizontal),atan2f(dx,dz),0.f,0.f};
    write_bytes(g_sand_rope_scratch+64u,rotation,sizeof(rotation));
    if (!guest_invoke4(cpu,0x8A7DC4u,model,g_sand_rope_scratch+64u,0,0,&r)) return;
    write_bytes(model+0x40u,start,sizeof(start));writef32(model+0x4Cu,0.f);
    writef32(model+0x60u,1.f);writef32(model+0x64u,1.f);writef32(model+0x68u,length/1000.f);
    /* qe000_004 group17 is skinned to bone3 (4-bone rig), unlike rigid water models.
     * uModel::update (0x539D78 -> 0x88F62C -> 0x88F45C) never runs local blend or
     * world FK, leaving bone3's skinning matrix at (0,0,0). Run native virtual+76
     * (0x94E224) and virtual+80 (0x94E250) on the rope uModel every update. */
    jhen_rope_virtual(cpu,model,76u,0,0,0,&r);
    jhen_rope_virtual(cpu,model,80u,0,0,0,&r);
    static uint32_t logged_model;
    if (logged_model!=model && host_log) {
        logged_model=model;
        uint32_t rj=read32(model+0x494u);
        float b3[3]={0.f,0.f,0.f};
        if (rj && read32(model+0x490u)>3u) {
            for (unsigned i=0;i<3;i++) b3[i]=readf32(rj+160u*3u+64u+4u*i);
        }
        host_log("[JhenRope] active model=0x%08x res=0x%08x len=%.1f start=(%.1f,%.1f,%.1f) bone3=(%.1f,%.1f,%.1f)\n",
                 model,g_sand_rope_resource,length,start[0],start[1],start[2],b3[0],b3[1],b3[2]);
    }
}
#endif
