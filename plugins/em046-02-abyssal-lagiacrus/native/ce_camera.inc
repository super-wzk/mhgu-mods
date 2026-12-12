/* Shen owns 1DE34 and 1E954. Observe the actual caller after its BL (LR
 * remains 21B00), and reset after the saved prologue, before clearing slots.
 * Both use r4 for camera. No shared prologue is patched a second time. */
__attribute__((used,noinline)) static void ce_camera_event(uint32_t camera, unsigned reset) {
    if (!ce.ready) return;
    Cpu frame={0};
    uint32_t stack[544];
    frame.r[0]=camera;
    frame.r[13]=(uintptr_t)&stack[512];
    if(reset) ce_demo_reset_hook(&frame);
    else ce_demo_camera_hook(&frame);
}
#define CAMERA_CALL(mode) "push {r0-r3,r12,lr}\nvpush {d0-d7}\nmov r0,r4\nmov r1,#" mode "\nbl ce_camera_event\nvpop {d0-d7}\npop {r0-r3,r12,lr}\n"
__attribute__((naked)) static void ce_after_camera(void) {
    __asm__ volatile(CAMERA_CALL("0")
        "mov r0,r4\nldr lr,1f\nldr pc,2f\n1: .word 0x221b08\n2: .word 0x21c4ac\n");
}
__attribute__((naked)) static void ce_before_camera_clear(void) {
    __asm__ volatile(CAMERA_CALL("1")
        "mov r6,#0\nstr r6,[r4,#0x230]\nldr pc,1f\n1: .word 0x21e964\n");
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
__attribute__((used,noinline)) static bool ce_apply_water(uint32_t actor) {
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
    const uint32_t post=MAIN+0x21b00,reset=MAIN+0x1e95c;
    if(read32(post)!=0xe1a00004 || read32(post+4)!=0xebffea68 ||
       read32(reset)!=0xe3a06000 || read32(reset+4)!=0xe5846230)return false;
    uint32_t wall=MAIN+0x16b164,floor=MAIN+0xbf348;
    if(read32(wall)!=0xe1a04000 || read32(wall+4)!=0xeb001d27 ||
       read32(floor)!=0xe3010428 || read32(floor+4)!=0xe1a05004)return false;
    return true;
}
static bool install_ce_camera(void){
    const uint32_t post=MAIN+0x21b00,reset=MAIN+0x1e95c;
    const uint32_t wall=MAIN+0x16b164,floor=MAIN+0xbf348;
    return forge_hook_create((void*)wall,ce_wall_pass,NULL).target==wall &&
           forge_hook_create((void*)floor,ce_floor_site,NULL).target==floor &&
           forge_hook_create((void*)post,ce_after_camera,NULL).target==post &&
           forge_hook_create((void*)reset,ce_before_camera_clear,NULL).target==reset;
}
