/* FU intro descriptor 089B5E50 selects DATA6444 (EFDEMO51). It is started
 * with the accepted camera, not when the hunter enters GU combat alert.
 * FU demo_finish retains the track through BgmServer state9; do not restart
 * a different track at the camera's final frame. The GU area transition owns
 * subsequent ordinary battle requests. This is an audio adapter, not a FU
 * BgmServer port or a change to monster/hunter awareness. */
typedef struct {
    unsigned owner,control,active,starts,stops,reason,missing;
} ShenIntroMusic;
ShenIntroMusic shen_intro_music;

static unsigned intro_music_control(void) {
    /* Two original GU callers 240FA0/386348 resolve GOT1838BE0 to1896F5C. */
    return FIELD(unsigned,shen_game_base+0x1896f5c,0);
}
static unsigned intro_music_ours(unsigned ctl) {
    return ctl && FIELD(unsigned char,ctl,0x1a98)
        && FIELD(unsigned char,ctl,0x1a9e)==1u
        && FIELD(unsigned,ctl,0x1aa0)==0x9f2u;
}
void shen_intro_music_stop(unsigned owner,unsigned reason) {
    ShenIntroMusic *s=&shen_intro_music;
    if(!s->active || (owner && s->owner!=owner))return;
    unsigned ctl=intro_music_control();
    /* Never stop the Area2 theme, result music, or another owner's stream. */
    if(ctl==s->control && intro_music_ours(ctl))
        ((void(*)(unsigned,unsigned))(shen_game_base+0x4e3c1c))(ctl,0);
    s->active=0;s->stops++;s->reason=reason;
}
void shen_intro_music_poll(unsigned area) {
    ShenIntroMusic *s=&shen_intro_music;
    if(!s->active)return;
    unsigned ctl=intro_music_control();
    if(ctl!=s->control || !intro_music_ours(ctl)) {
        s->active=0;s->reason=4;return; /* native sound control superseded us */
    }
    if(area!=1u)shen_intro_music_stop(0,2);
}
static void intro_music_start(unsigned owner) {
    ShenIntroMusic *s=&shen_intro_music;
    unsigned ctl=intro_music_control();
    extern unsigned shen_music_resource(void);
    unsigned res=shen_music_resource();
    extern void shen_intro_music_release(unsigned);
    shen_intro_music_release(res);
    if(!ctl || !res || !FIELD(unsigned,ctl,0x1a84)) {s->missing++;return;}
    if(s->active && s->owner==owner && intro_music_ours(ctl))return;
    shen_intro_music_stop(0,3);
    /* Native wrapper supplies follow-up FFFF. Kind14 is GU's generic stream
     * request (original callers386360/3EF54C); ch0 is music, slot1 battle.
     * Native code owns start/replace, mute/pause, output and stream lifetime. */
    ((void(*)(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned))
        (shen_game_base+0x4e3478))(ctl,0,14,1,0x9f2u,0);
    if(intro_music_ours(ctl)) {
        s->owner=owner;s->control=ctl;s->active=1;s->starts++;s->reason=0;
    } else s->missing++;
}
