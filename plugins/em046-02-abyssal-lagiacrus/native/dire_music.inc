extern unsigned dire_intro_bank(void);
extern void dire_drop_bank(void);
static void runtime_intro_audio_start(void) {
    if(runtime_intro.audio_queued)return;
    unsigned mgr=read32(MAIN+0x1896f38);
    if(!mgr)return;
    unsigned stqr=dire_intro_bank();
    if(!stqr)return;
    /* BF13B8 rejects full queues before advancing the 64-byte producer slot.
     * Only latch submission. The mixer consumes the request asynchronously. */
    unsigned next=read32(mgr+0x318c4);
    if(!next || read32(mgr+0x318c8)>=read32(mgr+0x31884))return;
    unsigned args[]={mgr,stqr,0x9e8u,0xffffffffu,0,0},res=0;
    runtime_native(0xbf1364,args,6,&res);
    if(read32(mgr+0x318c4)!=next) {
        runtime_intro.audio_queued=true;
        runtime_intro.audio_stqr=stqr;
    }
}
static void runtime_intro_audio_stop(bool immediate) {
    unsigned mgr=read32(MAIN+0x1896f38),stqr=runtime_intro.audio_stqr,res=0;
    if(runtime_intro.audio_queued && mgr && stqr) {
        if(immediate) {
            unsigned args[]={mgr,stqr,0x9e8u,0xffffffffu,0};
            runtime_native(0xbf178c,args,5,&res);
        } else {
            unsigned args[]={mgr,stqr,0x9e8u,0xffffffffu,500u,0};
            runtime_native(0xbf1af8,args,6,&res);
        }
    }
    runtime_intro.audio_queued=false;
    runtime_intro.audio_stqr=0;
    dire_drop_bank();
}
