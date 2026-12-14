static uint32_t ab_prev_owner[sizeof hooks/sizeof hooks[0]];
static void uninstall(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        if(hooks[i].hle && get_hook(pc)==hooks[i].hle) {
            set_hook(pc, ab_prev_owner[i]);
            hooks[i].hle=0;
        }
    }
}
static bool install(void) {
    if(!lookup(MAIN+0xca22c))return false;
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva, owner=get_hook(pc);
        bool is_interp=mg001_is_interp_stub(owner, pc);
        if(!lookup(pc) || !room(pc,false)) return false;
        if(owner && !is_interp && hooks[i].rva!=0x97ddcu) {
            if(log_line)log_line("[WaterAbyssal] refused rva=%08x owner=%08x\n",hooks[i].rva,owner);
            return false;
        }
        ab_prev_owner[i]=owner;
        if(hooks[i].rva==0x97ddcu) mixed_damage_previous=owner;
    }
    if(!prepare_reactions())return false;
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);
        if(!hooks[i].hle || get_hook(pc)!=ab_prev_owner[i] || !set_hook(pc,hooks[i].hle)) {
            uninstall(); return false;
        }
    }
    if(log_line)log_line("[WaterAbyssal] MG001 unified installed hooks=%u (11582 + 11503 + nando141)\n",(unsigned)COUNT);
    return true;
}
