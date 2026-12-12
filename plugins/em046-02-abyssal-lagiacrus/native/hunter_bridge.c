#include "WaterSwim.c"

enum { WATER_PACKET_GROUP = 0xc5a5 };

typedef struct {
    uint32_t site, next;
    Cpu *cpu;
} WaterContinuation;

static WaterContinuation continuation;
static bool water_running;

static void water_original(Cpu *cpu, uint32_t site) {
    if (continuation.cpu == cpu && site == continuation.site) {
        if (continuation.next) {
            arm_call_tramp((void *)(uintptr_t)continuation.next, cpu);
        }
        return;
    }
    mhgu_guest_original(cpu, site);
}

static uint32_t call_water_frame(GuestFn callback, uint32_t site, uint32_t native,
                            uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3, uint32_t lr, uint32_t *fp) {
    Cpu frame = {0};
    uint32_t stack[544] = {0};
    frame.r[0] = r0;
    frame.r[1] = r1;
    frame.r[2] = r2;
    frame.r[3] = r3;
    frame.r[14] = lr;
    frame.r[13] = (uint32_t)(uintptr_t)&stack[512];
    WaterContinuation old_continuation = continuation;
    Cpu *old_cpu = active_cpu;
    bool old_in_call = in_call;
    continuation = (WaterContinuation){MAIN + site, native, &frame};
    active_cpu = &frame;
    in_call = false;
    callback(&frame);
    active_cpu = old_cpu;
    in_call = old_in_call;
    continuation = old_continuation;
    if (fp) memcpy(fp, frame.simd, 4);
    return frame.r[0];
}

static uint32_t call_water4(GuestFn callback, uint32_t site, uint32_t native,
                            uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3) {
    return call_water_frame(callback, site, native, r0, r1, r2, r3, 0, NULL);
}

static uint32_t call_water(GuestFn callback, uint32_t site, uint32_t native,
                           uint32_t r0, uint32_t r1, uint32_t r2) {
    return call_water4(callback, site, native, r0, r1, r2, 0);
}

__attribute__((used, noinline))
static bool skip_hunter_height(uint32_t actor) {
    return owned(actor) || water_room_remote(actor);
}

__attribute__((naked))
static void hunter_height(void) {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "vpush {d0-d7}\n"
        "bl skip_hunter_height\n"
        "cmp r0, #0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3, r12, lr}\n"
        "movne r0, #0\n"
        "bxne lr\n"
        "ldr pc, 1f\n"
        "1: .word 0x004e846c\n");
}

__attribute__((used, noinline))
static uint32_t water_incoming_call(uint32_t actor, uint32_t r1, uint32_t r2, uint32_t r3) {
    return call_water4(incoming_hook, 0x2ee508, MAIN + 0x2ee508, actor, r1, r2, r3);
}

/* At 29BDA0 GU calls the live 2EE508 entry, then negates its result into
 * r9. Keep both operations. This leaves Yama's 2EE508 hook on the call path. */
__attribute__((naked))
static void water_incoming_site(void) {
    __asm__ volatile(
        "push {r4, lr}\n"
        "bl water_incoming_call\n"
        "eor r9, r0, #1\n"
        "pop {r4, lr}\n"
        "ldr pc, 1f\n"
        "1: .word 0x0049bda8\n");
}

__attribute__((used, noinline))
static void weapon_parts_call(uint32_t model, uint32_t r1, uint32_t r2, uint32_t r3) {
    call_water4(water_weapon_parts_hook, 0x94e2a4, MAIN + 0x94e2a4, model, r1, r2, r3);
}

#define WATER_PARTS_SITE(name, displaced, resume) \
    __attribute__((naked)) static void name(void) { \
        __asm__ volatile("push {r4, lr}\n" "bl weapon_parts_call\n" \
                         "pop {r4, lr}\n" displaced "\nldr pc, 1f\n" \
                         "1: .word " #resume "\n"); \
    }
WATER_PARTS_SITE(weapon_parts_hunter, "ldr r0, [r4]", 0x00506e88)
WATER_PARTS_SITE(weapon_parts_model, "ldr r0, [r4, #12]", 0x00b4e274)
WATER_PARTS_SITE(weapon_parts_model_flags, "ldr r0, [r4, #12]", 0x00b4e498)

__attribute__((used, noinline))
static uint32_t water_muzzle_call(uint32_t actor, uint32_t joint, uint32_t getter, uint32_t r3) {
    if (getter != MAIN + 0x53aad8 || joint != 8 ||
        !(water_gl_scope(actor) || water_net_remote_gl(actor)))
        return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))(uintptr_t)getter)(actor,joint,getter,r3);
    return call_water_frame(water_gl_muzzle_hook, 0x53aad8, getter, actor, joint,
                            getter, r3, MAIN + 0x475c88, NULL);
}

__attribute__((naked)) static void water_muzzle_site(void) {
    __asm__ volatile("push {r4, lr}\n" "bl water_muzzle_call\n"
                     "pop {r4, lr}\n" "ldr r1, [r0]\n"
                     "ldr pc, 1f\n" "1: .word 0x00675c8c\n");
}

__attribute__((used, noinline))
static bool water_contact_threshold(uint32_t hunter, uint32_t hit) {
    if (!owned(hunter) || s.area < 1 || s.area > 3 || u8(hunter + 0x1054) != s.area)
        return false;
    unsigned element = u32(hit + 64) & 0xd4u;
    return element == 0x10 || element == 0x40;
}

/* These mid-function sites replace just the two loads. The original
 * comparisons consume r1/r2, and all live flags and floating registers survive. */
#define WATER_THRESHOLD_SITE(name, hunter, hit, resume) \
    __attribute__((naked)) static void name(void) { \
        __asm__ volatile("ldr r1, [r0]\nldr r2, [r2]\n" \
                         "push {r0-r3, r12, lr}\n" "vpush {d0-d7}\n" \
                         "mrs r12, APSR\n" "push {r12, lr}\n" \
                         "mov r0, " hunter "\nmov r1, " hit "\n" \
                         "bl water_contact_threshold\n" "cmp r0, #0\n" \
                         "movne r1, #10\nmovne r2, #20\n" \
                         "strne r1, [sp, #76]\nstrne r2, [sp, #80]\n" \
                         "pop {r12, lr}\nmsr APSR_nzcvqg, r12\n" \
                         "vpop {d0-d7}\npop {r0-r3, r12, lr}\n" \
                         "ldr pc, 1f\n1: .word " #resume "\n"); \
    }
WATER_THRESHOLD_SITE(water_threshold_first, "r11", "r4", 0x0037678c)
WATER_THRESHOLD_SITE(water_threshold_second, "r10", "r8", 0x0037949c)

static void hammer_wave_destroy(uint32_t wave) {
    call_water(water_hm_wave_destroy_hook, 0x47c68c, MAIN + 0x47c68c, wave, 0, 0);
}

static void facility_map_init(uint32_t facility) {
    call_water(u_fac_map_init, 0x1f90, MAIN + 0x1f90, facility, 0, 0);
}

/* These consumers have native virtual entries specific to their weapon.
 * The existing extreme NRO retains its own function entry and continuation. */
#define WATER_WEAPON_VIRTUAL(name, hook, rva) \
    static uint32_t name(uint32_t actor, uint32_t r1, uint32_t r2, uint32_t r3) { \
        if (!owned(actor) && !water_room_remote(actor)) \
            return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))(MAIN+rva))(actor,r1,r2,r3); \
        return call_water4(hook, rva, MAIN+rva, actor, r1, r2, r3); \
    }
WATER_WEAPON_VIRTUAL(weapon_db_contact, water_db_damage_hook, 0x11bad38)
WATER_WEAPON_VIRTUAL(weapon_db_clock, water_db_clock_hook, 0x11c11d0)
WATER_WEAPON_VIRTUAL(weapon_db_status, water_db_presentation_hook, 0x11c12ec)
WATER_WEAPON_VIRTUAL(weapon_gl_heat, water_gl_heat_tick_hook, 0x11aa34c)
WATER_WEAPON_VIRTUAL(weapon_ls_level, water_ls_level_hook, 0x119ed98)
WATER_WEAPON_VIRTUAL(weapon_sa_clock, water_sa_clock_hook, 0x11a75f8)

__attribute__((used, noinline))
static uint32_t weapon_bow_string_call(uint32_t model, uint32_t actor) {
    if (!owned(actor) && !water_room_remote(actor))
        return ((uint32_t (*)(uint32_t,uint32_t))(MAIN+0x308b3c))(model, actor);
    return call_water(water_bow_string_hook, 0x308b3c, MAIN+0x308b3c, model, actor, 0);
}

/* GU calls 308B3C only when the existing NE condition is true. */
__attribute__((naked)) static void weapon_bow_string_site(void) {
    __asm__ volatile("beq 1f\npush {r4, lr}\nbl weapon_bow_string_call\n"
                     "pop {r4, lr}\n1: movw r0, #0x13d9\n"
                     "ldr pc, 2f\n2: .word 0x00507874\n");
}

__attribute__((used, noinline))
static bool weapon_gl_skip_heat(uint32_t actor) {
    if (water_net_remote_gl(actor)) {
        water_net_remote_heat(actor);
        return true;
    }
    if (!water_gl_scope(actor)) return false;
    water_gl_heat_begin();
    return true;
}

/* The land plugin's trampoline executes the two original prologue words.
 * The GU body is reached only after that plugin delegates to native heat. */
__attribute__((naked)) static void weapon_gl_add_heat_site(void) {
    __asm__ volatile("push {r0-r3, r12, lr}\nvpush {d0-d7}\n"
                     "bl weapon_gl_skip_heat\ncmp r0, #0\n"
                     "vpop {d0-d7}\npop {r0-r3, r12, lr}\n"
                     "movne r0, #0\npopne {r4-r6, pc}\n"
                     "mov r5, r1\nmov r6, r2\n"
                     "ldr pc, 1f\n1: .word 0x013aa490\n");
}

static const struct {
    uint32_t rva, first, second;
    void (*detour)(void);
} water_sites[] = {
    {0x29bda0, 0xeb0149d8, 0xe2209001, water_incoming_site},
    {0x306e80, 0xeb191d07, 0xe5940000, weapon_parts_hunter},
    {0x94e26c, 0xeb00000c, 0xe594000c, weapon_parts_model},
    {0x94e490, 0xebffff83, 0xe594000c, weapon_parts_model_flags},
    {0x475c84, 0xe12fff32, 0xe5901000, water_muzzle_site},
    {0x176784, 0xe5901000, 0xe5922000, water_threshold_first},
    {0x179494, 0xe5901000, 0xe5922000, water_threshold_second},
    {0x30786c, 0x1b0004b2, 0xe30103d9, weapon_bow_string_site},
    {0x11aa488, 0xe1a05001, 0xe1a06002, weapon_gl_add_heat_site},
};

static const struct {
    uint32_t rva, expected;
    uintptr_t detour;
} hunter_virtuals[] = {
    {0x1749df0, 0x2e846c, (uintptr_t)hunter_height},
    {0x1761ba0, 0x47c68c, (uintptr_t)hammer_wave_destroy},
    {0x172f290, 0x1f90, (uintptr_t)facility_map_init},
    {0x174fa78, 0x11bad38, (uintptr_t)weapon_db_contact},
    {0x174f79c, 0x11c11d0, (uintptr_t)weapon_db_clock},
    {0x174f944, 0x11c12ec, (uintptr_t)weapon_db_status},
    {0x174e5f8, 0x11aa34c, (uintptr_t)weapon_gl_heat},
    {0x174d774, 0x119ed98, (uintptr_t)weapon_ls_level},
    {0x174dd20, 0x11a75f8, (uintptr_t)weapon_sa_clock},
};

static bool hunter_sites_match(void) {
    for (unsigned i=0; i<sizeof(hunter_virtuals)/sizeof(*hunter_virtuals); i++) {
        if (g_rd32(MAIN + hunter_virtuals[i].rva) != MAIN + hunter_virtuals[i].expected)
            return false;
    }
    for (unsigned i=0; i<sizeof(water_sites)/sizeof(*water_sites); i++) {
        uint32_t pc = MAIN + water_sites[i].rva;
        if (g_rd32(pc) != water_sites[i].first || g_rd32(pc+4) != water_sites[i].second)
            return false;
    }
    return true;
}

static bool install_hunter_sites(void) {
    for (unsigned i=0; i<sizeof(hunter_virtuals)/sizeof(*hunter_virtuals); i++) {
        ForgePatch patch = forge_patch_create((void *)(uintptr_t)(MAIN + hunter_virtuals[i].rva),
            &hunter_virtuals[i].detour, sizeof(uintptr_t), true);
        if (!patch.enabled) return false;
    }
    for (unsigned i=0; i<sizeof(water_sites)/sizeof(*water_sites); i++) {
        uint32_t pc = MAIN + water_sites[i].rva;
        void *detour = (void *)water_sites[i].detour;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)pc, detour, NULL);
        if (hook.target != pc || g_rd32(pc) != 0xe51ff004 || g_rd32(pc+4) != (uintptr_t)detour)
            return false;
    }
    return true;
}

bool abyssal_hunter_install(void) {
    MhguHost host = {1, mhgu_guest_log, NULL, NULL, "Abyssal Water"};
    MhguEngineModule result = {0};
    if (!hunter_sites_match()) return false;
    water_running = WaterSwim_entry(&host, &result);
    if (water_running) {
        native_original = water_original;
        water_running = install_hunter_sites();
    }
    return water_running;
}

/* Frames borrow the GU call bridge; HCM1 owns all slot changes and dispatch. */
bool swim_matches(uint32_t a) {
    return water_running && a && a==s.actor && a==local_actor && s.actor_valid &&
        !s.fault && quest_active() && abyssal_water_weapon_allowed() && u8(a+0x1054)<4;
}
uint32_t swim_select(uint32_t a,uint16_t *value) {
    (void)value;
    if(s.swimming || !swim_matches(a) || s.camp_return_pending || forced(a) ||
       !eligible_group(u16(a+0x2506)) || !u32(a+0xf0))return 0;
    unsigned area=u8(a+0x1054);
    return area!=0 || f32(a+0x44)<=0;
}
static void begin_swim(Cpu *c) {
    s.area=u8(s.actor+0x1054);s.resume_kind=NONE;
    c->r[0]=enter_water_clip(0,6);
}
bool swim_enter(uint32_t a,bool peer,uint16_t value) {
    (void)value;
    return !peer && swim_matches(a) && private_action(a) && call_water(begin_swim,0,0,a,0,0);
}
bool swim_keep(uint32_t a,uint16_t group,uint16_t slot) {
    if(a!=s.actor || !s.actor_valid || s.fault || !s.swimming || s.camp_return_pending)return false;
    if(group==64)return s.area && (slot==26 || water_hurt_source(slot)!=~0u);
    if(group==32){
        if(!s.area || slot<3 || slot>5)return false;
        uint32_t eq=read32(a+0x13c4);
        unsigned type=eq?read32(eq+0x4d4)&255:255;
        return type==0 || type==1 || type==3 || type==9 || water_hbg_type(a);
    }
    if(water_item_action(a) || water_carve_action(a))return true;
    if(((hm.public_active || sns.public_active || ls.public_active || sa.public_active) && water_ls_public_owner()) ||
       (db.public_active && water_db_public_owner()) || (hh.public_active && water_hh_public_owner()) ||
       ((lance.public_active || gl.public_active || bow.public_active) && water_gl_public_owner()))return true;
    return eligible_group(group) && (s.resume_kind || s.native_item || s.native_carve ||
        s.evading || water_gs_active() || water_gl_active() || water_ls_active() || water_sns_active() ||
        water_db_active() || water_lance_active() || water_hm_active() || water_hh_active() ||
        water_sa_active() || water_bow_active() || water_lbg_active());
}
static void resume_pose(Cpu *c) {
    uint32_t a=s.actor,slot=s.resume_value,kind=s.resume_kind;
    float pitch=s.resume_pitch;int16_t target=s.resume_target;
    s.resume_kind=NONE;
    if(kind!=CONTINUE_RETURN)s.clip=~0u;
    switch(kind) {
#include "swim_guard_resume.inc"
    case COUNTER_RETURN:
        if(!water_lance_request(slot))s.fault=true;
        break;
    case HURT_RETURN:
        s.pitch=pitch;s.target_pitch=target;put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(!(slot?play(0,(float)slot):water_weapon_resume_drawn()))s.fault=true;
        break;
    case ITEM_RETURN:
        if(!enter_water_clip(0,6) || (slot && (!water_sns_bind() ||
            !water_sns_equipment(true) || !water_sns_idle())))s.fault=true;
        break;
    case CONTINUE_RETURN:break;
    default:c->r[0]=0;return;
    }
    c->r[0]=!s.fault;
}
bool swim_resume(uint32_t a,bool peer,uint16_t value) {
    if(peer || !swim_matches(a) || !private_action(a) || u8(a+0x1054)!=s.area)return false;
    if(!s.resume_kind)return swim_enter(a,false,value);
    return s.resume_actor==a && s.resume_area==s.area && call_water(resume_pose,0,0,a,0,0);
}
static void update_entry(Cpu *c) {
    uint32_t a=c->r[0];
    water_gl_heat_sync();
    if(private_action(a)) {
        put32(a+0x2500,u32(a+0x2500)&~1u);
        if(!s.dispatched){s.dispatched=true;swim_tick();}
        c->r[0]=0;
    } else if(s.resume_kind) {
        /* A rejected slot change leaves the native action live. Never repeat
           accounting or replay a completed guard on the next dispatch. */
        s.resume_kind=NONE;c->r[0]=UINT32_MAX-2;
    } else {
        if(water_item_action(a))s.native_item=true;
        retained_update(c);
    }
    if(s.fault || !s.swimming)c->r[0]=UINT32_MAX-2;
    else if(s.resume_kind)c->r[0]=UINT32_MAX-3;
}
uint32_t swim_update(uint32_t a,const SwimInput *input) {
    if(!swim_matches(a))return UINT32_MAX-2;
    swim_input=input;
    uint32_t result=call_water(update_entry,0,0,a,0,0);
    swim_input=NULL;
    return result;
}
static void stop_live(Cpu *c) {
    uint32_t a=c->r[0];
    swim_cancel_live();
    if(lbg.precision_camera_owned && lbg.precision_camera)
        putf(lbg.precision_camera+0x3c,lbg.precision_fov_before);
    lbg.precision_camera_owned=false;lbg.pose_camera=0;
    water_camera_actor=0;bow_local_camera=(WaterBowLocalCamera){0};
    water_giant_camera_reset();
    s.hurt_active=s.reaction_pending=s.faint_active=s.swimming=false;
    s.pitch=s.target_pitch=0;
    put32(a+0xfe8,0);orientation(a,0);stop_water_velocity();
    if(u8(a+0x2505)==2)*(uint8_t*)(GB+a+0x2505)=0;
    s.area=u8(a+0x1054);
    if(!quest_active())forget();
}
void swim_exit(uint32_t a,unsigned reason) {
    if(!a || a!=s.actor)return;
    s.resume_kind=NONE;
    if(reason==5){ /* Retired: invalidate by identity only. */
        s.actor_valid=false;s.swimming=false;local_actor=0;water_camera_actor=0;
        return;
    }
    if(s.actor_valid)call_water(stop_live,0,0,a,0,0);
}
uint32_t swim_row(uint32_t actor,uint32_t index) {
    return call_water(water_gs_row_hook,0,0,actor,index,0);
}
float swim_factor(uint32_t actor,uint32_t contact) {
    if(actor!=s.actor || !contact || u8(contact+16)!=0)return -1;
    uint32_t bits;float factor;
    call_water_frame(water_sa_raw_hook,0,0,contact,0,0,0,0,&bits);
    memcpy(&factor,&bits,4);return factor;
}
static bool scope_aim(uint32_t a) {
    return owned(a) && !five_facility_camera_active() && lbg.pose_camera &&
        water_lbg_type(a) && lbg.precision.active;
}
typedef struct {float fov,radius,eye,target;} SwimLens;
static void aim_pose(uint32_t a,float *eye,float *target) {
    uint16_t body[]={u16(a+0xfe8),u16(a+0xfec),u16(a+0xff0)};
    float root[]={f32(a+0x40),f32(a+0x44),f32(a+0x48)};
    water_lbg_precision_pose(body,lbg.aim_tilt,root,eye,target);
}
void swim_lens(uint32_t a,float dt,SwimLens *lens) {
    if(!scope_aim(a))return;
    uint16_t raw=lbg.aim_dpad_actor==a?lbg.aim_dpad:u16(a+0x13f4);
    water_lbg_zoom_advance(&lbg.precision.zoom,water_lbg_zoom_controls(raw,u32(a+0x13fc)),dt*.5f,
        lbg.camera_control_blocked || lbg.hbg_ammo_menu || f32(a+0x1464)>0 || u32(a+0x1470));
    lens->fov=water_lbg_zoom_fov(&lbg.precision.zoom);
    float eye[3],target[3];aim_pose(a,eye,target);
    lens->target=target[1]-eye[1]+lens->eye;
    float dx=eye[0]-target[0],dz=eye[2]-target[2];
    lens->radius=sqrtf(dx*dx+dz*dz);
}
float swim_offset(uint32_t a,float dt,const float *eye) {
    (void)dt;if(!scope_aim(a))return 0;
    float desired[3],target[3];aim_pose(a,desired,target);
    return desired[1]-eye[1];
}
int32_t swim_yaw(uint32_t a) {
    return scope_aim(a)?(int32_t)u16(a+0xfec):-1;
}

#if 0 /* Previous multi-field network codec, retained for comparison only. */
uint32_t abyssal_hunter_pack(uint32_t packet, uint32_t actor, uint32_t flags, uint32_t native) {
    uint32_t result = call_water(water_room_pack_hook, 0x1fed90, native, packet, actor, flags);
    if (quest_active() && span(packet, 0x98) && u16(packet + 0x36) == GROUP &&
        (u16(packet + 0x38) & 0x8000)) {
        *(uint16_t *)(GB + packet + 0x36) = WATER_PACKET_GROUP;
    }
    return result;
}

bool abyssal_hunter_owns_packet(uint32_t actor, uint16_t group, uint16_t slot) {
    return water_running && group == WATER_PACKET_GROUP && (slot & 0x8000) &&
           quest_active() && actor != local_actor && span(actor, 0x3400);
}

uint32_t abyssal_hunter_unpack(uint32_t packet, uint32_t actor, uint32_t native) {
    *(uint16_t *)(GB + packet + 0x36) = GROUP;
    uint32_t result = call_water(water_room_receive_hook, 0x1ff308, native, packet, actor, 0);
    *(uint16_t *)(GB + packet + 0x36) = WATER_PACKET_GROUP;
    return result;
}

void abyssal_hunter_departure(uint32_t actor) {
    if (water_running && water_room_remote(actor)) {
        call_water(water_room_destroy_hook, 0x2b2928, 0, actor, 0, 0);
    }
}

#endif

void abyssal_hunter_particle_released(uint32_t unit) {
    if (water_running)
        call_water(water_room_fx_release_hook, 0x32a104, 0, unit, 0, 0);
}
