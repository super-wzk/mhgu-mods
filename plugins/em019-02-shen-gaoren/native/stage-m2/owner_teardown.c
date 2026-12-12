/* Included by native_shell.c for the area1 development candidate.
 * Retire this owner's private, registered shells BEFORE owner destruction.
 * The native manager retains deletion/ref-release ownership. Never free a
 * registered object here; never inspect unknown shell/parameter extensions.
 * Serial main-thread teardown only, outside an active shell request.
 */
ShnU32 shen_native_retire_owner(ShenNativeContext *c,void *owner) {
    if(!c || c->magic!=MAGIC || !owner || c->busy)return 0;
    void *mgr=P((void *)(c->base+0x1892550),0);
    if(!mgr)return 0;
    ShnU32 count=0;
    for(ShnU32 i=0;i<144;i++) {
        void *s=P(mgr,0x6d8c+4*i);
        if(!s || P(s,0)!=c->shell_vt+2)continue;
        Meta *m=meta(s);void *p=P(s,0x136c);
        if(m->ctx!=c || m->destroyed || m->terminal || !owns(c,p) || P(p,12)!=owner)continue;
        shen_native_kill(s);count++;
    }
    return count;
}
