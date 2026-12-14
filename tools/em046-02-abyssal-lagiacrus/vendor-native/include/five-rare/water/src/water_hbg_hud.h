/* JP28A1194 ->28A38C0 ordinary dotsight, carried by GU cUIOQuestScope.
 * Precision E00 has its own camera and vetoes this ordinary dotsight. */
static bool water_hbg_dotsight(unsigned request,bool common29,bool precision) {
    if(precision)return false;
    return ((request>=45 && request<=58) || (request>=75 && request<=80)) &&
        (common29 || request==75 || request==77 || request==79);
}
static void water_hbg_hud_hook(Cpu *c) {
    uint32_t a=s.actor,scope=c->r[0];
    if(!s.actor_valid || !s.swimming || !owned(a) || !water_lbg_type(a) ||
       (!water_hbg_type(a) && !lbg.precision.active) ||
       !water_lbg_active() || !private_action(a) || forced(a)) {
        original(c,MAIN+0x61e20c);return;
    }
    Cpu *before=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    unsigned request=lbg.mode==LBG_ACTION?
        (lbg.shot_owned?lbg.round.motion.request:lbg.action.request):0;
    uint32_t veto=1,ignored=0;
    bool ok=invoke(0x552f00,0,0,0,0,&veto);
    bool precision=lbg.precision.active;
    bool visible=ok && !veto && !five_facility_camera_active() && !s.fault && (u8(a+0x2749)&1) &&
        (precision || water_hbg_dotsight(request,lbg.common29 || lbg.previous_common29,false));
    *(uint8_t*)(GB+scope+0x77)=(uint8_t)veto;
    put32(scope+0x4c,visible?1:4);put32(scope+0x54,8);put32(scope+0x58,precision?0:1);
    /* GU61EAE8 node1 is the variable-scope gauge. Feed its native ratio
     * directly; leave land zoom fields2718/271A untouched. */
    const WaterLbgZoom *zoom=&lbg.precision.zoom;
    *(uint8_t*)(GB+scope+0x74)=(uint8_t)(precision && zoom->ready && zoom->capable);
    putf(scope+0x5c,(water_lbg_zoom_fov(zoom)-15.f)/45.f);
    /* Same native target query as GU61E2C0; never fake land-scope actor
     * flags just to make its HUD admit the source precision owner. */
    if(visible && precision) {
        uint32_t target=0;
        (void)invoke(0x2b2994,a,0,0,0,&target);
        *(uint8_t*)(GB+scope+0x75)=(uint8_t)target;
    }
    uint32_t movie=read32(scope+0x24);
    if(visible) {
        /* GU61E834 dispatches58=0 to61EAE8's precision graphic,
         *58=1 to61E91C's ordinary uncharged bowgun graphic.
         * All movie nodes and transition state remain owned by the HUD. */
        (void)invoke(0x54533c,movie,5,0,0,&ignored);
        (void)invoke(0x61e834,scope,0,0,0,&ignored);
    } else {
        (void)invoke(0x54533c,movie,3,0,0,&ignored);
        (void)invoke(0x54533c,movie,5,0,0,&ignored);
    }
    /* The independent target-pointer state machine retains its native owner. */
    (void)invoke(0x61e95c,scope,0,0,0,&ignored);
    put32(scope+0x50,u32(scope+0x4c));
    active_cpu=before;in_call=nested;
}
