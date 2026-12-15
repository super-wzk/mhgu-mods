/* Included after the generated quest, terminal and area predicates. */
extern uint32_t ce_quest_bank(uint32_t track);
extern void ce_drop_bank(void);
static bool ce_demo_camera_owned(void);
static struct {
    uint32_t control, bank, id, kind;
    bool accepted, yielded;
} ce_music;

static bool ce_music_owned(void) {
    uint32_t ctrl=read32(MAIN+0x1896f5c);
    return ctrl && ctrl==ce_music.control && read8(ctrl+6805)==1 &&
        ce_music.bank && read32(ctrl+6800)==ce_music.bank &&
        read8(ctrl+6808) && read8(ctrl+6811)==ce_music.kind &&
        read8(ctrl+6814)==4 && read32(ctrl+6816)==ce_music.id;
}
static void ce_music_release(void) {
    uint32_t result=0;
    if(ce_music.accepted && ce_music_owned())
        invoke(0x4e3c1c,ce_music.control,0,0,0,&result);
    memset(&ce_music,0,sizeof ce_music);
}
static void ce_music_sync(void) {
    if(!ce.ready || !ce_music_quest() || ce_music_terminal()) {
        ce_music_release();
        return;
    }
    bool movie=ce.demo.playing && ce_demo_camera_owned();
    uint32_t desired=movie?((ce.demo.scene==50 || ce.demo.scene==62)?0x9e6:0x9e5):ce_music_battle();
    uint32_t ctrl=read32(MAIN+0x1896f5c);
    if(desired!=ce_music.id || ctrl!=ce_music.control) {
        ce_music_release();
        ce_music.id=desired;
        ce_music.kind=movie?14u:0u;
        ce_music.control=ctrl;
    }
    if(!desired || !ctrl || ce_music.yielded)return;
    if(ce_music.accepted) {
        if(!ce_music_owned()){ce_music.accepted=false;ce_music.yielded=true;}
        return;
    }
    ce_music.bank=ce_quest_bank(desired);
    if(!ce_music.bank || read32(ctrl+6800)!=ce_music.bank)return;
    /* A natural BBG1 candidate may have started this exact battle already. */
    if(!ce_music_owned()) {
        uint32_t args[]={ctrl,0,ce_music.kind,4,desired,0},result=0;
        guest_call(NULL,0x4e3478,args,6,NULL,0,&result);
    }
    ce_music.accepted=ce_music_owned();
}
static void ce_music_play_hook(Cpu *c) {
    if(c->r[1]==0 && c->r[2]==0 && (c->r[3]==1 || c->r[3]==4) &&
       ce_music.accepted && ce_music.kind==14 && c->r[0]==ce_music.control &&
       ce.ready && ce.demo.playing && ce_music_quest() && !ce_music_terminal() &&
       ce_demo_camera_owned() && ce_music_owned()) {
        uint32_t track=read32(c->r[13]);
        if(c->r[3]==1 || track==0x9e3 || track==0x9e4)return;
    }
    forward_shared(c,CE_HOST_MUSIC_PLAY,0);
}
