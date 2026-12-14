/* JPv96 243370C ->2433CE8. Separate body/additive/mouth material channels.
 * GU owns cloned material constant buffers; no whole-model rage tint. */
typedef struct {
    uint8_t add[4],emission[3],mouth;
} AbElectricalMaterials;
/* Source2433F80..2434208: sixteen-step global-frame sine, not an
 * independently accumulated monster clock. Values above1 are intentional. */
static float electrical_ray(bool tired,bool rage,uint32_t frame) {
    if(tired)return 0;
    float angle=((float)((frame<<12)&0xf000u)*0.0000152587890625f)*6.2831854820251465f;
    return fmaf(0.12745000422000885f,sinf(angle)+1,
                rage?1.7451000213623047f:0.7451000213623047f);
}
static float electrical_approach(float value,float target,float speed,float clock) {
    float step=(clock*.5f)*speed;
    if(value<target){value+=step;return value>=target?target:value;}
    if(value>target && value>target+step)return value-step;
    return target;
}
static void electrical_material_step(AbElectricalMaterials *s,unsigned state,
                                     bool inhibited,bool rage,float clock) {
    const float targets[3][4]={{0,0,0,0},{41,89,120,255},{102,219,255,255}};
    for(unsigned i=0;i<4;i++)s->add[i]=(uint8_t)electrical_approach(
        s->add[i],targets[state<3?state:0][i],8,clock);
    for(unsigned i=0;i<3;i++)s->emission[i]=(uint8_t)electrical_approach(
        s->emission[i],targets[state<3?state:0][i],8,clock);
    s->mouth=(uint8_t)electrical_approach(s->mouth,inhibited?0:rage?255:50,8,clock);
}
/* Native B0DCD4 reads the cloned CB pointers from uMhMaterial+52. The
 * generated MRL retains source material types, using native CBMaterial
 * (214) and $Globals (16D). Offsets are pinned by AppShaderPackage.mfx.
 * Like B0DCD4, write the clone, never the resource's shared MRL bytes. */
#ifndef AB_ELECTRICAL_RULES_ONLY
static AbElectricalMaterials electrical_materials;
static unsigned electrical_logged;
static void electrical_material_reset(void) {
    memset(&electrical_materials,0,sizeof electrical_materials);
    electrical_logged=0;
}
static uint32_t electrical_cb(uint32_t mat,unsigned tag) {
    uint32_t descriptors=u32(mat+52),indices=u32(mat+132),n=u32(mat+148);
    for(unsigned i=0;i<n;i++) {
        uint32_t at=descriptors+12*u32(indices+4*i);
        if((u32(at)>>20)==tag)return u32(at+4)&~15u;
    }
    return 0;
}
static unsigned electrical_material_apply(float ray) {
    uint32_t a=ab.actor,r=0,mat=0;unsigned written=0;
    /* 890BE8 resolves MRL materials by each MOD material name; 890ADC
     * indexes that MOD-ordered array: body0, ray1, additive2, mouth3, eye4.
     * MRL record order differs (eye2, additive3, mouth4). */
    if(invoke(0x890adc,a,0,0,0,&mat) && mat) {
        float white[4]={1,1,1,1};
        memcpy((void*)(GB+effect_scratch+448),white,16);
        native_virtual(mat,44,effect_scratch+448,0,0,&r);
    }
    if(invoke(0x890adc,a,2,0,0,&mat) && mat) {
        float rgba[4];for(unsigned i=0;i<4;i++)rgba[i]=electrical_materials.add[i]*(1.f/255.f);
        memcpy((void*)(GB+effect_scratch+448),rgba,16);
        native_virtual(mat,44,effect_scratch+448,0,0,&r);
        uint32_t cb=electrical_cb(mat,0x16d);
        if(cb)for(unsigned i=0;i<3;i++) {
            float v=electrical_materials.emission[i]*(1.f/255.f);
            memcpy((void*)(GB+cb+192+4*i),&v,4);
            written|=1;
        }
    }
    if(invoke(0x890adc,a,3,0,0,&mat) && mat) {
        uint32_t cb=electrical_cb(mat,0x214);
        if(cb) {
            float alpha=electrical_materials.mouth*(1.f/255.f);
            memcpy((void*)(GB+cb+12),&alpha,4);
            written|=2;
        }
    }
    if(invoke(0x890adc,a,1,0,0,&mat) && mat) {
        uint32_t cb=electrical_cb(mat,0x16d);
        /* ray uses CBMaterialConstant: MFX fConstantColor is float52
         * (byte208), not the Std material's fEmissionColor at byte192. */
        if(cb)for(unsigned i=0;i<3;i++) {
            memcpy((void*)(GB+cb+208+4*i),&ray,4);written|=4;
        }
    }
    return written;
}
static void electrical_material_tick(float clock,bool valid) {
    if(!valid){electrical_material_reset();return;}
    uint32_t state=0,inhibited=0,rage=0,tired=0;
    if(!source_electrical_state(ab.actor,&state) ||
       !invoke(0x7ff90,ab.actor,0,0,0,&inhibited) ||
       !invoke(0x8172c,ab.actor,0,0,0,&rage) ||
       !invoke(0x816d0,ab.actor,0,0,0,&tired))return;
    electrical_material_step(&electrical_materials,state,inhibited!=0,rage!=0,clock);
    float ray=electrical_ray(tired!=0,rage!=0,(uint32_t)source_effect_time());
    unsigned written=electrical_material_apply(ray);
    unsigned key=(state<3?state:0)*2+(rage!=0);
    if(log_line && !(electrical_logged&(1u<<key))) {
        electrical_logged|=1u<<key;
        log_line("[WaterElectrical] state=%u rage=%u tired=%u ray=%.3f written=%u expected=7 ray_cb_offset=208 source_ramp=1\n",
            state,rage,tired,ray,written);
    }
}
#endif
