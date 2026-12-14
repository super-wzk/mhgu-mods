/* Ordinary em020:2477D60/2482088 and24846F8. Source LFX identifies
 * 16A5B11C as CBMaterialStd and47000C01 as emission float4 at offset0.
 * Instance CB access is the verified WaterAbyssal material interface. */
static float ce_visual_curve(const float (*keys)[2],float time) {
    unsigned i=0;
    while(keys[i][0]>=0 && keys[i][0]<time)i++;
    if(keys[i][0]<0)return keys[i][1];
    if(!i || time==keys[i][0])return keys[i][1];
    float t=(time-keys[i-1][0])/(keys[i][0]-keys[i-1][0]);
    return fmaf(keys[i][1]-keys[i-1][1],t,keys[i-1][1]);
}
static void ce_visual_target(uint8_t rgb[3],unsigned area,bool rage,
                             unsigned motion,float frame,float clock) {
    if(area!=3){memset(rgb,0,3);return;}
    const float first[][2]={{0,0},{176,1},{280,1},{400,0},{-1,0}};
    const float second[][2]={{100,0},{274,1},{360,1},{500,0},{-1,0}};
    float phase=(float)(((uint32_t)clock<<8)&0xff00u)*0.0000152587890625f;
    float pulse=fmaf(rage?.20000000298023224f:.25f,
        sinf(fmaf(phase,6.2831854820251465f,1.f)),.5f);
    float envelope=0;
    if(motion==200 || motion==220)envelope=ce_visual_curve(first,frame);
    else if(motion==201 || motion==221 || motion==223 || motion==230)envelope=ce_visual_curve(second,frame);
    if(envelope>pulse)pulse=envelope;
    if(pulse>=1)pulse=1;
    const unsigned normal[3]={137,251,229},angry[3]={168,80,99};
    for(unsigned i=0;i<3;i++)rgb[i]=(uint8_t)((float)(rage?angry[i]:normal[i])*pulse);
}
static void ce_visual_step(uint8_t rgb[3],unsigned area,bool rage,unsigned motion,
                           float frame,float clock,float dt) {
    uint8_t target[3];ce_visual_target(target,area,rage,motion,frame,clock);
    unsigned step=(uint8_t)(unsigned)((dt*.5f)*12.f);
    for(unsigned i=0;i<3;i++) {
        if(target[i]>rgb[i])rgb[i]=(uint8_t)(target[i]-rgb[i]>step?rgb[i]+step:target[i]);
        else if(rgb[i]>target[i])rgb[i]=(uint8_t)(rgb[i]-target[i]>step?rgb[i]-step:target[i]);
    }
}
/* 3U 02478BB8 -> 02478BA4 -> 02478A30 & 02485354 -> 029C8EDC (curve type 4,
 * exponent 5.0 at 0x10094610):
 *   Phase 0 (area 0) and Phase 2 (action 13/2 scene50, retained in area 3):
 *     min=0.0, max=0.1, F0=0.1 -> LUT(x) = 0.1 * (0.1 + 0.9 * (1-x)^5)
 *   Phase 1 (area 1 or area 2):
 *     min=0.0, max=1.0, F0=0.2 -> LUT(x) = 1.0 * (0.2 + 0.8 * (1-x)^5)
 * In 3U 0295F7C0 (iMaterialStdReflectionType==3), fMaterialStdReflect (+0x30)
 * feeds PICA200 Specular1 which is modulated by the scene directional light
 * (m07d EM01=(0.470588,0.627451,0.784314) in areas 1-2; DEF01=(0.392157,
 * 0.666667,0.901961) in area 3). Modulating CBMaterial.fReflectiveColor by the
 * phase's 3U directional light aligns GU's unlit cubemap reflection term with
 * 3U's deep-sea aqua rim instead of raw warm yellow-green.
 * In 3U 0295FCBC..0295FCDC, CBMaterialStd.fMaterialStdEmission (77/255 from
 * 0248481C) is multiplied by *(float*)0x1008AC58 = 0.5f -> 77/510 = 0.15098f
 * before entering the lighting unit. */
static inline void ce_visual_lut_phase_step(uint8_t *phase,unsigned area,
                                            unsigned category,unsigned sub) {
    if(category==13u && sub==2u)*phase=2u;
    else if(area==0u)*phase=0u;
    else if(area==1u || area==2u)*phase=1u;
}
static inline void ce_visual_lut_params_species(unsigned phase,bool goldbeard,
                                                float *fresnel_f0,float reflect_rgb[3]) {
    /* 3U em020.mrl fMaterialStdReflect = (0.86625, 0.9375, 0.5625);
     * 3U em070.mrl fMaterialStdReflect = (0.7875, 0.5175, 0.1125) (golden sheen). */
    static const float em020_reflect[3]={0.8662499785423279f,0.9375f,0.5625f};
    static const float em070_reflect[3]={0.7875000238418579f,0.5174999833106995f,0.11249999701976776f};
    static const float em01_area12[3]={0.47058799862861633f,0.6274510025978088f,0.784313976764679f};
    static const float def01_area3[3]={0.3921569883823395f,0.6666669845581055f,0.9019610285758972f};
    const float *source_reflect=goldbeard?em070_reflect:em020_reflect;
    const float *light=(phase==1u)?em01_area12:def01_area3;
    float scale=(phase==1u)?1.0f:0.1f;
    *fresnel_f0=(phase==1u)?0.2f:0.1f;
    for(unsigned j=0;j<3;j++)reflect_rgb[j]=source_reflect[j]*light[j]*scale;
}
static inline void ce_visual_lut_params(unsigned phase,float *fresnel_f0,float reflect_rgb[3]) {
    ce_visual_lut_params_species(phase,false,fresnel_f0,reflect_rgb);
}
/* 3U PICA200 TEV stage 0 multiplies em070_02_BM * (glow_rgb/255) in sRGB space,
 * whereas GU FAlbedoMapConstant samples tAlbedoMap in linear space and multiplies
 * by $Globals.fConstantColor (+208). Convert chromaticity (c/max)^2.2 while keeping
 * 3U's exact 0..251/255 (<=0.984) pulse magnitude without HDR bloom blowout. */
static inline void ce_visual_glow_linear(const uint8_t rgb[3],float out[3]) {
    float c[3]={rgb[0]*(1.f/255.f),rgb[1]*(1.f/255.f),rgb[2]*(1.f/255.f)};
    float m=fmaxf(c[0],fmaxf(c[1],c[2]));
    if(!(m>0.f)){out[0]=out[1]=out[2]=0.f;return;}
    for(unsigned j=0;j<3;j++)out[j]=powf(c[j]/m,2.2f)*m;
}
#ifndef CE_VISUAL_RULES_ONLY
static void ce_visual_part_visibility(void) {
    /* 2484710..2484778: REC+EB selects the entire glow group, not its
     * material colour. Cafe group9 survives conversion (light01 meshes).
     * GU89079C consumes cModel+110 instead of Cafe cModel+108. Keep every
     * other part owner, including broken horn/beard/back/tail, untouched. */
    uint32_t parts=read32(ce.actor+0x110)&~0x200u;
    if(read8(ce.actor+0x1054)==3)parts|=0x200u;
    put32(ce.actor+0x110,parts);
}
static uint32_t ce_visual_cb(uint32_t mat,unsigned tag) {
    uint32_t desc=read32(mat+52),indices=read32(mat+132),n=read32(mat+148);
    for(unsigned i=0;i<n;i++) {
        uint32_t at=desc+12*read32(indices+4*i);
        if((read32(at)>>20)==tag)return read32(at+4)&~15u;
    }
    return 0;
}
static float ce_visual_clock(void) {
    uint32_t game=read32(MAIN+0x188ca48);
    return game?((float)read32(game+52)*60.f+readf(game+56))*.5f:0;
}
static void ce_visual_update(void) {
    if(read8(ce.actor+0x73e0)==13 && read8(ce.actor+0x73e1)==2) {
        ceadeus_demo_glow(ce.demo.clock,ce.glow_rgb);return;
    }
    uint32_t rage=0;
    if(!invoke(0x8172c,ce.actor,0,0,0,&rage))return;
    ce_visual_step(ce.glow_rgb,read8(ce.actor+0x1054),rage!=0,
        /* Source25B9400 reads previous2A0, GU previous500. */
        read32(ce.actor+0x4b4)&65535u,readf(ce.actor+0x500),
        ce_visual_clock(),readf(ce.actor+28));
}
static uint32_t ce_visual_lut_actor;
static uint8_t ce_visual_lut_phase;
static void ce_visual_apply(void) {
    /* Visibility must also apply when cloned materials are not ready. */
    ce_visual_part_visibility();
    unsigned area=read8(ce.actor+0x1054);
    unsigned category=read8(ce.actor+0x73e0),sub=read8(ce.actor+0x73e1);
    bool movie=category==13u;
    bool goldbeard=ce_is_goldbeard();
    if(ce_visual_lut_actor!=ce.actor){ce_visual_lut_actor=ce.actor;ce_visual_lut_phase=goldbeard?2u:0u;}
    if(goldbeard)ce_visual_lut_phase=2u; /* 3U 02478C40 skips Area 1-2 LUT for em070. */
    else ce_visual_lut_phase_step(&ce_visual_lut_phase,area,category,sub);
    float fresnel_f0=0.1f,reflect_rgb[3]={0.f,0.f,0.f};
    ce_visual_lut_params_species(ce_visual_lut_phase,goldbeard,&fresnel_f0,reflect_rgb);
    unsigned slot_count=goldbeard?5u:6u;
    for(unsigned slot=0;slot<slot_count;slot++) {
        if(goldbeard?(slot==4u):(slot==3u))continue; /* Original constant eye material. */
        uint32_t mat=0;
        if(!invoke(0x890adc,ce.actor,slot,0,0,&mat) || !mat)continue;
        uint32_t globals=ce_visual_cb(mat,0x16d);
        if(!globals)continue; /* Native clone not ready yet; no ownership. */
        /* 3U 0x024848FC: em070 ONLY drives mtype 3 (slot 3, XfB__m03_light) with glow_rgb.
         * Slot 3 uses vanilla GU FAlbedoMapConstant (fConstantColor at $Globals+208) so
         * ambient SH never leaks raw orange-pink em070_02_BM onto the chest.
         * Slot 1 (XfB__m01_add, em070_03_BM) has diffuse=0 & emission=0 in 3U em070.mrl
         * and must NEVER receive glow_rgb. Normal em020 drives slot 1 & 5 (light01/light02). */
        if(goldbeard && slot==1u) {
            float zero=0.f;
            for(unsigned j=0;j<3;j++) {
                memcpy((void *)(GB+globals+4+4*j),&zero,4);
                memcpy((void *)(GB+globals+192+4*j),&zero,4);
            }
            continue;
        }
        if((goldbeard && slot==3u) || (!goldbeard && (slot==1u || slot==5u))) {
            float lin[3];
            ce_visual_glow_linear(ce.glow_rgb,lin);
            memcpy((void *)(GB+globals+208),lin,12);
            continue;
        }
        float emission=movie || area==0?0.f:77.f*(0.5f/255.f);
        for(unsigned j=0;j<3;j++)
            memcpy((void *)(GB+globals+192+4*j),&emission,4);
        bool is_fresnel=goldbeard?(slot==0u || slot==2u):(slot==0u || slot==2u || slot==4u);
        if(is_fresnel) {
            memcpy((void *)(GB+globals+160),&fresnel_f0,4);
            uint32_t cbmat=ce_visual_cb(mat,0x214);
            if(cbmat)memcpy((void *)(GB+cbmat+16),reflect_rgb,12);
        }
    }
}
#endif
