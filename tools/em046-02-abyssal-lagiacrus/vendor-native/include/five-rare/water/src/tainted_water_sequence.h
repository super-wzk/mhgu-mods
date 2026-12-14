#define TAINTED_SEQUENCE_NAME 0xbbbd9bd1u
/* JP96 22932C8 through GU B0FFC4/B0EDDC native texture binding.
 * Source applies the previous pattern, skips zero, then advances at
 * .5*mPatSpeed. Wrap is >max, not GU's >=max. No independent timer. */
static void tainted_material_tick(Cpu *c){
    uint32_t p=c->r[0],set=env_u32(p+0x74),list=set?env_u32(set+0x10):0;
    uint32_t slot=env_u32(p+0x50)&65535;
    if(list && slot<env_u32(list) && env_private()){
        uint32_t entry=env_u32(list+4+slot*4);
        if(env_u32(entry+12)==TAINTED_SEQUENCE_NAME){
            float frame=env_f32(p+0x54),dt;memcpy(&dt,c->simd,4);
            float maximum=(float)env_u32(entry),zero=0;
            if((unsigned)frame){
                memcpy(c->simd,&zero,4);original(c,MAIN+0xb0ffc4);
                memcpy(c->simd,&dt,4);
            }
            frame+=dt*.25f;
            while(frame>maximum)frame-=maximum;
            env_putf(p+0x54,frame);
            static unsigned seen;
            if(host_log && seen<5 && frame>0 && frame<=.25f){seen++;
                host_log("[TaintedWater] native_texture_sequence material=%08x max=%.0f speed=.25 type=2 source_zero_retains=1\n",p,maximum);}
            return;
        }
    }
    original(c,MAIN+0xb0ffc4);
}
