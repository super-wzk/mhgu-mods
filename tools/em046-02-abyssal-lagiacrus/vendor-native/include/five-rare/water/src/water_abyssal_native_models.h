/* Independent source model objects carried by GU uModel, not EFL type5.
 * Native construction/registration/bind follows GU49406C/49779C. Resource
 * manager rModel DTI21251C8 is registered by the pinned executable.
 * Native material cloning, renderer, animation and reclamation stay in GU. */
#include "water_abyssal_model201_rules.h"
#include "water_abyssal_wave_alpha.h"
static uint32_t source_model_resources[4];
static bool source_models_attempted;
static struct {
    AbModel201 rule;
    uint32_t models[2];
    float position[3];
    uint32_t angles[3];
    bool active;
} model201[8];
static struct {
    uint32_t shell,ref,model,fx[2];
    float tail;
    bool trailing;
} model200[16];
static struct {
    uint32_t model;
    float remaining,elapsed;
    unsigned kind;
} model040[16];
static struct {
    uint32_t model,angles[3];
    float elapsed,timer,scale,offset,height;
    unsigned phase,kind,alpha_phase;
    bool ending;
} model_wave[8];
static unsigned model_posts,model_failures;
static uint32_t source_model_random(void) {
    /* GU's existing general RNG, also used by DE Dalamadur. 16B920 is
     * an effect-reference serial allocator and must never be used here. */
    uint32_t r=0;
    invoke(0x496f0,0,0,0,0,&r);
    return r;
}

static bool native_virtual(uint32_t object,unsigned slot,uint32_t b,
                           uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t entry=read32(read32(object)+slot);
    return entry>=MAIN && invoke(entry-MAIN,object,b,c,d,r);
}
static bool source_models_prepare(void) {
    if(source_models_attempted)return source_model_resources[0] && source_model_resources[1] && source_model_resources[2] && source_model_resources[3];
    uint32_t manager=read32(MAIN+0x2126a64),r=0;
    if(!manager || !effect_scratch)return false;
    source_models_attempted=true;
    for(unsigned i=0;i<4;i++)if(!source_model_resources[i]) {
        const char *names[]={"water\\aafx\\m200","water\\aafx\\m201","water\\aafx\\m040","water\\aafx\\qm200"};
        const char *name=names[i];
        memcpy((void*)(GB+effect_scratch+256),name,strlen(name)+1);
        if(!native_virtual(manager,48,MAIN+0x21251c8,effect_scratch+256,1,&r) || !r) {
            if(log_line)log_line("[WaterModels] resource-failed index=%u name=%s\n",i,name);
            return false;
        }
        source_model_resources[i]=r;
        if(log_line)log_line("[WaterModels] resource index=%u name=%s object=%08x\n",i,name,r);
    }
    return true;
}
static bool source_model_live(uint32_t model) {
    return model && read32(model)==MAIN+0x176bbe0 &&
           ((read32(model+12)&7u)-1u)<2u;
}
static void source_model_stop(uint32_t model) {
    /* uModel virtual64=539DE0 requests lifecycle3 and releases attachments.
     * FE at+4 is a shell-specific shutdown flag, not uModel retirement. */
    uint32_t r=0;
    if(source_model_live(model))native_virtual(model,64,0,0,0,&r);
}
static uint32_t source_model_create(unsigned which,const float position[3],
                                    const uint32_t angles[3],float scale,uint32_t parent) {
    uint32_t model=0,r=0,manager=read32(MAIN+0x2126f48);
    if(!manager || !source_models_prepare() ||
       !invoke(0x539820,4976,16,0,0,&model) || !model)return 0;
    if(!invoke(0x53985c,model,8,0,0,&r))return 0;
    /* Same uModel registration group and manager-owned release as49406C.
     * Keep the native list descriptor; it is not a custom allocator. */
    uint32_t args[]={manager,model,19,MAIN+0x162b858,1};
    if(!call(0x3ea218,args,5,NULL,0,&r))return 0;
    if(!native_virtual(model,164,u8(ab.actor+4180),0,0,&r)) {
        source_model_stop(model);return 0;
    }
    if(!native_virtual(model,88,source_model_resources[which],0,0,&r)) {
        source_model_stop(model);return 0;
    }
    put32(model+256,4);
    if(parent) {
        if(!native_virtual(model,72,parent,(which==1 || which==2)?1:UINT32_MAX,0,&r)) {
            source_model_stop(model);return 0;
        }
        memset((void*)(GB+model+64),0,16);
        if(which==2) {
            float offset=150;
            memcpy((void*)(GB+model+68),&offset,4);
        }
    } else {
        memcpy((void*)(GB+model+64),position,12);put32(model+76,0);
    }
    if(angles) {
        /* Native model quaternion setter accepts radians, source angles
         * are u16 turns. Reuse the existing engine transform service. */
        for(unsigned i=0;i<3;i++) {
            float radians=(float)(uint16_t)angles[i]*(6.2831854820251465f/65536.f);
            memcpy((void*)(GB+effect_scratch+448+i*4),&radians,4);
        }
        put32(effect_scratch+460,0);
        if(!invoke(0x8a7dc4,model,effect_scratch+448,0,0,&r)) {
            source_model_stop(model);return 0;
        }
    }
    for(unsigned i=0;i<3;i++)memcpy((void*)(GB+model+96+4*i),&scale,4);
    /* 88EDD0 clones material state; B0CAC8 already selects the authored
     * auto-play entries (flag2) into four slots. Reset only those entries,
     * preserving disabled slots and their actual animation indices. */
    uint32_t mats=read32(model+248),n=read32(model+252);
    for(unsigned i=0;mats && i<n;i++) {
        uint32_t mat=read32(mats+i*4),set=mat?read32(mat+116):0;
        for(unsigned slot=0;set && slot<4;slot++) {
            uint32_t index=read32(mat+80+8*slot);
            if(index!=UINT16_MAX)invoke(0xb0cab0,mat,slot,index,0,&r);
        }
    }
    model_posts++;
    static unsigned samples[4];
    if(log_line && samples[which]++<4)log_line(
        "[WaterModels] created kind=%u object=%08x resource=%08x materials=%u parent=%08x area=%u flags=%08x scale=%.3f\n",
        which,model,source_model_resources[which],n,parent,u8(ab.actor+4180),read32(model+12),scale);
    return model;
}
static void source_models_stop(void) {
    source32_follow_tick(false);
    source32_death_stop();
    source_common_water_stop();
    for(unsigned i=0;i<8;i++) {
        for(unsigned j=0;j<2;j++)source_model_stop(model201[i].models[j]);
        memset(&model201[i],0,sizeof model201[i]);
    }
    for(unsigned i=0;i<16;i++) {
        source_model_stop(model200[i].model);
        for(unsigned j=0;j<2;j++)if(source_fx_live(model200[i].fx[j])) {
            uint32_t r=0;invoke(0x32a400,model200[i].fx[j],1,0,0,&r);
        }
        memset(&model200[i],0,sizeof model200[i]);
    }
    for(unsigned i=0;i<16;i++) {
        source_model_stop(model040[i].model);
        memset(&model040[i],0,sizeof model040[i]);
    }
    for(unsigned i=0;i<8;i++) {
        source_model_stop(model_wave[i].model);
        memset(&model_wave[i],0,sizeof model_wave[i]);
    }
    for(unsigned i=0;i<4;i++)if(source_model_resources[i]) {
        uint32_t r=0;invoke(0x887660,source_model_resources[i],0,0,0,&r);
        source_model_resources[i]=0;
    }
    source_models_attempted=false;
}
static void source_wave_pose(unsigned i,unsigned bone) {
    /* 22782D4(owner,2,...) is joint2's world translation, not owner origin.
     * Source231B860 uses entry yaw/pitch followed by its local Z spin. */
    float zero[3]={0,0,0},position[3],offset[3]={0,model_wave[i].height,model_wave[i].offset};
    if(!source_bone_offset(bone,zero,position))return;
    if(model_wave[i].kind==1) {
        float camera[3];
        if(source_effect_camera_position(camera)) {
            float d2=0;
            for(unsigned j=0;j<3;j++){float d=position[j]-camera[j];d2+=d*d;}
            unsigned groups=d2<600.f*600.f?2u:d2<1200.f*1200.f?3u:7u;
            uint32_t model=model_wave[i].model;
            put32(model+VIS,(read32(model+VIS)&~127u)|groups);
        }
    }
    /* 231B960..994 applies state Z to the matrix BEFORE transforming the
     * offset. Keeping Z only in the model quaternion leaves kind2's200Y
     * offset fixed while its mesh spins around a different origin. */
    uint32_t *base=model_wave[i].angles;
    ab_shell_rotate(offset,base);
    uint32_t model=model_wave[i].model;
    for(unsigned j=0;j<3;j++) {
        float value=position[j]+offset[j];
        memcpy((void*)(GB+model+64+4*j),&value,4);
    }
    float x=(float)(uint16_t)base[0]*(3.1415927410125732f/65536.f);
    float y=(float)(uint16_t)base[1]*(3.1415927410125732f/65536.f);
    float z=(float)(uint16_t)model_wave[i].angles[2]*(3.1415927410125732f/65536.f);
    float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
    const float q[]={cy*sx*cz+sy*cx*sz,sy*cx*cz-cy*sx*sz,
                     cy*cx*sz-sy*sx*cz,cy*cx*cz+sy*sx*sz};
    memcpy((void*)(GB+model+80),q,sizeof q);
}
static void source_wave_kind_begin(unsigned kind) {
    /* 231DC24..30 assigns the SAME qe001_200 to kinds1/2. Their mesh
     * groups, offsets, alpha curves and lifetimes are nevertheless distinct. */
    unsigned i=0;while(i<8 && model_wave[i].model)i++;
    if(i==8){model_failures++;return;}
    float relative=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
    float scale=kind==2?2.f:relative,zero[3]={0,0,0};
    uint32_t model=source_model_create(3,zero,NULL,scale,0);
    if(!model){model_failures++;return;}
    /* 231B0B0 ->231AAFC(mode0): wave kind1 uses groups0..2;
     * groups3..6 belong to the other disturbance variant. Resource
     * conversion must preserve those groups instead of collapsing to0. */
    put32(model+VIS,(read32(model+VIS)&~127u)|(kind==2?56u:7u));
    model_wave[i].model=model;model_wave[i].scale=scale;model_wave[i].kind=kind;
    model_wave[i].offset=(kind==2?-1200.f:886.f)*relative;
    model_wave[i].height=kind==2?200.f:0;
    model_wave[i].angles[0]=u32(ab.record+80);model_wave[i].angles[1]=u32(ab.record+84);
    /* Kinds1/2 take231AE50, not231ADE8's random start (other kinds).
     * The initial alpha phase consumes one update before the curve clock. */
    model_wave[i].elapsed=0;
    float alpha=0;memcpy((void*)(GB+model+344),&alpha,4);
    source_wave_pose(i,1);
    if(log_line)log_line("[WaterModels] wave kind=%u clip=%u object=%08x xyz=(%.1f,%.1f,%.1f) scale=%.3f native_material_animation=1\n",
        kind,u16(ab.actor+0x4b4),model,f32(model+64),f32(model+68),f32(model+72),scale);
}
static void source_wave_begin(void) {source_wave_kind_begin(1);}
static void source_model040_begin(void) {
    /* 20D66F4 ->234483C(kind0), emitted on every active source206
     * update18..98. Constructor scale1, life5; the stale f1 is ignored. */
    unsigned i=0;while(i<16 && model040[i].model)i++;
    if(i==16){model_failures++;return;}
    float scale=1.8f+.1f*(float)(source_model_random()&3u);
    uint32_t angle[3]={0,0,(u32(ab.record+88)+source_model_random())&65535u};
    uint32_t model=source_model_create(2,NULL,angle,scale,ab.actor);
    if(!model){model_failures++;return;}
    model040[i].model=model;model040[i].remaining=5;model040[i].elapsed=0;
    model040[i].kind=0;
}
static void source_turn_model_begin(void) {
    /* Source42 kind5 (2341CD8/2343534), not source35's world explosion.
     * Species69 selects em069_201, bone1, three-tick colour sequence;
     * caller scale5/6 multiplies1+.1*(random&3). One model, no expansion. */
    unsigned i=0;while(i<16 && model040[i].model)i++;
    if(i==16){model_failures++;return;}
    float scale=(5.f/6.f)*(1.f+.1f*(float)(source_model_random()&3u));
    uint32_t angle[3]={0,0,source_model_random()&65535u};
    uint32_t model=source_model_create(1,NULL,angle,scale,ab.actor);
    if(!model){model_failures++;return;}
    model040[i].model=model;model040[i].remaining=3;model040[i].elapsed=0;
    model040[i].kind=5;
}
static bool source_model201_begin(unsigned code,float scale,const float position[3],
                                   const uint32_t angles[3]) {
    unsigned i=0;while(i<8 && model201[i].active)i++;
    if(i==8){model_failures++;return false;}
    ab_model201_begin(&model201[i].rule,code,scale);
    uint32_t jitter[3];
    for(unsigned j=0;j<3;j++)jitter[j]=(angles[j]+source_model_random())&65535u;
    uint32_t model=source_model_create(1,position,jitter,model201[i].rule.base_scale,0);
    if(!model){model_failures++;return false;}
    model201[i].models[0]=model;model201[i].active=true;
    memcpy(model201[i].position,position,12);memcpy(model201[i].angles,angles,12);
    if(code==1)source_post_fx(1318,position);
    return true;
}
static void source_model200_attach(uint32_t shell) {
    for(unsigned i=0;i<16;i++)if(model200[i].shell==shell)return;
    for(unsigned i=0;i<16;i++)if(!model200[i].shell && !model200[i].trailing) {
        uint32_t model=source_model_create(0,NULL,NULL,1,shell);
        if(!model){model_failures++;return;}
        model200[i].shell=shell;model200[i].ref=read32(shell+4972);
        model200[i].model=model;
        float position[3];memcpy(position,(void*)(GB+shell+64),12);
        /* 27BF6A4: first set is two EFL wrappers (050/051), NOT two
         * uModels. Additional set is one model200. Keep their separate
         * transforms and phase2; the old combined EFL cannot do this. */
        for(unsigned j=0;j<2;j++)model200[i].fx[j]=source_post_fx(1304+j,position);
        return;
    }
    model_failures++;
}
static void source_model200_step(uint32_t shell) {
    /* Called after native movement returns, with the bridge available.
     * 27CBD70 draws exactly three random low nibbles per source update.
     * Spin accumulators14/18/1C are NOT consumed by the47/48 transform. */
    source_model200_attach(shell);
    for(unsigned i=0;i<16;i++)if(model200[i].shell==shell) {
        float position[3],degrees[3];memcpy(position,(void*)(GB+shell+64),12);
        for(unsigned j=0;j<3;j++) {
            float scale=(j==2?1.5f:.5f)+.04f*(float)(source_model_random()&15u);
            memcpy((void*)(GB+model200[i].model+96+j*4),&scale,4);
            degrees[j]=(float)(uint16_t)u32(shell+4072+j*4)*(360.f/65536.f);
        }
        /* 27CB9F4 writes1 then1.5 to FIRST EFL only; the second stays1. */
        for(unsigned j=0;j<2;j++)source_fx_transform(model200[i].fx[j],position,degrees,j?1.f:1.5f);
        return;
    }
}
static void source_model200_end(uint32_t shell,bool keep_tail) {
    for(unsigned i=0;i<16;i++)if(model200[i].shell==shell) {
        uint32_t r=0;source_model_stop(model200[i].model);model200[i].model=0;
        if(source_fx_live(model200[i].fx[0]))invoke(0x32a400,model200[i].fx[0],1,0,0,&r);
        model200[i].fx[0]=0;
        if(source_fx_live(model200[i].fx[1]))
            invoke(0x32a400,model200[i].fx[1],keep_tail?0:1,0,0,&r);
        model200[i].shell=0;model200[i].ref=0;
        /* Source47 phase2 (27CE114) stops051 emission, holds its submitted
         * particles for25 source ticks, and does not move/query again. */
        if(keep_tail){model200[i].tail=25;model200[i].trailing=true;}
        else memset(&model200[i],0,sizeof model200[i]);
    }
}
static void source_models_tick(float dt,bool valid) {
    if(!valid){source_models_stop();return;}
    if(!(dt>0) || !isfinite(dt))return;
    for(unsigned i=0;i<8;i++)if(model_wave[i].model) {
        uint32_t model=model_wave[i].model;
        if(model_wave[i].ending || !source_model_live(model)) {
            source_model_stop(model);memset(&model_wave[i],0,sizeof model_wave[i]);continue;
        }
        if(model_wave[i].alpha_phase)model_wave[i].elapsed+=dt;
        else model_wave[i].alpha_phase=1;
        unsigned frame=(unsigned)model_wave[i].elapsed;
        unsigned alpha=model_wave[i].kind==2?
            wave_alpha_2[frame<55?frame:55]:wave_alpha_1[frame<20?frame:20];
        float opacity=(float)alpha/255.f;
        memcpy((void*)(GB+model+344),&opacity,4);
        if(model_wave[i].elapsed>=(model_wave[i].kind==2?55:20))model_wave[i].ending=true;
        model_wave[i].timer-=dt;
        if(model_wave[i].phase<2) {
            model_wave[i].scale+=(model_wave[i].phase?-.01f:.12f)*dt;
            if(model_wave[i].timer<0) {
                if(!model_wave[i].phase)model_wave[i].timer=14;
                model_wave[i].phase++;
            }
        }
        for(unsigned j=0;j<2;j++)memcpy((void*)(GB+model+96+4*j),&model_wave[i].scale,4);
        source_wave_pose(i,2);model_wave[i].angles[2]+=256;
    }
    for(unsigned i=0;i<16;i++)if(model040[i].model) {
        uint32_t model=model040[i].model,r=0;
        /* Source selects colour from the PRE-update elapsed time, then
         * subtracts the clock and retires strictly below zero. */
        const uint32_t colours[]={0xfffffef2u,0xffefce8eu,0xffb07239u,
                                  0xff854521u,0xff3a1812u,0};
        const uint32_t turn_colours[]={0xfffffef2u,0xffb07239u,0xff3a1812u,0};
        unsigned phase=(unsigned)model040[i].elapsed;
        model040[i].remaining-=dt;model040[i].elapsed+=dt;
        if(model040[i].remaining<0 || !source_model_live(model)) {
            source_model_stop(model);memset(&model040[i],0,sizeof model040[i]);continue;
        }
        put32(effect_scratch+448,model040[i].kind==5?
            turn_colours[phase<4?phase:3]:colours[phase<6?phase:5]);
        if(model040[i].kind==5) {
            float alpha=phase<3?1.f:0.f;
            memcpy((void*)(GB+model+344),&alpha,4);
        }
        invoke(0x72c08,model,effect_scratch+448,0,0,&r);
        if(model040[i].kind!=5) {
            float alpha=1;memcpy((void*)(GB+model+344),&alpha,4);
        }
    }
    for(unsigned i=0;i<16;i++)if(model200[i].trailing) {
        model200[i].tail-=dt;
        if(model200[i].tail<0) {
            uint32_t r=0;
            if(source_fx_live(model200[i].fx[1]))invoke(0x32a400,model200[i].fx[1],1,0,0,&r);
            memset(&model200[i],0,sizeof model200[i]);
        }
    }
    for(unsigned i=0;i<16;i++)if(model200[i].shell) {
        uint32_t shell=model200[i].shell;
        if(read32(shell)!=MAIN+0x17cb9f0 || read32(shell+4972)!=model200[i].ref ||
           (u8(shell+4)&254)==254 || ((read32(shell+12)&7u)-1u)>=2u) {
            source_model200_end(shell,false);
        }
    }
    for(unsigned i=0;i<8;i++)if(model201[i].active) {
        AbModel201 *rule=&model201[i].rule;int result=ab_model201_step(rule,dt);
        if(!result)continue;
        if(result<0) {
            for(unsigned j=0;j<2;j++)source_model_stop(model201[i].models[j]);
            memset(&model201[i],0,sizeof model201[i]);continue;
        }
        if(result==2) {
            uint32_t angles[3],r=0;
            for(unsigned j=0;j<3;j++) {
                r=source_model_random();angles[j]=(model201[i].angles[j]+r)&65535u;
            }
            uint32_t model=source_model_create(1,model201[i].position,angles,rule->base_scale,0);
            model201[i].models[1]=model;
            if(!model){model_failures++;}
            else for(unsigned j=0;j<3;j++) {
                r=source_model_random();
                float scale=rule->base_scale+.1f*(float)(r&3u);
                memcpy((void*)(GB+model+96+j*4),&scale,4);
            }
            if(rule->code==1)source_post_fx(1319,model201[i].position);
        }
        for(unsigned j=0;j<rule->count;j++) {
            uint32_t model=model201[i].models[j],r=0;
            if(!source_model_live(model))continue;
            put32(effect_scratch+448,ab_model201_colour(rule->phase[j]));
            invoke(0x72c08,model,effect_scratch+448,0,0,&r);
            /* Source model+154 -> GU model+158: whole-model alpha is
             * separate from the material colour (88E71C/491F80). */
            float alpha=rule->phase[j]<3?1.f:0.f;
            memcpy((void*)(GB+model+344),&alpha,4);
            for(unsigned axis=0;axis<3;axis++) {
                float scale=f32(model+96+axis*4)+.1f*dt;
                memcpy((void*)(GB+model+96+axis*4),&scale,4);
            }
            if(rule->phase[j]<4)rule->phase[j]++;
        }
    }
}
