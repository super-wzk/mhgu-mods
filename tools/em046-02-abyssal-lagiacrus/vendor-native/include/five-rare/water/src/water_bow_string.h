/* Source piece10 baked through its original bone callbacks. GU308B3C is
 * the independent weapon skeletal consumer, not material selector3090CC. */
static uint32_t bow_string_bank;
static void water_bow_string_prewarm(void) {
    if(!bow_string_bank)bow_string_bank=water_bow_audio_load(MAIN+0x2125210,"player\\mot\\water\\bow_string");
}
static void water_bow_string_hook(Cpu *c) {
    uint32_t model=c->r[0],actor=c->r[1];
    if(!span(model,0x1400) || !span(actor,0x3400) || u32(model+0x13d0)!=14) {
        original(c,MAIN+0x308b3c);return;
    }
    unsigned motion=water_bow_logical(actor),clip=water_bow_clip(motion);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(motion && clip!=~0u && water_bow_equipment_source(actor)) {
        /* Retain 308B3C's logical-motion write. Its skeletal replacement
         * must not leave subsequent equipment consumers on an old motion. */
        put32(model+0x13c4,motion);
        water_bow_string_prewarm();uint32_t r=0;
        unsigned bank=0;
        for(unsigned i=16;i-->8;) {
            uint32_t resource=u32(model+0xf04+4*i);
            if(resource==bow_string_bank && resource){bank=i;break;}
            if(!resource && !bank)bank=i;
        }
        if(bank && bow_string_bank &&
           (u32(model+0xf04+4*bank)==bow_string_bank ||
            invoke(0x957400,model,bow_string_bank,bank,0,&r))) {
            unsigned slot=clip+((u8(actor+0x2749)&1)?70:0);
            uint32_t args[]={model,actor,0,bank,slot,1};float frame[]={f32(actor+0x500)};
            /* Native land overlays must not cover the source string tracks. */
            invoke(0x3082a8,model,actor,1,0,&r);invoke(0x3082a8,model,actor,2,0,&r);
            call(MAIN+0x308210,args,6,frame,1,&r);
            active_cpu=old;in_call=nested;return;
        }
    }
    /* Interrupt/shore/owner loss releases only this private animation. */
    uint32_t r=0;unsigned key=u16(model+0x4b4);
    if(key!=65535 && key/256>=8 && key/256<16 &&
       u32(model+0xf04+4*(key/256))==bow_string_bank)
        invoke(0x3082a8,model,actor,0,0,&r);
    active_cpu=old;in_call=nested;original(c,MAIN+0x308b3c);
}
