/* Source20B3C60/quest.stqr; transport reused from fortress intro_music.c.
 * STQR readiness and native channel state, never a request's void return,
 * determine ownership. WaterAudio remains the preceding SELECT/PLAY owner. */
static uint32_t music_select_previous,music_play_previous;
static struct {
    uint32_t control,id;
    bool accepted,yielded;
} ce_music;

static bool ce_music_quest(void) {
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    uint32_t world=read32(MAIN+0x188ca48);
    return (id==CE_QUEST_PRIMARY || id==CE_QUEST_STORY || id==CE_QUEST_GOLDBEARD) && world && read8(world+0x48)==1;
}
static bool ce_music_terminal(void) {
    /* Exact native3A358C getter used by4E6174 for result selection. */
    uint32_t q=read32(MAIN+0x188ad90),info=q?read32(q+0xa4):0;
    return (info && read8(info+0x15)!=0) ||
        (ce.ready && (read8(ce.actor+0x73e0)==11 || read8(ce.actor+0x73e0)==12));
}
static uint32_t ce_music_battle(void) {
    uint32_t world=read32(MAIN+0x188ca48);
    unsigned area=world?read8(world+0x49):255;
    return area==3?0x9e4:(area==1 || area==2?0x9e3:0);
}
static bool ce_music_owned(void) {
    uint32_t ctrl=read32(MAIN+0x1896f5c);
    return ctrl && ctrl==ce_music.control && read8(ctrl+0x1a98) &&
        read8(ctrl+0x1a9e)==1 && read32(ctrl+0x1aa0)==ce_music.id;
}
static void ce_music_release(void) {
    uint32_t result=0;
    if(ce_music.accepted && ce_music_owned())
        invoke(0x4e3c1c,ce_music.control,0,0,0,&result);
    memset(&ce_music,0,sizeof ce_music);
}
static void ce_music_sync(void) {
    if(!ce_music_quest() || !ce.ready || ce_music_terminal()) {ce_music_release();return;}
    uint32_t desired=ce.demo.playing?(ce.demo.scene==50?0x9e6:0x9e5):ce_music_battle();
    if(desired!=ce_music.id) {ce_music_release();ce_music.id=desired;}
    if(!desired || ce_music.yielded)return;
    if(ce_music.accepted) {
        if(!ce_music_owned()){ce_music.accepted=false;ce_music.yielded=true;}
        return;
    }
    uint32_t ctrl=read32(MAIN+0x1896f5c),result=0;
    if(!ctrl || !read32(ctrl+0x1a84))return;
    /*14 protects accepted movies from native kind0 battle replacement;
     * battle uses native kind0 and native pause/fade/output lifecycles. */
    uint32_t args[]={ctrl,0,ce.demo.playing?14u:0u,1,desired,0};
    if(guest_call(NULL,0x4e3478,args,6,NULL,0,&result)) {
        ce_music.control=ctrl;
        ce_music.accepted=ce_music_owned();
    }
}
static void ce_music_select_hook(Cpu *c) {
    uint32_t has=c->r[2],id=c->r[3],entry=c->r[1];
    bool ours=ce_music_quest() && entry && (read32(entry)&255)==58 && !ce_music_terminal();
    forward_shared(c,CE_HOST_MUSIC_SELECT,music_select_previous);
    uint32_t theme=ours?ce_music_battle():0;
    if(theme){*(uint8_t *)(GB+has)=1;put32(id,theme);}
}
static void ce_music_play_hook(Cpu *c) {
    /* Only suppress ordinary battle requests during an accepted camera.
     * Result/failed/other channels always reach WaterAudio and native code.
     * Keep battle selection distinct from demo IDs:4E5B5C must not change
     * the movie's kind14 to kind0 merely because the IDs matched. */
    if(ce_music_quest() && !ce_music_terminal() && ce.demo.playing &&
       c->r[1]==0 && c->r[2]==0 && c->r[3]==1)return;
    forward_shared(c,CE_HOST_MUSIC_PLAY,music_play_previous);
}
