/* The port owns hitsync:apply at97DDC and partsync:apply outside it.
 * Keep the outer layer and chain the existing inner owner; never bypass or
 * replace host hit synchronization with an unhooked native call. */
static void uninstall(void) {
    for(unsigned i=0;i<COUNT;i++)if(hooks[i].hle && get_hook(MAIN+hooks[i].rva)==hooks[i].hle)
        set_hook(MAIN+hooks[i].rva,hooks[i].rva==0x97ddc?mixed_damage_previous:0);
}
static bool install(void) {
    if(!lookup(MAIN+0xca22c))return false;
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva,owner=get_hook(pc);
        unsigned char bytes[16];SIZE_T got=0;
        bool readable=ReadProcessMemory(GetCurrentProcess(),(void*)(GB+pc),bytes,16,&got) && got==16;
        if(!lookup(pc) || (owner && hooks[i].rva!=0x97ddc) || !room(pc,false) ||
           !readable || memcmp(bytes,abyssal_signatures[i],16)) {
            if(log_line)log_line("[MixedInstall] refused rva=%08x owner=%08x readable=%u signature=%u\n",
                hooks[i].rva,owner,readable,readable && !memcmp(bytes,abyssal_signatures[i],16));
            return false;
        }
        if(hooks[i].rva==0x97ddc)mixed_damage_previous=owner;
    }
    if(!prepare_reactions())return false;
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva,expected=hooks[i].rva==0x97ddc?mixed_damage_previous:0;
        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);
        if(!hooks[i].hle || get_hook(pc)!=expected || !set_hook(pc,hooks[i].hle)) {
            if(log_line)log_line("[MixedInstall] registration failed rva=%08x\n",hooks[i].rva);
            uninstall();return false;
        }
    }
    if(log_line)log_line("[MixedInstall] installed hooks=%u hitsync_previous=%08x outer_partsync=retained\n",
        (unsigned)COUNT,mixed_damage_previous);
    return true;
}
