/* Ceadeus/Goldbeard WR01 camera observer + C2 exclusive wall/floor mid-hooks.
 *
 * 0x1C4AC (LR=0x21B08) and 0x1E95C are owned and installed by mhgu-water-runtime;
 * Ceadeus receives camera/reset callbacks through register_camera_observer(20). */
void ce_camera_observer(uint32_t camera, uint32_t reset) {
    if (!ce.ready) return;
    Cpu frame = {0};
    uint32_t stack[544];
    frame.r[0] = camera;
    frame.r[13] = (uintptr_t)&stack[512];
    if (reset) ce_demo_reset_hook(&frame);
    else ce_demo_camera_hook(&frame);
}

/* Keep SDK's 16B15C and Yama's BF340 trampolines intact. The latter
 * re-enters at +8 with r4=actor and {r4,r5,fp,lr} already saved. */
__attribute__((used,noinline)) static void ce_before_resolve(void) {
    if(!ce.walls_ready || !ce.ready)return;
    Cpu frame={0};uint32_t stack[544];
    frame.r[13]=(uintptr_t)&stack[512];
    collision_hook(&frame);
}
__attribute__((naked)) static void ce_wall_pass(void) {
    __asm__ volatile("mov r4,r0\npush {r0-r3,r12,lr}\nvpush {d0-d7}\nbl ce_before_resolve\n"
                     "vpop {d0-d7}\npop {r0-r3,r12,lr}\nldr lr,1f\nldr pc,2f\n"
                     "1: .word 0x36b16c\n2: .word 0x37260c\n");
}
extern bool abyssal_apply_water_floor(uint32_t actor);

__attribute__((used,noinline)) static bool ce_apply_water(uint32_t actor) {
    if (abyssal_apply_water_floor(actor)) return true;
    if(!ce.ready || actor!=ce.actor || !private_actor(actor) || read8(ce.record+442)!=2)return false;
    Cpu frame={0};frame.r[0]=actor;
    water_height_hook(&frame);
    return true;
}
__attribute__((naked)) static void ce_floor_site(void) {
    __asm__ volatile("push {r0-r3,r12,lr}\nvpush {d0-d7}\nmov r0,r4\nbl ce_apply_water\ncmp r0,#0\n"
                     "vpop {d0-d7}\npop {r0-r3,r12,lr}\nmovne r0,#0\npopne {r4,r5,fp,pc}\n"
                     "movw r0,#0x1428\nmov r5,r4\nldr pc,1f\n1: .word 0x2bf350\n");
}

static bool ce_camera_sites_ready(void) {
    uint32_t wall = MAIN + 0x16b164, floor = MAIN + 0xbf348;
    if (read32(wall) != 0xe1a04000 || read32(wall + 4) != 0xeb001d27 ||
        read32(floor) != 0xe3010428 || read32(floor + 4) != 0xe1a05004)
        return false;
    return true;
}

static bool install_ce_camera(void) {
    const uint32_t wall = MAIN + 0x16b164, floor = MAIN + 0xbf348;
    return forge_hook_create((void *)wall, ce_wall_pass, NULL).target == wall &&
           forge_hook_create((void *)floor, ce_floor_site, NULL).target == floor;
}
