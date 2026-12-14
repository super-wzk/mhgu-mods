/* JP96 bloom arithmetic through GU's existing filter textures/draws.
 * Only a tagged A033 filter takes the new shader branch; village and other
 * filters execute their original shader body. No global CTR toggle. */
#include <stdlib.h>
#include <stdio.h>
#include "water_bloom_programs.h"
#include "tainted_sun_shader.h"
#include "tainted_sun_programs.h"
#include "tainted_sun_rewrite.h"
#include "tainted_corrector_r42.h"
#include "tainted_water_response_r43.h"
#ifdef WATER_FOG_R72
#ifdef WATER_FOG_R73
#include "water_fog_table_r73.h"
#ifdef WATER_SCENE_R74
#include "water_fog_vertex_r74.h"
#endif
#else
#include "water_fog_shader_r72.h"
#endif
#endif
#ifdef WATER_SCENE_R48
#include "water_scene_bloom_inputs.h"
#endif
typedef uint32_t *(*WaterGlslCompile)(const char*,int,const char*,size_t*);
static WaterGlslCompile bloom_compile_original;
static void *bloom_compile_entry,*bloom_compile_trampoline;
static const uint8_t bloom_compile_prefix[15]={
    0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x58,0x4c,0x89,0xce,0x4c,0x89,0xc7};
static volatile LONG bloom_program_seen[sizeof water_bloom_programs/sizeof water_bloom_programs[0]];
/* Native draw scope, shared only by the nested passes on this render thread. */
static __thread struct {uint32_t object,ctx,constants,size,result;unsigned passes;} bloom_active;
static void bloom_put32(uint32_t a,uint32_t v) {
    memcpy((void*)(UINT64_C(0x10000000000)+a),&v,4);
}
static void water_bloom_pass(Cpu *c) {
#ifdef MHGU_GUEST_NRO
    original(c, MAIN + 0x8afc90);
    return;
#endif
    uint32_t ctx=c->r[0],lr=c->r[14];
    tainted_corrector_pass(c);
    if(bloom_active.object && ctx==bloom_active.ctx &&
       lr>=MAIN+0x8ca828 && lr<MAIN+0x8cc158) {
        if(!bloom_active.passes++) {
            bloom_active.constants=env_u32(ctx+6068);
            bloom_active.size=env_u32(ctx+6072);
        }
        /* Explicitly submit CB4 for EVERY adapted pass, including programs
         * whose native counterpart does not declare it. No stale binding. */
        bloom_put32(ctx+6068,bloom_active.constants);
        bloom_put32(ctx+6072,bloom_active.size);
        bloom_put32(ctx+340,env_u32(ctx+340)|1u);
        if(lr==MAIN+0x8cc130) {
            /* GU sums B1/B2/B3 INTO B0, hence its NULL tBlendMap. The 3U
             * three-level sum needs B0 too: use the existing A0 scratch as
             * destination, then let the outer native composite read A0.
             * Sampling B0 while rendering into B0 is a feedback loop. */
            uint32_t quarter=env_u32(bloom_active.object+80);
            uint32_t result=env_u32(bloom_active.object+64);
            Cpu target=*c;
            target.r[0]=ctx;
            target.r[1]=env_u32(env_u32(result+0x204));
            target.r[2]=0;target.r[3]=0;
            original(&target,MAIN+0x8814c0);
            bloom_put32(ctx+7180,quarter);
            bloom_put32(ctx+7184,env_u32(quarter+12)|0x99851000u);
            bloom_put32(ctx+340,env_u32(ctx+340)|3u);
            bloom_active.result=result;
        }
    }
    original(c,MAIN+0x8afc90);
    if(bloom_active.object && ctx==bloom_active.ctx && lr==MAIN+0x8cc130)
        bloom_put32(bloom_active.object+80,bloom_active.result);
}

#ifndef MHGU_GUEST_NRO
static char *water_bloom_rewrite(const char *src,unsigned *kind) {
    const char *names[]={"void hdr_guarded_main()","void hdr_game_main()","void main()"};
    const char *fn=NULL;
    for(unsigned i=0;i<3 && !fn;i++)fn=strstr(src,names[i]);
    if(!fn)return NULL;
    const char *begin=strchr(fn,'{'),*end=begin;
    if(!begin)return NULL;
    unsigned depth=0;
    do {if(*end=='{')depth++;else if(*end=='}')depth--;end++;}while(*end && depth);
    if(depth)return NULL;
    uint64_t h=UINT64_C(0xcbf29ce484222325);
    for(const char *p=begin;p<end;p++)h=(h^(unsigned char)*p)*UINT64_C(0x100000001b3);
    for(unsigned i=0;i<sizeof water_bloom_programs/sizeof water_bloom_programs[0];i++)if(h==water_bloom_programs[i].hash) {
        const char *decl=water_bloom_programs[i].declaration,*code=water_bloom_programs[i].injection;
        size_t n=strlen(src),nd=strlen(decl),nc=strlen(code),head=(size_t)(fn-src),middle=(size_t)(begin+1-fn);
        char *out=malloc(n+nd+nc+1);if(!out)return NULL;
        memcpy(out,src,head);memcpy(out+head,decl,nd);
        memcpy(out+head+nd,fn,middle);memcpy(out+head+nd+middle,code,nc);
        memcpy(out+head+nd+middle+nc,begin+1,n-(size_t)(begin+1-src)+1);
        *kind=i;return out;
    }
    return NULL;
}
static uint32_t *water_bloom_compile(const char *src,int stage,const char *name,size_t *words) {
    char *corrected=stage==1?tainted_corrector_rewrite(src):NULL;
    if(corrected){
        uint32_t *result=bloom_compile_original(corrected,stage,name,words);
        if(host_log)host_log("[TaintedCorrector] native_matrix_shader_adapted=%u private_draw_only=1\n",result!=NULL);
        free(corrected);return result;
    }
    unsigned sun_kind=0;char *sun=stage==1?tainted_sun_rewrite(src,&sun_kind):NULL;
    if(sun){
        uint32_t *result=bloom_compile_original(sun,stage,name,words);
        if(host_log)host_log("[TaintedSun] native_image_plane_shader=%u compiled=%u\n",sun_kind,result!=NULL);
        free(sun);return result;
    }
    unsigned kind=0;char *revised=stage==1?water_bloom_rewrite(src,&kind):NULL;
    char *water=stage==1?tainted_water_response_rewrite(src):tainted_water_vertex_rewrite(src);
    if(water){free(revised);revised=water;}
#ifdef WATER_FOG_R72
    unsigned fog_changes=0;
#ifdef WATER_FOG_R73
    char *fog=stage==1?water_fog_table_rewrite(revised?revised:src,&fog_changes):NULL;
    if(stage==1 && !fog)fog=water_fog_linear_rewrite(revised?revised:src,&fog_changes);
#ifdef WATER_SCENE_R74
    if(stage==0)fog=water_fog_vertex_rewrite(revised?revised:src,&fog_changes);
#endif
#else
    char *fog=stage==1?water_fog_rewrite(revised?revised:src,&fog_changes):NULL;
#endif
    if(fog) {
        uint32_t *result=bloom_compile_original(fog,stage,name,words);
        if(water && host_log)host_log("[TaintedWater] source_tev_fresnel_stage=%d fog_sites=%u compiled=%u revision=T002-r43\n",stage,fog_changes,result!=NULL);
        static LONG samples[2];
        if(InterlockedIncrement(&samples[stage==1])<=3 && host_log)
            host_log("[WaterFog] shader_adapted stage=%d sites=%u compiled=%u private_marker_only=1\n",stage,fog_changes,result!=NULL);
        free(fog);free(revised);return result;
    }
#endif
    uint32_t *result=bloom_compile_original(revised?revised:src,stage,name,words);
    if(water && host_log)host_log("[TaintedWater] source_tev_fresnel_stage=%d compiled=%u revision=T002-r43\n",stage,result!=NULL);
    if(revised && !water) {
        if(InterlockedIncrement(&bloom_program_seen[kind])==1 && host_log)
            host_log("[WaterBloom] source program=%s compiled=%u tagged_filter_only=1\n",water_bloom_programs[kind].name,result!=NULL);
    }
    free(revised);
    return result;
}
static void bloom_jump(uint8_t *at,const void *to) {
    const uint8_t op[6]={0xff,0x25,0,0,0,0};memcpy(at,op,6);memcpy(at+6,&to,8);
}
static bool water_bloom_compiler_install(HMODULE exe) {
    bloom_compile_entry=(void*)GetProcAddress(exe,"vk_glsl_to_spirv");
    if(!bloom_compile_entry || memcmp(bloom_compile_entry,bloom_compile_prefix,15))return false;
    /* Entire pinned prologue: pushes, sub rsp, two register moves. It has no
     * RIP-relative operand or branch needing relocation. */
    uint8_t *t=VirtualAlloc(NULL,29,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!t)return false;
    memcpy(t,bloom_compile_prefix,15);bloom_jump(t+15,(uint8_t*)bloom_compile_entry+15);
    DWORD prev;
    if(!VirtualProtect(t,29,PAGE_EXECUTE_READ,&prev)) {VirtualFree(t,0,MEM_RELEASE);return false;}
    FlushInstructionCache(GetCurrentProcess(),t,29);
    if(!VirtualProtect(bloom_compile_entry,15,PAGE_EXECUTE_READWRITE,&prev)) {VirtualFree(t,0,MEM_RELEASE);return false;}
    bloom_compile_trampoline=t;bloom_compile_original=(WaterGlslCompile)t;
    bloom_jump(bloom_compile_entry,(void*)water_bloom_compile);((uint8_t*)bloom_compile_entry)[14]=0x90;
    DWORD ignored;VirtualProtect(bloom_compile_entry,15,prev,&ignored);
    FlushInstructionCache(GetCurrentProcess(),bloom_compile_entry,15);
    return true;
}
static void water_bloom_compiler_stop(void) {
    if(!bloom_compile_trampoline)return;
    DWORD prev,ignored;
    if(VirtualProtect(bloom_compile_entry,15,PAGE_EXECUTE_READWRITE,&prev)) {
        memcpy(bloom_compile_entry,bloom_compile_prefix,15);
        VirtualProtect(bloom_compile_entry,15,prev,&ignored);
        FlushInstructionCache(GetCurrentProcess(),bloom_compile_entry,15);
        VirtualFree(bloom_compile_trampoline,0,MEM_RELEASE);bloom_compile_trampoline=NULL;
    }
}
#else
static bool water_bloom_compiler_install(HMODULE exe){(void)exe;return true;}
static void water_bloom_compiler_stop(void){}
#endif
static void water_bloom_draw(Cpu *c) {
#ifdef MHGU_GUEST_NRO
    original(c, MAIN + 0x8c9c98);
    return;
#endif
    uint32_t object=c->r[0],ctx=c->r[1];
    if(!env_private()) {original(c,MAIN+0x8c9c98);return;}
    /* Preserve native 8C9C9C..8C9CA4 before reading the scene input. */
    uint32_t engine=env_u32(ctx+0x1e0);
    if(!engine) {original(c,MAIN+0x8c9c98);return;}
#ifdef TAINTED_VISUAL_R10
    if(env_u32(object+52)==27000){
        bool scene=false;
        for(unsigned i=0;i<4;i++){
            const float *v=water_scene_bloom_inputs[i];
            if(env_f32(object+116)==v[3] && !memcmp((void*)(UINT64_C(0x10000000000)+object+96),v,12))scene=true;
        }
        TaintedView view=tainted_view();
        if(scene && view.area<2){
            const float *v=water_scene_bloom_inputs[view.area*2+view.water];
            env_put(object+96,v,12);env_putf(object+116,v[3]);
        }
    }
#endif
#ifdef WATER_SCENE_R48
    /* The native global filter and effect-owned filters also call this entry.
     * Only the authored private scene's priority AND source parameters select
     * the 3U adapter. The r47 log's threshold .9 belongs to neither source row. */
    unsigned source_row=4;
    if(env_u32(object+52)==27000)for(unsigned i=0;i<4;i++) {
        const float *v=water_scene_bloom_inputs[i];
        if(env_f32(object+116)==v[3] &&
           !memcmp((void*)(UINT64_C(0x10000000000)+object+96),v,12)) {source_row=i;break;}
    }
    if(source_row==4) {
#ifdef WATER_SKIP_HOST_BLOOM_R55
        /* Recorded GU host filter, not the authored 3U scene bloom.
         * Its native extraction divides the composited scene by alpha. */
        if(env_u32(object+52)==27000 && env_f32(object+116)==.9f &&
           fabsf(env_f32(object+96)-.56f)<.000001f &&
           fabsf(env_f32(object+100)-.635528f)<.000001f &&
           fabsf(env_f32(object+104)-.64f)<.000001f) {
            static uint32_t skipped_object;
            if(host_log && skipped_object!=object) {
                skipped_object=object;
                host_log("[WaterBloom] host-filter-skipped object=%08x priority=27000 threshold=0.9 rgb=(%.6f,%.6f,%.6f) r54_single_variable=1\n",
                    object,env_f32(object+96),env_f32(object+100),env_f32(object+104));
            }
            return;
        }
#endif
        static unsigned other_samples;
        if(host_log && other_samples++<2)host_log("[WaterBloom] native-filter object=%08x priority=%u threshold=%.6f rgb=(%.6f,%.6f,%.6f) adapter=0\n",
            object,env_u32(object+52),env_f32(object+116),env_f32(object+96),env_f32(object+100),env_f32(object+104));
        original(c,MAIN+0x8c9c98);return;
    }
#endif
/* Diagnostic builds change only these three scene effects. Native host bloom
 * suppression above remains active in every group. */
#if defined(TAINTED_ENV_ABLATION) && TAINTED_ENV_ABLATION != 1 && TAINTED_ENV_ABLATION != 4 && TAINTED_ENV_ABLATION != 9
    return;
#endif
    /* r41 ends the land-only ablation. The current scene object's authored
     * land/water selector above chooses its original colour and threshold. */
    unsigned w=(env_u32(ctx+204)-env_u32(ctx+196))/4;
    unsigned h=(env_u32(ctx+208)-env_u32(ctx+200))/4;
    if(!w || !h || w>2047 || h>1023) {original(c,MAIN+0x8c9c98);return;}
    uint8_t *p=(uint8_t*)(UINT64_C(0x10000000000)+object);
    uint32_t old_threshold;float old_colour[3];uint8_t old_legacy=p[190],old_cone=p[189];
    memcpy(&old_threshold,p+116,4);memcpy(old_colour,p+96,12);
    float threshold;memcpy(&threshold,&old_threshold,4);
    unsigned q=threshold<=0?0:threshold>=1?255:(unsigned)(threshold*255.f);
    uint32_t tag=0xe0000000u|(w<<18)|(h<<8)|q;
    memcpy(p+116,&tag,4);p[190]=1;p[189]=0;
    for(unsigned i=0;i<3;i++) {
        float colour=old_colour[i]>=1?1.f:(float)(unsigned)(old_colour[i]*255.f)/255.f;
#ifdef TAINTED_LOW_BLOOM_R49
        /* User visual option: reduce only this private scene composite.
         * Source selection uses unmodified authored values above. */
        colour*=.5f;
#endif
        memcpy(p+96+4*i,&colour,4);
    }
    /* Legacy uses the additive destination, matching the source direct
     * composite; the modern branch first copies/encodes that destination. */
    uint32_t old_quarter=env_u32(object+80);
    uint32_t old_constants=env_u32(ctx+6068),old_size=env_u32(ctx+6072);
    bloom_active.object=object;bloom_active.ctx=ctx;bloom_active.passes=0;
    bloom_active.result=0;
    original(c,MAIN+0x8c9c98);
    unsigned passes=bloom_active.passes;
    bloom_active.object=0;
    bloom_put32(object+80,old_quarter);
    /* The ordinary copy program is also used outside bloom. Native filter
     * pop restores only ctx+AC..204, not CB4 at +17B4. Restore its binding
     * without modifying arena constants already referenced by queued draws. */
    bloom_put32(ctx+6068,old_constants);bloom_put32(ctx+6072,old_size);
    bloom_put32(ctx+340,env_u32(ctx+340)|1u);
    memcpy(p+116,&old_threshold,4);memcpy(p+96,old_colour,12);p[190]=old_legacy;p[189]=old_cone;
#ifdef WATER_SCENE_R48
    static uint32_t sampled_objects[4];
    if(host_log && sampled_objects[source_row]!=object) {
        sampled_objects[source_row]=object;
        host_log("[WaterBloom] source-filter object=%08x parameter_row=%u priority=%u threshold=%.6f rgb=(%.6f,%.6f,%.6f) tag=%08x first_level=%ux%u legacy_add=1 levels=quarter,eighth,sixteenth explicit_cb4_passes=%u sum_input=%08x sum_output=%08x feedback_loop_removed=1 input=native_quarter hdr_producer_decode=rgba_actual_factors revision=T002-r27 source_map=m14d copy_reduction_adapted=1 cb4_restored=1\n",
            object,source_row,env_u32(object+52),threshold,old_colour[0],old_colour[1],old_colour[2],tag,w,h,passes,old_quarter,bloom_active.result);
    }
#else
    static unsigned samples;
    if(host_log && samples++<2)host_log("[WaterBloom] source-filter tag=%08x first_level=%ux%u threshold8=%u legacy_add=1 passes=%u\n",tag,w,h,q,passes);
#endif
}
