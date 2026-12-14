/* JP96 E00 is independent of held-R common29. GU virtual1C4 selects its
 * land close camera; virtual1C8 reads the land2716 toggle. Neither owns the
 * water camera. Keep the source precision state visible to non-camera
 * consumers without entering GU's precision/close camera owners. */
static bool water_lbg_host_state(uint32_t actor) {
    return actor==s.actor && owned(actor) && private_action(actor) &&
        water_lbg_active() && !forced(actor) && water_lbg_type(actor) &&
        u8(actor+0x1054)==s.area;
}
static void water_hbg_host_ammo_flags_hook(Cpu *c) {
    /* JP REC70:100000 forces the siege-ammo chooser. GU virtual25C
     * feeds that same flag into2FE6FC's fourth argument; a private UI
     * boolean alone leaves the native ring on ordinary-ammo filtering.
     * Project only this source bit, retaining every other native flag. */
    uint32_t actor=c->r[0],mask=c->r[1];
    if((mask&0x100000) && water_hbg_type(actor) && water_lbg_host_state(actor)) {
        uint32_t flags=u32(actor+0x2770)&~0x100000u;
        if(lbg.mode==LBG_HBG_SIEGE && lbg.siege.selecting)flags|=0x100000;
        c->r[0]=(flags&mask)!=0;return;
    }
    original(c,MAIN+0x2a3018);
}
static void water_lbg_host_close_camera_hook(Cpu *c) {
    if(water_lbg_host_state(c->r[0])){c->r[0]=0;return;}
    original(c,MAIN+(water_hbg_type(c->r[0])?0x1188b94:0x1195498));
}
static void water_lbg_host_precision_hook(Cpu *c) {
    if(water_lbg_host_state(c->r[0])) {
        /* GU23EBC uses1C8 to retain an existing land precision owner.
         * Let it leave that owner; the source pose is installed in24E54. */
        c->r[0]=c->r[14]==MAIN+0x23ef4?0:lbg.precision.active;return;
    }
    original(c,MAIN+0x2a1c48);
}
static void water_weapon_host_common_hook(Cpu *c) {
    /*26E84 checks common28 even when virtual1C4 rejected close camera.
     * Do not change gameplay common-token queries or other weapons. */
    if(c->r[1]==28 && c->r[14]==MAIN+0x26eb8 && water_lbg_host_state(c->r[0])) {
        c->r[0]=0;return;
    }
    water_bow_host_common_hook(c);
}
