/* JP96 28A27B0: separate land, seabed and water queries. Source2134BF4
 * handles walls with radius48/offset-50; ground feedback is a separate pass.
 * Do not infer shore ownership from a seabed depth threshold. */
#define TAINTED_SWIM_TOP (TAINTED_SURFACE_Y-30.0f)
static void tainted_land_mode(uint32_t a) {
    if(u8(a+0x1054)!=1){s.shore_airborne=false;return;}
    TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
    /* Source28A29F0/28A2C90 sets mode2 above a real land/water hit.
     * GU's jump group is not this mode: it also labels the low shore4:0.
     * Keep source mode2 through the subsequent crossing of the surface. */
    if(isfinite(q.land))s.shore_airborne=f32(a+0x44)>q.land+40;
    else if(isfinite(q.water) && f32(a+0x44)>q.water)s.shore_airborne=true;
}
static bool tainted_submerged(uint32_t a) {
    if(u8(a+0x1054)!=1)return false;
    TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
    return !isfinite(q.land) && isfinite(q.bed) && isfinite(q.water) && f32(a+0x44)<=q.water;
}
static void tainted_water_height(uint32_t a) {
    TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
    float y=f32(a+0x44);
    if(isfinite(q.land)) {
        /* Source28A2BB8: source108 retains height, raising only to land. */
        if(s.shore_clip==8 && y<q.land)y=q.land;
    } else if(s.shore_clip!=13 && isfinite(q.bed)) {
        /* Source28A2BF8: ordinary swimming stays100 above the seabed.
         * Source0:151 (fall entry113) bypasses this floor feedback. */
        if(y<q.bed+100)y=q.bed+100;
    }
    if(s.shore_clip!=8 && isfinite(q.water) && y>q.water-30)y=q.water-30;
    putf(a+0x44,y);
}
static bool tainted_exit_water(uint32_t a) {
    if(s.shore_clip)return false;
    TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
    /* Source28A2844..2894: a real land hit requests1:21. No movement,
     * facing, arbitrary depth or predicted animation endpoint test. */
    if(!isfinite(q.land))return false;
    if(log_line && s.shore_events++<24)log_line("[TaintedShore] exit source-land=%.3f seabed=%.3f water=%.3f anchorY=%.3f; source1:21\n",q.land,q.bed,q.water,f32(a+0x44));
    water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();cancel_water_evade();release_running();
    s.native_item=false;s.native_carve=false;s.mapped_motion=0;
    s.pitch=0;s.target_pitch=0;put32(a+0xfe8,0);stop_water_velocity();
    /* Source108 uses the current facing, not the target still being turned to. */
    s.target_yaw=u16(a+0xfec);orientation(a,0);
    s.shore_clip=8;
    tainted_water_height(a);
    if(!play(8,4))s.fault=true;
    event("T002-r7 source108 land-class shore exit started");
    return true;
}
static void tainted_shore_tick(uint32_t a,float tick) {
    stop_water_velocity();
    putf(a+0x1040,0);putf(a+0x1044,0);putf(a+0x1048,0);
    if(complete()) {
        unsigned clip=s.shore_clip;s.shore_clip=0;
        if(log_line && s.shore_events++<48)log_line("[TaintedShore] complete source=%u frame=%.3f/%.3f mode=%u xyz=(%.3f,%.3f,%.3f)\n",
            100+clip,f32(a+0x500),f32(a+0x504),u8(a+0x2505),f32(a+0x40),f32(a+0x44),f32(a+0x48));
        if(clip==8) {
            s.swimming=false;s.reaction_pending=false;s.hurt_active=false;
            s.shore_airborne=false;
            uint32_t r=0;
            /* Source28B3418(0,4,0) sets mode, starts the appropriate idle
             * with blend4, then requests its action. A raw idle request
             * skips that motion/mode lifecycle for a sheathed hunter. */
            uint32_t args[]={a,0,4,0,0};
            if(!call(MAIN+0x2b6e94,args,5,NULL,0,&r))s.fault=true;
            if(log_line && s.shore_events++<48)log_line("[TaintedShore] native-land-handoff mode=%u state=%u:%u motion=%u frame=%.3f/%.3f\n",
                u8(a+0x2505),u16(a+0x2506),u16(a+0x250a),u16(a+0x4b4),f32(a+0x500),f32(a+0x504));
            s.clip=~0u;
            event("T002-r7 shore exit complete; native land idle/mode restored");
        } else {
            /* Source113 ->28B3418(3,4,0):118 only within50 of the surface;
             * deep-water return is100. Source107 goes straight to1:7. */
            TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
            if(clip==13 && isfinite(q.water) && fabsf(f32(a+0x44)-q.water)<=50) {
                if(!play(18,4))s.fault=true;
            } else if(!play(0,4))s.fault=true;
            event("T002-r7 source water entry handoff");
        }
        return;
    }
    if(s.shore_clip==8) {
        float yaw=u16(a+0xfec)*(2*PI/65536),step=8*tick*.5f;
        float x=f32(a+0x40)+sinf(yaw)*step,z=f32(a+0x48)+cosf(yaw)*step;
        putf(a+0x40,x);putf(a+0x48,z);
    }
}
