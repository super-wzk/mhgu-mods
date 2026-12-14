/* JP96 water-mode3 fixes the transparent sort key at 07fff000.
 * GU BaseModel has no E18 selector; use its native queue-flush boundary.
 * SDL bias2048 identifies the two original water objects in this profile. */
static _Thread_local bool tainted_water_sort;
static void tainted_model_draw(Cpu *c){
    bool previous=tainted_water_sort;
    tainted_water_sort=env_private() && env_u32(c->r[0]+0x154)==2048 && tainted_view().area==1;
    original(c,MAIN+0x8934fc);
    tainted_water_sort=previous;
}
static void tainted_draw_flush(Cpu *c){
    tainted_sun_blend(c->r[0]);
    if(tainted_water_sort){
        uint32_t key=env_u32(c->r[0]+0x164),kind=key&31;
        if(kind==15 || kind==17){
            uint32_t next=kind|((0x07fff000u|((key>>5)&4095u))<<5);
            env_putu(c->r[0]+0x164,next);
            static bool logged;
            if(!logged && host_log){logged=true;host_log("[TaintedWater] source_fixed_sort=07fff000 native_class=%u mesh_order=%u\n",kind,(key>>5)&4095u);}
        }
    }
    original(c,MAIN+0x8826fc);
}
