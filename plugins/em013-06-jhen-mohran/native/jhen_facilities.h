/* P06. Task-scoped native GU facilities, JP96 shell017 rows0/3 and clocks.
 * Request constructors/factory, streaming, interaction and hit history stay GU. */
#pragma once
#include "jhen_facility_source_gen.h"
#include "jhen_facility_layout_gen.h"
#include "jhen_facility_showdown_gen.h"

enum { JHEN_SHOWDOWN_DRAGON_MODEL = 4, JHEN_SHOWDOWN_DRAGON_HIT = 5,
       JHEN_SHOWDOWN_GONG_MODEL = 6, JHEN_SHOWDOWN_GONG_HIT = 7, JHEN_FACILITY_PARTS = 8 };
static const float jhen_showdown_gong_switch[3] = {9958.f, 290.f, 550.f};
/* JP96 02354104, group 5 of the second ship at 10257C10. */
static const float jhen_showdown_gong_base[3] = {9872.f, 463.f, 1409.f};
static const float jhen_showdown_dragon_switch[3] = {9958.f, 511.f, -1422.f};
static const float jhen_showdown_dragon_base[3] = {9686.f, 41.f, -913.f};
static struct {
    uint32_t manager,root,req[JHEN_FACILITY_PARTS],obj[JHEN_FACILITY_PARTS],local,ballista_scope,model;
    uint32_t fx_resource,fx_bank,audio,scratch,ballista_model[4];
    uint32_t ballista_bound[16], ballista_mask;
    struct { uint32_t base,source_id,area; float local[3],height; } anchor[8];
    struct {float pos[3],radius,height;} cannon[2][2];
    uint16_t rope_state;
    uint8_t hit_samples[3],dh_winner;
    bool seen_binding;
    uint8_t feedback, area;
    uint8_t ready,ballista_lookup,pulses;
    bool firing,gong,damage_scope,damage_consumed;
    uint8_t contacts;
    uint16_t contact_count[5];
    float elapsed;
} g_facility;
/* JP96 2193884 -> 21229A8: map6 events7/8. Independent of de059.
 * Native stack acceptance owns the camera; never pop a foreign top layer. */
static struct {
    uint32_t camera,level,hunter;
    uint8_t area,lcm;
    uint32_t owner;
    bool pending,owned,applying,retire;
    float clock,record[16];
} g_facility_camera;
static uint32_t jhen_facility_resource(Cpu *cpu,const char *path,uint32_t dti,uint32_t *slot) {
    uint32_t rm=read32(MAIN+0x2126A64u);
    if(!*slot && rm && g_cam_scratch_guest) {
        write_bytes(g_cam_scratch_guest+256u,path,strlen(path)+1);
        uint32_t fn=read32(read32(rm)+48u);
        if(fn>=MAIN)guest_invoke4(cpu,fn-MAIN,rm,dti,g_cam_scratch_guest+256u,1,slot);
    }
    return *slot && (read8(*slot+0x50u)&0x51u)==1u?*slot:0;
}
static void jhen_facility_feedback_prepare(Cpu *cpu) {
    uint32_t r=0,effects=read32(MAIN+0x188A0D4u);
    if(jhen_facility_resource(cpu,"jhen\\facility\\fx",MAIN+0x1889FDCu,&g_facility.fx_resource) &&
       effects && !g_facility.fx_bank)
        guest_invoke4(cpu,0x3268D8u,effects,g_facility.fx_resource,0,0,&g_facility.fx_bank);
    uint32_t dti=0;
    if(guest_invoke4(cpu,RVA_SRQR_TYPE_INFO,0,0,0,0,&dti) && dti)
        jhen_facility_resource(cpu,"jhen\\facility\\sound",dti,&g_facility.audio);
    (void)r;
}
static void jhen_facility_gong_feedback(Cpu *cpu,unsigned event) {
    jhen_facility_feedback_prepare(cpu);
    if(!g_facility.scratch)g_facility.scratch=alloc_guest(256u);
    bool showdown = g_facility.area == 2u;
    uint32_t req=g_facility.scratch,owner=g_facility.obj[showdown ? JHEN_SHOWDOWN_GONG_MODEL : 1u],r=0;
    /* 02357570 uses a separate sound and effect origin in each area. */
    static const float origins[2][3]={{0.f,850.f,1250.f},{9973.f,800.f,1320.f}};
    const float *pos = origins[showdown];
    if(req && owner && g_facility.fx_bank && guest_invoke4(cpu,0x40B10u,req,0,0,0,&r)) {
        write32(req+28,read32(req+28)|3u);write_bytes(req+192,pos,12);
        uint32_t fn=read32(read32(owner)+0x130u),ref=0;
        if(fn>=MAIN)guest_invoke4(cpu,fn-MAIN,owner,0,0,0,&ref);
        write32(req+208,ref);
        uint32_t args[]={owner,g_facility.fx_bank,2,1,req,0};
        guest_call(cpu,0x53B500u,args,6,NULL,0,&r);
        guest_invoke4(cpu,0x40B50u,req,0,0,0,&r);
    }
    if(event==0 && g_facility.audio && (read8(g_facility.audio+0x50u)&0x51u)==1u) {
        write_bytes(g_cam_scratch_guest+208u,pos,12);
        uint32_t args[]={read32(MAIN+0x1896F5Cu),11,g_facility.audio,55,owner,g_cam_scratch_guest+208u,owner};
        if(args[0])guest_call(cpu,RVA_SOUND_WORLD_PLAY,args,7,NULL,0,&r);
    }
}
static bool jhen_facility_camera_record_owned(void) {
    if(!g_facility_camera.owned)return false;
    uint32_t m=read32(MAIN+0x184D750u),c=g_facility_camera.camera;
    return m && read32(m+0x54u)==c &&
        read32(c+0x490u+0x39Cu)>=g_facility_camera.level &&
        memcmp((void*)(uintptr_t)(GB+c+0x490u+0x110u+64*g_facility_camera.level),
               g_facility_camera.record,64)==0;
}
static void jhen_facility_camera_release(Cpu *cpu) {
    if(jhen_facility_camera_record_owned() &&
       read32(g_facility_camera.camera+0x490u+0x39Cu)==g_facility_camera.level) {
        uint32_t args[]={g_facility_camera.camera+0x490u,0},r=0;float blend=1.f;
        guest_call(cpu,RVA_CAM_STACK_POP,args,2,&blend,1,&r);
    } else if(jhen_facility_camera_record_owned()) {
        /* A newer native event is on top. Retire our record only when exposed. */
        g_facility_camera.pending=false;g_facility_camera.retire=true;return;
    }
    memset(&g_facility_camera,0,sizeof(g_facility_camera));
}
static void jhen_apply_camera_quake(uint32_t camera);
static bool jhen_facility_camera_on_top(uint32_t camera) {
    return g_facility_camera.camera==camera && jhen_facility_camera_record_owned() &&
           read32(camera+0x490u+0x39Cu)==g_facility_camera.level;
}
typedef struct JhenFacilityCamKey { int time; float fov, roll, eye[3], target[3]; } JhenFacilityCamKey;
/* Exact 3U 0x227E184 -> 0x227D134 4096-bin roll-to-up camera record (dire_intro.h:255-272). */
static void jhen_facility_camera_record(const JhenFacilityCamKey *p, float out[16]) {
    memset(out, 0, 64u);
    out[0] = p->fov;
    memcpy(out + 4, p->eye, 12u);
    memcpy(out + 8, p->target, 12u);
    float radians = -(p->roll * 0.01745329424738884f);
    float biased = fmaf(radians, 651.8986206054688f, 12582912.0f);
    uint32_t bits = 0u;
    memcpy(&bits, &biased, 4u);
    float angle = (float)(bits & 4095u) * 0.0015339807878856412f;
    float s = sinf(angle), c = cosf(angle), z[3], right[3], up[3];
    for (unsigned i = 0u; i < 3u; i++) z[i] = p->eye[i] - p->target[i];
    float len = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len > 1e-6f) {
        for (unsigned i = 0u; i < 3u; i++) z[i] /= len;
    } else {
        z[0] = 0.0f; z[1] = 0.0f; z[2] = 1.0f;
    }
    float xz_len = sqrtf(z[0] * z[0] + z[2] * z[2]);
    if (xz_len > 1e-6f) {
        right[0] = z[2] / xz_len; right[1] = 0.0f; right[2] = -z[0] / xz_len;
    } else {
        right[0] = 1.0f; right[1] = 0.0f; right[2] = 0.0f;
    }
    up[0] = z[1] * right[2];
    up[1] = z[2] * right[0] - z[0] * right[2];
    up[2] = -z[1] * right[0];
    for (unsigned i = 0u; i < 3u; i++) out[12u + i] = fmaf(right[i], s, up[i] * c);
}

static uint32_t jhen_facility_local(Cpu *cpu);
#include "dahren_camera_keys.h"
/* Independent key intervals. Use normalized shortest-arc blending for
 * the orientation before converting it to the camera stack's up vector. */
static void dh_camera_curve(DhCamCurve track,float t,float out[4],bool rotation) {
    unsigned l=0,h=track.count;
    while (l+1<h) {
        unsigned m=(l+h)/2;
        if (track.keys[m].frame<=t) l=m;else h=m;
    }
    const DhCamKey *a=track.keys+l,*b=h<track.count?track.keys+h:a;
    float w=a==b?0:(t-a->frame)/(b->frame-a->frame);
    float sign=1;
    if (rotation) {
        float dot=0;
        for (unsigned i=0;i<4;i++) dot+=a->v[i]*b->v[i];
        if (dot<0) sign=-1;
    }
    for (unsigned i=0;i<4;i++) out[i]=a->v[i]+w*(sign*b->v[i]-a->v[i]);
}
static unsigned dh_camera_index(unsigned slot) {
    return slot<=3 ? slot-1 : slot-5; /* slay 1..3, combat 8..11 */
}
static void dh_camera_sample(unsigned slot,float t,float out[16]) {
    const DhCamCurve *k=dh_camera_keys[dh_camera_index(slot)].tracks;
    float q[4],fov[4];
    dh_camera_curve(k[0],t,out+4,false);
    dh_camera_curve(k[1],t,out+8,false);
    dh_camera_curve(k[2],t,q,true);
    dh_camera_curve(k[3],t,fov,false);
    float x=q[0],y=q[1],z=q[2],w=q[3],s=2.f/(x*x+y*y+z*z+w*w);
    out[0]=fov[0];
    out[12]=s*(x*y-z*w);
    out[13]=1.f-s*(x*x+z*z);
    out[14]=s*(y*z+x*w);
    out[15]=0;
    if (slot<=3) {
        /* C04C0C: group 0 uses the slain monster as its origin.
         * The up vector rotates, but is never translated. */
        for (unsigned i=4;i<=12;i+=4) {
            float v[3];
            jhen_rotate_root_delta_yaw(out+i,g_jhen.yaw_u16,v);
            for (unsigned k=0;k<3;k++)
                out[i+k]=v[k]+(i==12?0.f:g_jhen.pos[k]);
        }
    }
}
static void dh_slay_camera(Cpu *cpu) {
    /* Only called on the single accepted 11/0 (0335) of the sole target. */
    if (g_facility_camera.owned || g_facility_camera.pending)
        jhen_facility_camera_release(cpu);
    if (g_facility_camera.owned || !g_cam_scratch_guest || !is_dahren_quest()) return;
    uint32_t quest=read32(MAIN+0x188AD90u);
    if (!quest || read32(quest+0xe0)!=DAHREN_QUEST ||
        (read8(quest+0x50)!=2 && !read8(quest+0x5c))) return;
    uint32_t p=jhen_facility_local(cpu);
    if (!p || read8(p+4180)!=g_jhen.area || read8(g_jhen.actor_va+4180)!=g_jhen.area) return;
    g_facility_camera.hunter=p;
    g_facility_camera.area=g_jhen.area;
    g_facility_camera.lcm=1;
    g_facility_camera.owner=g_jhen.actor_va;
    g_facility_camera.pending=true;
}
static void dh_camera_accept(Cpu *cpu,const JhenState *s) {
    /* 926540 before slot 47. Never cancel a facility shot here. */
    unsigned cat=s->action_cat,id=s->action_id;
    if ((cat==10 || cat==11) && g_facility_camera.lcm)
        jhen_facility_camera_release(cpu);
    if ((cat!=3 && !(cat==10 && id==141)) || !dh_owned() ||
        g_facility_camera.pending || g_facility_camera.owned || !g_cam_scratch_guest) return;
    uint32_t p=jhen_facility_local(cpu);
    bool same=p && read8(p+4180)==s->area && read8(s->actor_va+4180)==s->area;
    unsigned slot=dahren_4u_camera7(cat,id,same,0,false,s->pos[0]);
    if (!slot) return;
    g_facility_camera.hunter=p;
    g_facility_camera.area=s->area;
    g_facility_camera.lcm=slot;
    g_facility_camera.owner=s->actor_va;
    g_facility_camera.pending=true;
}
static void jhen_facility_camera_tick(Cpu *cpu,uint32_t camera) {
    unsigned slot=g_facility_camera.lcm;
    bool slay=slot && slot<=3;
    bool valid=is_jhen_quest() && g_jhen_active &&
        g_jhen.result==(slay?JHEN_RESULT_SLAY:JHEN_RESULT_ACTIVE) &&
        g_jhen.area==g_facility_camera.area && g_facility_camera.hunter &&
        read8(g_facility_camera.hunter+0x1054u)==g_facility_camera.area;
    if (slot) valid=valid && !g_jhen.phase2_loading && !g_jhen.phase2_transfer_requested &&
        g_facility_camera.owner==jhen_instance && jhen_instance==g_jhen.actor_va &&
        (slay ? (g_jhen.is_dahren && is_jhen_host_candidate(jhen_instance) &&
                 g_death_handed_off && g_jhen.action_cat==11) : dh_owned()) &&
        read8(jhen_instance+4180)==g_facility_camera.area;
    /* EMD group 0: 1,2,3. Carry fractional overrun across the original
     * 200/220/381 tick boundaries using one accepted GU stack record. */
    while (valid && slay && slot<3 && g_facility_camera.clock>=dh_camera_keys[slot-1].end+1.f) {
        g_facility_camera.clock-=dh_camera_keys[slot-1].end+1.f;
        g_facility_camera.lcm=++slot;
    }
    bool done=slay ? g_facility_camera.clock>=dh_camera_keys[2].end+1.f :
              slot ? g_facility_camera.clock>dh_camera_keys[dh_camera_index(slot)].end :
                     g_facility_camera.clock>=400.f;
    if(g_facility_camera.owned && (!valid || !jhen_facility_camera_record_owned() ||
       g_facility_camera.retire || done)) {jhen_facility_camera_release(cpu);return;}
    if(!valid){if (g_facility_camera.pending) jhen_facility_camera_release(cpu);return;}
    uint32_t m=read32(MAIN+0x184D750u),stack=camera+0x490u,r=0;
    if(!m || read32(m+0x54u)!=camera)return;
    if(g_facility_camera.pending) {
        if(read8(camera+0x9B8u) || intro_cam_still_owned() ||
           read32(camera+0x85Cu)!=g_facility_camera.hunter) {
            if (slot) jhen_facility_camera_release(cpu);
            return;
        }
        if (slot) dh_camera_sample(slot,0,g_facility_camera.record);
        else {
            JhenFacilityCamKey key={0};key.fov=9102.f*(360.f/65536.f);
            const float eye1[]={-1750.f,1301.f,478.f},target1[]={-1545.f,1269.f,69.f};
            const float eye2[]={5018.f,1926.f,-3571.f},target2[]={5308.f,1826.f,-3231.f};
            memcpy(key.eye,g_facility_camera.area==1?eye1:eye2,12);
            memcpy(key.target,g_facility_camera.area==1?target1:target2,12);
            jhen_facility_camera_record(&key,g_facility_camera.record);
        }
        write_bytes(g_cam_scratch_guest,g_facility_camera.record,64);
        uint32_t args[]={stack,g_cam_scratch_guest,0};float blend=1.f;
        if(guest_call(cpu,RVA_CAM_STACK_PUSH,args,3,&blend,1,&r) && r) {
            g_facility_camera.pending=false;g_facility_camera.owned=true;
            g_facility_camera.camera=camera;g_facility_camera.level=read32(stack+0x39Cu);
            /*162A8 copies selected record fields and preserves padding.
             * Identify the record it ACTUALLY produced, not the input padding. */
            memcpy(g_facility_camera.record,(void*)(uintptr_t)(GB+stack+0x110u+64*g_facility_camera.level),64);
            g_facility_camera.clock=0.f;
        } else {jhen_facility_camera_release(cpu);return;}
    }
    if(!jhen_facility_camera_record_owned() || g_facility_camera.camera!=camera)return;
    if(read32(stack+0x39Cu)==g_facility_camera.level) {
        if (slot) {
            /* Update only our live top, preserving 162A8 padding in the
             * byte-for-byte owner record. No extra push on later samples. */
            dh_camera_sample(slot,g_facility_camera.clock,g_facility_camera.record);
            write_bytes(stack+0x110+64*g_facility_camera.level,g_facility_camera.record,64);
        }
        g_facility_camera.applying=true;
        bool ok=guest_invoke4(cpu,RVA_CAM_APPLY,stack,camera,0,0,&r);
        g_facility_camera.applying=false;
        if(!ok){jhen_facility_camera_release(cpu);return;}
        /* The late 149C0 pass replaces both eye and target. */
        jhen_apply_camera_quake(camera);
    }
    uint32_t frame=read32(MAIN+0x2126764u);
    if(frame && (read32(frame+96u) || !read8(frame+100u))) {
        float step=readf32(frame+104u)*(slot?1.f:.5f);
        if(isfinite(step) && step>0)g_facility_camera.clock+=step;
    }
}
static void jhen_facility_close(Cpu *cpu) {
    jhen_facility_camera_release(cpu);
    uint32_t r=0,effects=read32(MAIN+0x188A0D4u);
    if(g_facility.fx_bank && effects)
        guest_invoke4(cpu,0x326C78u,effects,g_facility.fx_bank,0,0,&r);
    uint32_t resources[]={g_facility.model,g_facility.fx_resource,g_facility.audio,g_facility.ballista_model[0],g_facility.ballista_model[1],g_facility.ballista_model[2],g_facility.ballista_model[3]};
    for(unsigned i=0;i<7;i++)if(resources[i])guest_invoke4(cpu,0x887660u,resources[i],0,0,0,&r);
    uint32_t scratch=g_facility.scratch;
    memset(&g_facility,0,sizeof(g_facility));g_facility.scratch=scratch;
}
static uint32_t jhen_facility_local(Cpu *cpu) {
    uint32_t pm=read32(MAIN+0x1885B58u),p=0;
    if(pm)guest_invoke4(cpu,RVA_GET_LOCAL_HUNTER,pm,0,0,0,&p);
    return p;
}
/* Apply the same GU model world pose used by 9C3FAC. Source positions
 * include the rest translation (0,250,0). Never transform a prior sample. */
static void dh_to_world(const DahrenDeckView *v,const float rest[3],float out[3]) {
    uint32_t m=v->model;
    float x=rest[0],y=rest[1]-250.f,z=rest[2];
    float i=readf32(m+80),j=readf32(m+84),k=readf32(m+88),w=readf32(m+92);
    float tx=2.f*(j*z-k*y),ty=2.f*(k*x-i*z),tz=2.f*(i*y-j*x);
    out[0]=readf32(m+64)+x+w*tx+j*tz-k*ty;
    out[1]=readf32(m+68)+y+w*ty+k*tx-i*tz;
    out[2]=readf32(m+72)+z+w*tz+i*ty-j*tx;
}

static void dh_sync_bases(void) {
    DahrenDeckView v;
    if (!dahren_deck_resolve(dh_live(),&v)) return;
    for (unsigned i=0;i<8;i++) {
        uint32_t base=g_facility.anchor[i].base;
        if (!base || g_facility.anchor[i].area!=1 ||
            base!=read32(g_facility.manager+792+4*i) || read8(base+4180)!=1) continue;
        float pos[3];
        dh_to_world(&v,g_facility.anchor[i].local,pos);
        write_bytes(base+64,pos,12); /* +5548 is already parented by 49406C */
    }
}

static bool jhen_facility_near(uint32_t p,bool gong) {
    if (p < 0x10000u) return false;
    unsigned area = read8(p + 0x1054u);
    if (area != 1u && area != 2u) return false;
    const float *point = gong ? (area == 2u ? jhen_showdown_gong_switch : jhen_facility_gong_pos) :
        (area == 2u ? jhen_showdown_dragon_switch : jhen_facility_dragonator_pos);
    float moved[3];
    if (g_jhen.is_dahren && area==1) {
        DahrenDeckView v;
        if (!dahren_deck_resolve(dh_live(),&v)) return false;
        const float rest[3]={0,gong?290.f:510.f,gong?550.f:-1422.f};
        dh_to_world(&v,rest,moved);
        point=moved;
    }
    float dx = readf32(p + 0x40u) - point[0], dz = readf32(p + 0x48u) - point[2];
    float radius = gong ? 150.f : 180.f;
    if (g_jhen.is_dahren && area==1)
        return dx*dx+dz*dz<=radius*radius && fabsf(readf32(p+68)-point[1])<=300.f;
    float height = 800.f;
    return dx * dx + dz * dz <= radius * radius &&
           (gong || fabsf(readf32(p + 0x44u) - point[1]) <= height);
}
/* The landing target selects a SIS number, never a nearest facility.
 * Only use the live point's radius to resolve the hunter's interaction. */
static bool dh_cannon_blocked(uint32_t p) {
    if (!g_jhen.is_dahren || p<0x10000u) return false;
    unsigned area=read8(p+4180);
    if (area!=1 && area!=2) return false;
    for (unsigned i=0;i<2;i++) {
        unsigned id=2+2*i;
        if (!dh_blocked(area,id)) continue;
        const float *pos=g_facility.cannon[area-1][i].pos;
        float radius=g_facility.cannon[area-1][i].radius,moved[3];
        if (!(radius>0)) continue;
        DahrenDeckView v;
        if (area==1 && dahren_deck_resolve(dh_live(),&v)) {
            dh_to_world(&v,pos,moved);
            pos=moved;
        }
        float dx=readf32(p+64)-pos[0],dz=readf32(p+72)-pos[2];
        if (dx*dx+dz*dz<=radius*radius &&
            fabsf(readf32(p+68)-pos[1])<=g_facility.cannon[area-1][i].height) return true;
    }
    return false;
}
static bool dh_bolt_blocked(uint32_t base,unsigned area) {
    if (base && g_jhen.is_dahren)
        for (unsigned i=0;i<8;i++)
            if (g_facility.anchor[i].base==base && g_facility.anchor[i].area==area)
                return dh_blocked(area,g_facility.anchor[i].source_id);
    return false;
}
static bool jhen_facility_ready(bool gong, unsigned area) {
    if (dh_blocked(area,gong?5:6)) return false;
    unsigned mask = area == 2u ? (gong ? 192u : 48u) : (gong ? 10u : 5u);
    return g_jhen_active && !g_jhen.phase2_loading && g_jhen.result==JHEN_RESULT_ACTIVE &&
        (g_facility.ready&mask)==mask && !g_facility.firing &&
        (gong?g_jhen.cd_gong:g_jhen.cd_dragonator)<=0.f;
}
static bool jhen_facility_prompt(Cpu *cpu,uint32_t *out) {
    if(!is_jhen_quest())return false;
    uint32_t p=jhen_facility_local(cpu);
    if(p<0x10000u)return false;
    *out=p;
    unsigned area = read8(p + 0x1054u);
    return (jhen_facility_near(p,false)&&jhen_facility_ready(false, area)) ||
        (jhen_facility_near(p,true)&&jhen_facility_ready(true, area));
}
static unsigned jhen_facility_index(uint32_t o) {
    for (unsigned i = 0; i < JHEN_FACILITY_PARTS; ++i)
        if (o && g_facility.obj[i] == o) return i;
    return JHEN_FACILITY_PARTS;
}
static void jhen_facility_destroyed(uint32_t o) {
    unsigned i=jhen_facility_index(o);
    if (i == JHEN_FACILITY_PARTS) return;
    unsigned area = i >= JHEN_SHOWDOWN_DRAGON_MODEL ? 2u : 1u;
    if (g_facility.firing && g_facility.area == area) {
        if (!g_facility_camera.lcm) g_facility_camera.clock = 400.f;
        g_facility.firing = false;
    }
    g_facility.obj[i] = 0;
    g_facility.req[i] = 0;
    g_facility.ready &= ~(1u << i);
}
static void jhen_facility_create_part(Cpu *cpu, uint32_t manager, unsigned i) {
    uint32_t request = 0, object = 0;
    if (g_facility.obj[i] || !guest_invoke4(cpu, 0x49298Cu, 0, 0, 0, 0, &request) || !request) return;
    g_facility.req[i] = request;
    write32(request + 12, g_facility.root);
    write32(request + 16, i);
    write8(request + 20, i >= JHEN_SHOWDOWN_DRAGON_MODEL ? 2u : 1u);
    guest_invoke4(cpu, 0x48C4F0u, manager, request, 0, 0, &object);
    g_facility.obj[i] = object;
    if (i < 2u) write32(g_facility.manager + 0x35Cu + 4 * i, object);
}

static void jhen_facility_create_parts(Cpu *cpu) {
    if (!g_facility.manager || !g_facility.root) return;
    uint32_t manager = read32(MAIN + 0x1892550u);
    if (!manager) return;
    if (jhen_facility_resource(cpu, "jhen\\facility\\ship_parts", MAIN + 0x21251C8u, &g_facility.model)) {
        jhen_facility_create_part(cpu, manager, 0);
        jhen_facility_create_part(cpu, manager, 1);
        jhen_facility_create_part(cpu, manager, JHEN_SHOWDOWN_DRAGON_MODEL);
        jhen_facility_create_part(cpu, manager, JHEN_SHOWDOWN_GONG_MODEL);
    }
    jhen_facility_create_part(cpu, manager, 2);
    jhen_facility_create_part(cpu, manager, 3);
    jhen_facility_create_part(cpu, manager, JHEN_SHOWDOWN_DRAGON_HIT);
    jhen_facility_create_part(cpu, manager, JHEN_SHOWDOWN_GONG_HIT);
}
static void hook_jhen_facility_map(Cpu *cpu) {
    uint32_t m=cpu->r[0],r=0;
    if(!is_jhen_quest()){call_prev_or_orig(cpu,73u);return;}
    jhen_status(5,73,m,read32(m+0x314u),read32(m+4u*227u),read32(m+4u*228u));
    jhen_facility_close(cpu);g_facility.manager=m;
    g_facility.root=read32(m+0x314u);
    uint32_t sm=read32(MAIN+0x1892550u);
    const uint32_t classes[]={404,405,28,29,31};
    if(sm && g_facility.root)for(unsigned i=0;i<5;i++)
        guest_invoke4(cpu,0x48C388u,sm,g_facility.root,classes[i],0,&r);
    call_prev_or_orig(cpu,73u);
    if(!sm || !g_facility.root)return;
    /* Map2 is not a native ballista stage. Traverse the ACTUAL loaded SIS
     * areas, as50249C does; create native requests with4937C8 (not allocator493864). */
    unsigned bi=0;
    for(unsigned area=1;area<=2;area++) {
        uint32_t info=read32(m+4*(226u+area));
        if(!info)continue;
        unsigned count=read32(info+0xA4u);
        for(unsigned j=0;j<count;j++) {
            uint32_t point=0;
            if(!guest_invoke4(cpu,0x4FC69Cu,info,j,0,0,&point) || !point)continue;
            if (read8(point+32)==4u && is_dahren_quest()) {
                unsigned id=read32(point+4);
                if (id==2 || id==4) {
                    unsigned side=id/2-1;
                    for (unsigned a=0;a<3;a++)
                        g_facility.cannon[area-1][side].pos[a]=readf32(point+16+4*a);
                    g_facility.cannon[area-1][side].radius=readf32(point+36);
                    g_facility.cannon[area-1][side].height=readf32(point+40);
                }
            }
            if (read8(point+32)!=3u) continue;
            uint32_t req=0,o=0;
            if(!guest_invoke4(cpu,0x4937C8u,0,0,0,0,&req) || !req)continue;
            write32(req+12,g_facility.root);write_bytes(req+16,(void*)(uintptr_t)(GB+point+16),12);
            uint32_t source_id=read32(point+4);
            bool dh=is_dahren_quest();
            write16(req+32,read16(point+34));write32(req+36,dh && source_id==3 ? 0 : source_id);
            write32(req+40,bi);write32(req+44,read32(point+36));write8(req+48,(uint8_t)area);
            guest_invoke4(cpu,0x48C4F0u,sm,req,0,0,&o);
            if (o && bi < 8u) {
                if (dh) {
                    g_facility.anchor[bi].base=o;
                    g_facility.anchor[bi].area=area;
                    g_facility.anchor[bi].source_id=source_id;
                    g_facility.anchor[bi].height=readf32(point+40);
                    for (unsigned a=0;a<3;a++) g_facility.anchor[bi].local[a]=readf32(point+16+4*a);
                }
                write32(m + 4u * (198u + bi++), o);
            }
        }
    }
    jhen_facility_create_parts(cpu);
    write32(m+0x36Cu,5u);
    jhen_facility_feedback_prepare(cpu);
    jhen_status(1,bi,g_facility.ready,m,sm,g_facility.root);
    if(host_log)host_log("[JhenFacility] map-created ballista=%u st003_parts=%u ready_mask=%u source=Stage6/type0+type3\n",bi,JHEN_FACILITY_PARTS,g_facility.ready);
}
static void hook_jhen_ballista_setup(Cpu *cpu) {
    if(!is_jhen_quest()){call_prev_or_orig(cpu,74u);return;}
    uint32_t previous=g_facility.ballista_scope;uint8_t index=g_facility.ballista_lookup;
    g_facility.ballista_scope=cpu->r[0];g_facility.ballista_lookup=0;
    call_prev_or_orig(cpu,74u);
    g_facility.ballista_scope=previous;g_facility.ballista_lookup=index;
}
/* m56.arc, base then upper for each side. Same retained cache lookup as
 * the area props. jhen_facility_close releases the four owned references. */
static uint32_t jhen_ballista_asset(unsigned index) {
    static const uint32_t crc[]={0x6d107fb0u,0x4d2476d2u,0x600666aau,0xb04b99b1u};
    uint32_t *slot=&g_facility.ballista_model[index];
    if(!*slot)*slot=jhen_cached_asset(crc[index],0x58a15856u);
    return *slot && (read8(*slot+0x50u)&0x51u)==1u ? *slot : 0;
}
static void jhen_facility_ballista_stream_tick(Cpu *cpu) {
    if(!g_facility.manager || read32(MAIN+0x18977A0u)!=g_facility.manager || !is_jhen_quest())return;
    /* 49406C constructs the upper once. Finish a delayed bind only on its
     * real actors. GU 8934FC tests the group of each private MOD mesh. */
    static const unsigned groups[]={3,1,4,2};
    uint32_t actors=0,bound=0;
    for(unsigned i=0;i<8;i++) {
        uint32_t base=read32(g_facility.manager+4u*(198u+i));
        if(!base)continue;
        uint32_t child=read32(base+1387u*4u),side=read32(base+5540u)==1u;
        for(unsigned part=0;part<2;part++) {
            uint32_t o=part?child:base,r=0,index=side*2+part,k=i*2+part;
            if(!o)continue;
            actors|=1u<<k;
            uint32_t model=jhen_ballista_asset(index);
            if(!model)continue;
            if(!read32(o+0xF0u)) {
                uint32_t fn=read32(read32(o)+88u);
                if(fn<MAIN || !guest_invoke4(cpu,fn-MAIN,o,model,0,0,&r) || read32(o+0xF0u)!=model)continue;
                write32(o+256u,4u);
                if(!part)write32(o+16u,read32(o+16u)|4u);
                else {
                    fn=read32(read32(o)+72u);
                    if(fn>=MAIN)guest_invoke4(cpu,fn-MAIN,o,base,0xFFFFFFFFu,0,&r);
                    const float pivot[]={0.f,105.f,75.f,0.f};write_bytes(o+0x40u,pivot,sizeof(pivot));
                }
                g_facility.ballista_bound[k]=0;
            }
            if(read32(o+0xF0u)!=model)continue;
            if(g_facility.ballista_bound[k]!=o) {
                write32(o+0x110u,read32(o+0x110u)|(1u<<groups[index]));
                g_facility.ballista_bound[k]=o;
            }
            bound|=1u<<k;
        }
    }
    if(g_facility.ballista_mask!=((actors<<16)|bound)) {
        g_facility.ballista_mask=(actors<<16)|bound;
        jhen_status(2,0,actors,bound,g_facility.ready,0);
    }
}
static void hook_jhen_facility_init(Cpu *cpu) {
    uint32_t o = cpu->r[0], req = cpu->r[1];
    unsigned i = JHEN_FACILITY_PARTS;
    if (is_jhen_quest())
        for (unsigned k = 0; k < JHEN_FACILITY_PARTS; ++k)
            if (req && req == g_facility.req[k]) i = k;
    if (i == JHEN_FACILITY_PARTS) {call_prev_or_orig(cpu,75u);return;}
    bool showdown = i >= JHEN_SHOWDOWN_DRAGON_MODEL;
    bool gong = i == 1u || i == 3u || i >= JHEN_SHOWDOWN_GONG_MODEL;
    bool visual = i < 2u || i == JHEN_SHOWDOWN_DRAGON_MODEL || i == JHEN_SHOWDOWN_GONG_MODEL;
    uint32_t r=0;bool ok=guest_invoke4(cpu,0x49A41Cu,o,req,0,0,&r)&&r==1;
    uint32_t vt=ok?read32(o):0,fn=vt?read32(vt+0xA4u):0;
    if(ok)ok=fn>=MAIN && guest_invoke4(cpu,fn-MAIN,o,showdown ? 2u : 1u,0,0,&r);
    if(ok && visual) {
        uint32_t rm=read32(MAIN+0x2126A64u),model=g_facility.model;
        if(!model && rm && g_cam_scratch_guest) {
            static const char path[]="jhen\\facility\\ship_parts";
            write_bytes(g_cam_scratch_guest+256u,path,sizeof(path));
            uint32_t method=read32(read32(rm)+48u);
            if(method>=MAIN)guest_invoke4(cpu,method-MAIN,rm,MAIN+0x21251C8u,g_cam_scratch_guest+256u,1,&model);
            g_facility.model=model;
        }
        ok=model && (read32(model+0x50u)&1u);
        if(ok) {
            fn=read32(vt+0x58u);
            ok=fn>=MAIN && guest_invoke4(cpu,fn-MAIN,o,model,0,0,&r);
            if(ok) {
                uint32_t mask[4]={gong ? 32u : 1u,0,0,0};
                write_bytes(o+0x110u,mask,sizeof(mask));
            }
        }
    }
    if(ok) {
        float p[3]={0.f,63.f,-1304.f};
        if(i==1 || i==3){p[0]=-88;p[1]=463;p[2]=1409;}
        if (showdown) memcpy(p, gong ? jhen_showdown_gong_base : jhen_showdown_dragon_base, sizeof(p));
        write_bytes(o+0x40,p,12);write_bytes(o+0x1000,p,12);
        float angle[3] = {visual && !gong ? 1729.f * (6.283185307f / 65536.f) : 0.f,
                          showdown && visual && !gong ? 18186.f * (6.283185307f / 65536.f) : 0.f, 0.f};
        write_bytes(o+0x15C0,angle,12);guest_invoke4(cpu,0x8A7DC4u,o,o+0x15C0,0,0,&r);
        write32(o+4,0);write32(o+0x100,4);
        guest_invoke4(cpu,0x4A2A50u,o,0,0,0,&r);
        g_facility.obj[i]=o;g_facility.ready|=1u<<i;
    }
    cpu->r[0]=ok?1:0;
}
static void jhen_facility_endpoints(uint32_t o) {
    unsigned i = jhen_facility_index(o);
    if (!is_jhen_quest() || (i != 2u && i != JHEN_SHOWDOWN_DRAGON_HIT)) return;
    bool showdown = i == JHEN_SHOWDOWN_DRAGON_HIT;
    const float (*endpoints)[6] = showdown ? jhen_dragon_showdown_endpoints : jhen_dragon_endpoints;
    float elapsed = g_facility.area == (showdown ? 2u : 1u) ? g_facility.elapsed : 0.f;
    float at=fminf(elapsed*2.f,(float)(JHEN_DRAGON_COLLISION_COUNT-1));unsigned j=(unsigned)at;
    for(unsigned k=0;k<6;k++) {
        float v=endpoints[j][k];
        if(j+1<JHEN_DRAGON_COLLISION_COUNT)v+=(endpoints[j+1][k]-v)*(at-j);
        writef32(o+(k<3?0x40:0x1000)+4*(k%3),v);
    }
}
static void hook_jhen_facility_motion(Cpu *cpu) {
    uint32_t o=cpu->r[0];unsigned i=jhen_facility_index(o);
    if (!is_jhen_quest() || i == JHEN_FACILITY_PARTS) {call_prev_or_orig(cpu,76u);return;}
    uint32_t r=0;
    bool showdown = i >= JHEN_SHOWDOWN_DRAGON_MODEL;
    bool firing = g_facility.firing && g_facility.area == (showdown ? 2u : 1u);
    if (i == 0u || i == JHEN_SHOWDOWN_DRAGON_MODEL) {
        /* Source235AF3C row0 base(0,63,-1304), pitch0x06C1. */
        float t=firing&&!g_facility.gong?g_facility.elapsed:0;
        float at=fminf(t*2.f,(float)(JHEN_DRAGON_VISIBLE_COUNT-1));unsigned j=(unsigned)at;
        float distance=jhen_dragon_visible[j];
        if(j+1<JHEN_DRAGON_VISIBLE_COUNT)distance+=(jhen_dragon_visible[j+1]-distance)*(at-j);
        float pitch=1729.f*(6.283185307f/65536.f);
        float yaw = showdown ? 18186.f * (6.283185307f / 65536.f) : 0.f;
        float x = showdown ? jhen_showdown_dragon_base[0] : 0.f;
        float y = showdown ? jhen_showdown_dragon_base[1] : 63.f;
        float z = showdown ? jhen_showdown_dragon_base[2] : -1304.f;
        writef32(o+0x40,x+sinf(yaw)*cosf(pitch)*distance);
        writef32(o+0x44,y-sinf(pitch)*distance);
        writef32(o+0x48,z+cosf(yaw)*cosf(pitch)*distance);
        guest_invoke4(cpu,0x8A7DC4u,o,o+0x15C0,0,0,&r);
    } else if(i==1 || i==JHEN_SHOWDOWN_GONG_MODEL) {
        float t=firing&&g_facility.gong?g_facility.elapsed:0;
        unsigned j=(unsigned)fminf(t,(float)(JHEN_GONG_VISIBLE_COUNT-1));
        float roll=jhen_gong_roll[j];
        if(j+1<JHEN_GONG_VISIBLE_COUNT)roll+=(jhen_gong_roll[j+1]-roll)*(t-j);
        writef32(o+0x15C8,roll*(6.283185307f/65536.f));
        guest_invoke4(cpu,0x8A7DC4u,o,o+0x15C0,0,0,&r);
    } else if (i == 2u || i == JHEN_SHOWDOWN_DRAGON_HIT) jhen_facility_endpoints(o);
    if (g_jhen.is_dahren && !showdown) {
        DahrenDeckView v;
        if (dahren_deck_resolve(dh_live(),&v)) {
            float rest[3],pos[3];
            for (unsigned end=0;end<(i>=2?2u:1u);++end) {
                unsigned addr=o+(end ? 0x1000u : 64u);
                if (i==1 || i==3) {rest[0]=-88;rest[1]=463;rest[2]=1409;}
                else for(unsigned a=0;a<3;a++)rest[a]=readf32(addr+4*a);
                dh_to_world(&v,rest,pos);
                write_bytes(addr,pos,12);
            }
        }
    }
    bool gong_hit = i == 3u || i == JHEN_SHOWDOWN_GONG_HIT;
    bool hit_part = i == 2u || gong_hit || i == JHEN_SHOWDOWN_DRAGON_HIT;
    if (hit_part && firing && gong_hit == g_facility.gong) {
        unsigned n=gong_hit?1u:4u;
        for(unsigned h=0;h<n;h++) {
            float when=gong_hit?49.f:jhen_dragon_hits[h];
            if(g_facility.elapsed<when || (g_facility.pulses&(1u<<h)))continue;
            uint32_t q=read32(o+0x136Cu),owner=q?read32(q+12):0;
            if(!q || !g_facility.local)break;
            write32(q+12,g_facility.local);
            uint32_t args[]={o,0,gong_hit?3u:2u,UINT32_MAX,2,8,0xFFFFu};float one=1.f;
            bool ok=guest_call(cpu,0x4A2790u,args,7,&one,1,&r);
            write32(q+12,owner);
            if(ok)g_facility.pulses|=1u<<h;
        }
        float end=gong_hit?59.f:JHEN_DRAGON_COLLISION_END;
        if(g_facility.elapsed>end)guest_invoke4(cpu,0x4A2A50u,o,0,0,0,&r);
    }
    cpu->r[0]=0;
}
static void hook_jhen_facility_ready(Cpu *cpu) {
    if(is_jhen_quest() && cpu->r[0]==g_facility.manager) {
        uint32_t p=jhen_facility_local(cpu);bool gong=jhen_facility_near(p,true);
        cpu->r[0]=jhen_facility_ready(gong, p >= 0x10000u ? read8(p + 0x1054u) : 0u);return;
    }
    call_prev_or_orig(cpu,77u);
}
static void hook_jhen_facility_fire(Cpu *cpu) {
    if(!is_jhen_quest() || cpu->r[0]!=g_facility.manager){call_prev_or_orig(cpu,78u);return;}
    uint32_t p=jhen_facility_local(cpu);bool gong=jhen_facility_near(p,true);
    unsigned area = p >= 0x10000u ? read8(p + 0x1054u) : 0u;
    if(jhen_facility_near(p,gong) && jhen_facility_ready(gong, area)) {
        g_facility.area = (uint8_t)area;
        g_facility.firing=true;g_facility.gong=gong;g_facility.elapsed=0;g_facility.pulses=0;g_facility.feedback=0;g_facility.local=p;
        if(gong)g_jhen.cd_gong=JHEN_CD_GONG_SEC;else {
            g_jhen.cd_dragonator=JHEN_CD_DRAGONATOR_SEC;
            jhen_facility_camera_release(cpu);
            if(!g_facility_camera.owned) {
                g_facility_camera.pending=true;g_facility_camera.hunter=p;
                g_facility_camera.area=read8(p+0x1054u);
            }
        }
        if(host_log)host_log("[JhenFacility] accepted type=%s cooldown=%.0f; reaction waits for native contact\n",gong?"gong":"dragonator",gong?g_jhen.cd_gong:g_jhen.cd_dragonator);
    }
    cpu->r[0]=0;
}
/* JP96 028C454C exempts 03FF from the single-shot debit. The GU
 * request and trajectory still come from the 2D9AD8 producer. */
volatile uint32_t jhen_binder_owner;
static void jhen_binder_notice(Cpu *cpu,uint32_t text) {
    uint32_t ticket=0;
    guest_invoke4(cpu,0x65DD68u,1u,text,0u,0u,&ticket);
}
static void hook_jhen_facility_clock(Cpu *cpu) {
    /* aMap02 vtable172F2CC+32 ->21AC is the real per-frame producer.
     * The former503C7C hook only runs on four special-stage wrappers. Map02's
     * original update is a no-op; never synthesize calls to another map. */
    call_prev_or_orig(cpu,79u);
    if(!is_jhen_quest() || !g_facility.manager ||
       read32(MAIN+0x18977A0u)!=g_facility.manager)return;
    /* Streaming completion is produced by the resource manager. A failed
     * constructor cannot retry itself after the factory destroys it. */
    if (g_facility.ready != (1u << JHEN_FACILITY_PARTS) - 1u) jhen_facility_create_parts(cpu);
    if(!g_facility.fx_bank || !g_facility.audio)jhen_facility_feedback_prepare(cpu);
    uint32_t frame=read32(MAIN+0x2126764u);
    if(!frame || (!read32(frame+96u) && read8(frame+100u)))return;
    if (g_jhen.is_dahren) { dh_ship_poll(cpu); dh_sync_bases(); }
    float step=readf32(frame+104u)*.5f;
    if (isfinite(step) && step > 0.f && g_jhen_active && g_jhen.result == JHEN_RESULT_ACTIVE) {
        float seconds = step / 30.f;
        if (g_jhen.cd_binder > 0.f) {
            g_jhen.cd_binder = fmaxf(0.f, g_jhen.cd_binder - seconds);
            if (g_jhen.cd_binder == 0.f && !g_jhen.phase2_loading)
                jhen_binder_notice(cpu,BINDER_READY_MARKER);
        }
        g_jhen.cd_dragonator = fmaxf(0.f, g_jhen.cd_dragonator - seconds);
        g_jhen.cd_gong = fmaxf(0.f, g_jhen.cd_gong - seconds);
    }
    if(isfinite(step) && step>0 && g_facility.firing) {
        g_facility.elapsed+=step;
        if(g_facility.gong)for(unsigned i=0;i<2;i++)
            if(g_facility.elapsed>=(i?52.f:48.f) && !(g_facility.feedback&(1u<<i))) {
                jhen_facility_gong_feedback(cpu,i);g_facility.feedback|=1u<<i;
            }
        if(g_facility.elapsed>(g_facility.gong?(float)JHEN_GONG_VISIBLE_COUNT:(JHEN_DRAGON_VISIBLE_COUNT-1)*.5f))g_facility.firing=false;
    }
}
/* Read_HDFfile168E98 writes the generating shell at atk+12. This
 * survives4A2790's temporary hunter attribution; raw class1 alone cannot
 * distinguish an ordinary sword from a ballista bolt. */
static void hook_jhen_facility_contact(Cpu *cpu) {
    uint32_t target=cpu->r[2],attack=cpu->r[1];unsigned type=5;
    /*171350 raw66 exits before producing rec444. A preceding accepted hit
     * can leave that flag set, so it cannot identify this rejected contact. */
    if(is_jhen_quest() && is_jhen_actor(target) && g_jhen_active && attack>=0x10000u &&
       read8(attack+58u)!=66u) {
        uint32_t shell=read32(attack+12u),req=shell>=0x10000u?read32_safe(shell+0x136Cu):0;
        unsigned cls=req>=0x10000u?read32_safe(req+4u):0;
        if(cls==28u)type=0;else if(cls==31u)type=1;else if(cls==29u)type=2;
        else if (cls == 404u) {
            unsigned part = jhen_facility_index(shell);
            if (part == 2u || part == JHEN_SHOWDOWN_DRAGON_HIT) type = 3u;
            else if (part == 3u || part == JHEN_SHOWDOWN_GONG_HIT) type = 4u;
        }
    }
    call_prev_or_orig(cpu,81u);
    if(type<5u) {
        uint32_t rec=read32(target+0x1428u);
        if(read8(rec+0x444u)) {
            g_facility.contacts|=1u<<type;g_facility.contact_count[type]++;
            if (g_jhen.is_dahren) {
                static const unsigned raw[]={DAHREN_4U_BOLT,DAHREN_4U_CANNON,DAHREN_4U_BIND,
                                              DAHREN_4U_DRAGON,DAHREN_4U_GONG};
                if (dahren_4u_hit_priority(raw[type])>=dahren_4u_hit_priority(g_facility.dh_winner))
                    g_facility.dh_winner=raw[type];
            }
        }
    }
}
/* GU class 29 owns both endpoints, Efx 2 and the release tail.
 * Only the CommonLarge 060D clone routes here; CommonLarge defaults (0x6C0A8 / 0x6C0B0)
 * both return 0. 463F60 checks slot 187 on actual contact. 4639C4 checks slot 188.
 * The native damage pass consumes contacts and clears them even on rejection. */
static bool dh_reaction_ready(void) {
    JhenState *s=&g_jhen;
    if (!dh_owned() || !s->emc_action_active || s->phase2_loading ||
        s->phase2_transfer_requested || (s->area!=1 && s->area!=2)) return false;
    uint32_t world=read32(MAIN+0x188CA48u);
    if (!world || read8(world+0x49u)!=s->area ||
        read8(s->actor_va+0x1054u)!=s->area) return false;
    if (read16(s->actor_va+0x4b4)!=s->current_clip || g_last_motion_gen!=s->motion_gen) return false;
    return true;
}
static unsigned dh_response(unsigned raw) {
    if (!dh_reaction_ready()) return 0;
    JhenState *s=&g_jhen;
    float active_frame=readf32(s->actor_va+0x500);
    uint32_t mask=dahren_4u_response_mask(s->area,s->action_cat,s->action_id,s->current_clip,active_frame<558.f);
    return dahren_4u_facility_event(raw,mask,s->action_cat,s->action_id);
}
static bool dh_bound(void) {
    if (!dh_owned() || g_jhen.phase2_loading || g_jhen.phase2_transfer_requested) return false;
    unsigned id=g_jhen.dah.reaction;
    if (!id && g_jhen.action_cat==10 && g_jhen.emc_action_active) id=g_jhen.action_id;
    return id==106 || id==107;
}
uint32_t jhen_line_accept(uint32_t a) {
    if (!is_jhen_actor(a)) return 0u;
    if (!g_jhen_active || a != g_jhen.actor_va || g_death_handed_off) return 0u;
    if (g_jhen.is_dahren) return dh_bound() || dh_response(DAHREN_4U_BIND)==18;
    uint32_t ok = jhen_binder_eligible(&g_jhen) || jhen_bound(&g_jhen);
    jhen_status(20,187,ok,g_jhen.action_id,g_jhen.current_clip,g_facility.contacts);
    return ok;
}
uint32_t jhen_line_hold(uint32_t a) {
    if (!is_jhen_actor(a)) return 0u;
    if (!g_jhen_active || a != g_jhen.actor_va || g_death_handed_off) return 0u;
    if (g_jhen.is_dahren) return dh_bound() ||
        (g_facility.dh_winner==DAHREN_4U_BIND && dh_response(DAHREN_4U_BIND)==18);
    uint32_t keep = jhen_bound(&g_jhen) ||
        ((g_facility.contacts & 4u) && jhen_binder_eligible(&g_jhen));
    if (keep != g_facility.rope_state) {
        g_facility.rope_state = keep;
        jhen_status(20,188,keep,g_jhen.action_id,g_jhen.current_clip,g_facility.contacts);
    }
    return keep;
}

/* MH4U 82B90C..82B984 sets W+7A44 outside the two vulnerable
 * windows. 830F44's 93C6C8 excludes the rise and late dive.
 * Only inhibit the global stagger counter; HP and ordinary parts still
 * go through GU 97DDC, including the other producers of event 3/14. */
static bool dh_stagger_window(void) {
    if (!dh_reaction_ready()) return false;
    unsigned clip=g_jhen.current_clip;
    float frame=readf32(g_jhen.actor_va+0x500);
    if (g_jhen.area==1 && g_jhen.action_cat==6 && g_jhen.action_id==35)
        return (clip==9 && frame>=270.f) || clip==0x225 || (clip==2 && frame<370.f);
    return g_jhen.area==2 && g_jhen.action_cat==7 && g_jhen.action_id==21 &&
           clip==0x237 && frame<1500.f;
}

static void hook_jhen_facility_damage(Cpu *cpu) {
    uint32_t a=cpu->r[0];
    if(!is_jhen_actor(a) || !g_jhen_active){call_prev_or_orig(cpu,80u);return;}
    uint32_t rec=read32(a+0x1428u);
    uint8_t kind=read8(rec+0x484u),contacts=g_facility.contacts;
    bool hit=read8(rec+0x444u)!=0;
    int32_t before=(int32_t)read32(rec+0x370u);float sb=g_jhen.hp;
    unsigned sample = jhen_bound(&g_jhen) ? 1u :
        (g_facility.seen_binding ? 2u : 0u);
    g_facility.damage_scope=contacts!=0;
    g_facility.damage_consumed=false;
    bool gate=g_jhen.is_dahren && a==g_jhen.actor_va && !read8(rec+0x5D34u) &&
              !dh_stagger_window();
    /* Reassert on the record being hit, even during a pending transfer.
     * Independent of the stagger window and of which damage source won. */
    if (g_jhen.is_dahren && a==g_jhen.actor_va && g_jhen.area==1 &&
        g_jhen.result==JHEN_RESULT_ACTIVE && readf32(rec+0x380u)!=g_jhen.hp_floor_8c8)
        writef32(rec+0x380u,g_jhen.hp_floor_8c8);
    if (gate) write8(rec+0x5D34u,2);
    call_prev_or_orig(cpu,80u); /* actual98B04/997A4 HP consumers */
    if (gate && read8(rec+0x5D34u)==2) write8(rec+0x5D34u,0);
    g_facility.damage_scope=false;
    int32_t after=(int32_t)read32(rec+0x370u);
    if (hit && !contacts && g_facility.hit_samples[sample] < 3u) {
        ++g_facility.hit_samples[sample];
        jhen_status(21,sample,(g_jhen.current_clip<<16) | (kind<<8) | read8(rec+0x3B2u),
                    read32(a+0x110u),before,after);
    }
    uint32_t changed=jhen_sync_parts(a,rec);
    /*97DDC can reject before its damage/reaction consumer (7420, dead
     * action14, rec5CCC). A stale rec444 is not proof of consumption. */
    if (g_jhen.is_dahren) {
        if (hit && contacts && g_facility.damage_consumed && after>0) {
            unsigned ev=dh_response(g_facility.dh_winner);
            if (ev==18 || ev==23 || ev==24) {
                /* 93A0F0 / 93A1F8 / 93A240 use the accepted pose. */
                g_jhen.dah.reaction=dahren_4u_reaction_id(ev,g_jhen.mode,
                    g_jhen.dah.gong_timer>0.f);
                if (ev==18) g_facility.seen_binding=true;
            }
        }
        g_facility.dh_winner=0;
    } else if(hit && contacts && g_facility.damage_consumed) {
        if(contacts&8u)jhen_trigger_dragonator(&g_jhen);
        else if(contacts&16u)jhen_trigger_gong(&g_jhen);
        else if(contacts&4u) {
            jhen_trigger_binder(&g_jhen);
            if (jhen_bound(&g_jhen)) g_facility.seen_binding = true;
            jhen_status(22,g_jhen.action_id,g_jhen.current_clip,read32(a+0x110u),
                        read32(rec+0x1A8u),read8(a+0x7648u));
        }
        g_jhen.hp=(float)after;
        if(host_log)host_log("[JhenFacility] consumed types=%s%s%s%s%s count=%u/%u/%u/%u/%u raw=%u damage=%d recHP=%d->%d stateHP=%.0f->%.0f reaction=%u/%u clip=%u next=%u table=%08x aggregate=native-frame\n",
            contacts&1?"ballista ":"",contacts&2?"cannon ":"",contacts&4?"binder ":"",contacts&8?"dragonator ":"",contacts&16?"gong":"",
            g_facility.contact_count[0],g_facility.contact_count[1],g_facility.contact_count[2],g_facility.contact_count[3],g_facility.contact_count[4],
            kind,before-after,before,after,sb,g_jhen.hp,g_jhen.action_cat,g_jhen.action_id,g_jhen.current_clip,g_jhen.facility_successor,g_jhen.last_reaction_table);
    }
    if(!g_jhen.is_dahren && changed && after>0 && !intro_cam_still_owned()) {
        unsigned part=read8(rec+0x3B2u);
        if(part<8u && (changed & (1u<<part)))
            jhen_on_part_flinch(&g_jhen,part);
    }
    g_facility.contacts=0;memset(g_facility.contact_count,0,sizeof(g_facility.contact_count));
}

/* JP96 028D1868 -> 02188B38(type2) -> 0218898C creates ONE cannon
 * shell017, consumes one carried0x401 and plays D3 -> D4. GU2C461C
 * maps those to1011 ->1012 but creates three class31 requests. Keep the
 * native hunter action/recovery/inventory, replace only its entry producer. */
static void hook_jhen_cannon_fire(Cpu *cpu) {
    uint32_t p=cpu->r[0];
    if(!is_jhen_quest() || read8(p+5u)!=0u) {call_prev_or_orig(cpu,82u);return;}
    uint32_t r=0,req=0;
    if (dh_cannon_blocked(p)) {
        /* 2C47C4: leave before the native action debit and request. */
        uint32_t end[]={p,0,6,0,0};
        guest_call(cpu,0x2b6e94,end,5,NULL,0,&r);
        cpu->r[0]=r;return;
    }
    write32(p+5292u,0x40000000u);write8(p+5u,1u);
    guest_invoke4(cpu,0x282FD8u,p,0,0,0,&r);
    uint32_t anim_args[]={p,1011u};float anim_fp[]={0.f,0.f};
    guest_call(cpu,0x281998u,anim_args,2,anim_fp,2,&r);
    guest_invoke4(cpu,0x2FFE74u,p,5u,0,0,&r);
    guest_invoke4(cpu,0x283238u,p,0,0x200000u,0,&r);
    uint32_t shot=0;
    if(guest_invoke4(cpu,0x466050u,0,0,0,0,&req) && req) {
        write32(req+8u,1u);write32(req+12u,p);
        guest_invoke4(cpu,0x48C4F0u,read32(MAIN+0x1892550u),req,0,0,&shot);
    }
    if(guest_invoke4(cpu,0x27BCD0u,p,0,0,0,&r) && r==1u) {
        uint32_t fn=read32(read32(p)+864u);
        uint32_t args[]={p,2115u,(uint32_t)-99,0,0};
        /* GU 2C4784 consumes the carried shot via hunter slot +360.
         * Infinite items changes 3015F8 from MOV r7,r2 to MOV r7,#0.
         * For that exact patch only, keep 301610's quest gate and use
         * the same negative-delta path as 301638. The positive pickup
         * and reward branches are inapplicable to this debit. */
        if(fn==MAIN+0x3015E0u && read32(fn+0x18u)==0xE3A07000u) {
            uint32_t q=read32(MAIN+0x188AD90u),blocked=1u;
            if(shot && q && guest_invoke4(cpu,0x3A5ED0u,q,5u,1u,0,&blocked) && !blocked)
                guest_call(cpu,0x28806Cu,args,4,NULL,0,&r);
        } else if(fn>=MAIN) {
            guest_call(cpu,fn-MAIN,args,5,NULL,0,&r);
        }
    }
    /* Native nullsub_31 has no state or effect side effects. */
    cpu->r[0]=0;
}

/* JP96 028C440C ->2864E40(p,13A,0,42):66 is the start frame,
 * not a motion flag. Preserve GU's actual2014 clip, rates, inventory and
 * camera/recovery consumers; adapt the animation request at its real caller. */
static void hook_jhen_facility_hunter_motion(Cpu *cpu) {
    if(is_jhen_quest() && cpu->r[14]==MAIN+0x2D9B54u && cpu->r[1]==2014u) {
        float start=66.f;memcpy(cpu->simd+4,&start,sizeof start);
    }
    call_prev_or_orig(cpu,83u);
}
/* Source027EED14 puts the carried cannon shell at rotated(0,120,280).
 * GU466124 already selected the real kind10 record/yaw, but uses135/235.
 * Apply the exact local delta only to the accepted carried-cannon variant. */
static void hook_jhen_cannon_shell_init(Cpu *cpu) {
    uint32_t shell=cpu->r[0],request=cpu->r[1];
    bool ours=is_jhen_quest() && request && read32(request+8u)==1u;
    call_prev_or_orig(cpu,84u);
    if(ours && cpu->r[0]==1u) {
        float yaw=(float)read16(shell+4076u)*(6.283185307179586f/65536.f);
        writef32(shell+64u,readf32(shell+64u)+sinf(yaw)*45.f);
        writef32(shell+68u,readf32(shell+68u)-15.f);
        writef32(shell+72u,readf32(shell+72u)+cosf(yaw)*45.f);
    }
}

static uint32_t jhen_ballista_mount(uint32_t hunter) {
    uint32_t manager = g_facility.manager;
    if (!manager || hunter < 0x10000u || read32(MAIN + 0x18977A0u) != manager) return 0u;
    unsigned area = read8(hunter + 0x1054u);
    unsigned id = read8(hunter + 12976u);
    uint32_t nearby = 0;
    for (unsigned i = 0; i < 8; ++i) {
        uint32_t base = read32(manager + 792u + 4u * i);
        if (!base || ((read32(base + 12u) & 7u) - 1u) >= 2u ||
            read8(base + 0x1054u) != area || read8(base + 5572u)) continue;
        if (dh_bolt_blocked(base,area)) continue;
        /* 493C24 uses the SIS radius stored by 493F00. The two areas
         * reuse IDs, and re-entry can precede the selection byte update. */
        float dx = readf32(hunter + 64u) - readf32(base + 64u);
        float dz = readf32(hunter + 72u) - readf32(base + 72u);
        float radius = readf32(base + 5552u);
        if (dx*dx + dz*dz > radius*radius) continue;
        if (g_jhen.is_dahren && (g_facility.anchor[i].base!=base ||
            fabsf(readf32(hunter+68)-readf32(base+68))>g_facility.anchor[i].height)) continue;
        if (read32(base + 5540u) == id) return base;
        nearby = base;
    }
    return nearby;
}

/* 300424 maps GU point type 8 to prompt 14. Use the selected
 * source ID (+88), before the left base is translated for GU. */
static bool dh_hide_prompt(uint32_t p,unsigned prompt) {
    if (!g_jhen.is_dahren || p<0x10000u) return false;
    unsigned area=read8(p+4180);
    if (prompt==12) {
        if (jhen_facility_near(p,true)) return !jhen_facility_ready(true,area);
        return jhen_facility_near(p,false) && !jhen_facility_ready(false,area);
    }
    if (prompt==9) return dh_cannon_blocked(p);
    if (prompt!=14) return false;
    uint32_t points=read32(MAIN+0x1889ec0);
    uint32_t selected=points?read32(points+132):0;
    return selected && read8(selected+85)==area && read32(selected+100)==8 &&
        dh_blocked(area,read8(selected+88));
}

/* 2D9720 and 120FA1C both store the result in hunter+13008.
 * Resolve the bolt from that same area, including on re-entry. */
static void hook_jhen_ballista_mount(Cpu *cpu) {
    uint32_t hunter = cpu->r[0];
    if (is_jhen_quest() && g_facility.manager) {
        cpu->r[0] = jhen_ballista_mount(hunter);
        return;
    }
    call_prev_or_orig(cpu, 86u);
}

/* JP96 028C440C uses a single60-source-tick recovery and starts camera
 * recoil on entry. GU delays the camera until its10-frame phase1 expires,
 * then runs another phase2. Keep its real shell/inventory entry producer;
 * replace the recovery clock and its final native return consumer only. */
static void jhen_ballista_exit(Cpu *cpu,uint32_t p) {
    /* 2D9C60 passes the fifth argument on the stack. */
    uint32_t result=0, finish[]={p,0u,6u,0u,0u};
    guest_call(cpu,0x2B6E94u,finish,5u,NULL,0u,&result);
    cpu->r[0]=result;
}
static void hook_jhen_ballista_fire(Cpu *cpu) {
    uint32_t p=cpu->r[0],r=0;
    unsigned phase=read8(p+5u),item=read16(p+9504u);
    if(!is_jhen_quest() || (item!=1730u && item!=1731u) || phase>1u) {
        call_prev_or_orig(cpu,85u);return;
    }
    if(!phase) {
        if (dh_bolt_blocked(read32(p+13008),read8(p+4180))) {
            /* 2D9AD8's disable branch. No bolt debit or binder clock. */
            guest_invoke4(cpu,0x2831e0,p,0,0,0,&r);cpu->r[0]=r;return;
        }
        guest_invoke4(cpu,0x27BCD0u,p,0,0,0,&r);
        bool local=r==1u,accepted=true;
        if(local) {
            guest_invoke4(cpu,0x28813Cu,p,item,0,0,&r);
            accepted=r>0u;
        }
        bool binder=item==1731u;
        if (binder && local && (g_jhen.cd_binder>0.f || !accepted)) {
            if (accepted) jhen_binder_notice(cpu,BINDER_WAIT_MARKER);
            jhen_ballista_exit(cpu,p);
            return;
        }
        uint32_t prior=jhen_binder_owner;
        jhen_binder_owner=binder ? p : 0u;
        call_prev_or_orig(cpu,85u);
        jhen_binder_owner=prior;
        /* 2D9E84 tail-calls 48C4F0. Success returns the new class 29
         * instance. 02193A50 starts the clock at launch, even on a miss. */
        if (binder && local) {
            if (!cpu->r[0]) { jhen_ballista_exit(cpu,p); return; }
            g_jhen.cd_binder=JHEN_CD_BINDER_SEC;
        }
        /* Source time is30Hz; GU actor+28 is60Hz animation time. */
        writef32(p+9512u,120.f);
        if(local && accepted) {
            uint32_t camera=read32(MAIN+0x184D750u);
            if(camera && guest_invoke4(cpu,0x01BBE8u,camera,0,0,0,&r) && r==1u)
                guest_invoke4(cpu,0x0191C8u,camera,p,1u,0,&r);
            else guest_invoke4(cpu,0x2A063Cu,p,15u,0,0,&r);
        }
        cpu->r[0]=0;return;
    }
    write32(p+5292u,0x40000000u);
    guest_invoke4(cpu,0x27BCD0u,p,0,0,0,&r);
    if(r==1u) {
        uint32_t base=read32(p+13008u);
        if(!base || read8(base+5572u)) {
            guest_invoke4(cpu,0x2831E0u,p,4u,1u,0u,&r);cpu->r[0]=r;return;
        }
    }
    uint32_t args[]={p,p+9512u};float one=1.f;
    if(guest_call(cpu,0x53AA84u,args,2,&one,1,&r) && r==1u) {
        guest_invoke4(cpu,0x28813Cu,p,item,0,0,&r);
        /* 2831E0 tail-calls vtable+2F8, forwarding r1-r3. GU 2D9F08
         * returns to 1/92 (2D9720 mode 1), retaining the mounted base. */
        if((int32_t)r>0 && item!=1731u) {
            guest_invoke4(cpu,0x2831E0u,p,1u,0x92u,0x2Du,&r);
            uint32_t base=read32(p+13008u),manager=read32(MAIN+0x1896F5Cu);
            if(base && manager)guest_invoke4(cpu,0x4EF334u,manager,0x2Du,base+64u,read8(p+4180u),&r);
        } else {
            jhen_ballista_exit(cpu,p);
            return;
        }
        cpu->r[0]=r;return;
    }
    cpu->r[0]=0;
}
