extern unsigned shen_game_base;
/* Opt-in independent intro candidate. GU owns root movement, native LCM
 * lifetime, camera updates and restoration. FU handler owns its six states.
 * The ordinary accepted controller is unchanged when SHEN_INTRO is absent. */
#include "../behavior-core/fu_intro.c"
#include "intro_music.c"
enum { M1_INTRO=60 };
typedef struct {
    unsigned owner,updates,camera,requested,completed,cancelled,failed,shots;
    FuIntroState source;
    FuQ3MotionState turn;
} ShenIntro;
ShenIntro shen_intro;
/* A scene number can change before the local hunter and his camera have
 * arrived. Observe the native camera update, and invalidate that observation
 * at the original camera reset. This is readiness, not a delay in frames. */
typedef struct {
    unsigned version,camera,player,player_area,scene_area,samples,resets;
    unsigned reset_caller,ready,loss_reason,loss_update,loss_caller;
    unsigned pending_area,previous_area,reset_pending_area,reset_previous_area;
} ShenIntroScene;
ShenIntroScene shen_intro_scene={.version=2};
static unsigned intro_transition_finished(void) {
    ShenIntroScene *s=&shen_intro_scene;
    unsigned world=FIELD(unsigned,shen_game_base+0x188ca48,0);
    s->pending_area=world?FIELD(unsigned char,world,0x4a):256u;
    s->previous_area=world?FIELD(unsigned char,world,0x4b):256u;
    /* Original6A00C0..CC copies current49 to previous4B and pending4A to49.
     * Thus current49/player1054 can already be Area1 before camera reset.
     * Only6A067C/680, AFTER reset6A0668, retire both fields to FF. */
    return s->pending_area==255u && s->previous_area==255u;
}
static unsigned intro_local_player(void) {
    unsigned registry=FIELD(unsigned,shen_game_base+0x1885b58,0);
    /* Same native registry lookup as the accepted back/foot adapters. The
     * cached +2126F48/+58 object used by older external logs is not this API. */
    return registry?((unsigned(*)(unsigned))(shen_game_base+0x276278))(registry):0;
}
void shen_intro_camera_reset(void *camera,unsigned caller) {
    ShenIntroScene *s=&shen_intro_scene;
    s->resets++;s->reset_caller=caller;s->ready=0;
    intro_transition_finished();
    s->reset_pending_area=s->pending_area;s->reset_previous_area=s->previous_area;
    if(shen_intro.requested && !shen_intro.completed && !shen_intro.cancelled
       && shen_intro.camera==(unsigned)camera && !s->loss_reason) {
        s->loss_reason=2;s->loss_update=shen_intro.updates;s->loss_caller=caller;
        shen_intro.failed=2;
        shen_intro_music_stop(shen_intro.owner,5);
    }
}
void shen_intro_camera_sampled(void *camera) {
    const unsigned base=shen_game_base;
    ShenIntroScene *s=&shen_intro_scene;
    unsigned mgr=FIELD(unsigned,base+0x184d750,0);
    if(!mgr || FIELD(unsigned,mgr,0x54)!=(unsigned)camera)return;
    unsigned player=intro_local_player();
    s->samples++;s->camera=(unsigned)camera;s->player=player;
    s->player_area=player?FIELD(unsigned char,player,0x1054):255u;
    s->scene_area=((unsigned(*)(void))(base+0x4971c))();
    shen_intro_music_poll(s->scene_area);
    s->ready=player && FIELD(unsigned,camera,0x85c)==player
        && s->player_area==1u && s->scene_area==1u && intro_transition_finished();
}
unsigned shen_intro_scene_ready(void) {
    ShenIntroScene *s=&shen_intro_scene;
    if(!s->ready || !s->camera || !s->player || !intro_transition_finished())return 0;
    /* Recheck the observed objects: a subsequent transition must not consume
     * a ready observation from a previous camera/player/area. */
    unsigned mgr=FIELD(unsigned,shen_game_base+0x184d750,0);
    return mgr && FIELD(unsigned,mgr,0x54)==s->camera
        && intro_local_player()==s->player
        && FIELD(unsigned,s->camera,0x85c)==s->player
        && FIELD(unsigned char,s->player,0x1054)==1u;
}
static unsigned intro_camera(GuQ3 *g) {
    unsigned mgr=FIELD(unsigned,g->config.game_base+0x184d750,0);
    return mgr?FIELD(unsigned,mgr,0x54):0;
}
static void intro_cancel(GuQ3 *g,void *obj) {
    if(!shen_intro.completed || shen_intro.cancelled)shen_intro_music_stop((unsigned)obj,1);
    if(shen_intro.owner!=(unsigned)obj || !shen_intro.requested || shen_intro.cancelled)return;
    unsigned cam=intro_camera(g);
    if(cam)((void(*)(void *,void *,unsigned,unsigned))(g->config.game_base+0x1d728))((void *)cam,obj,4,1);
    shen_intro.cancelled=1;
}
static void intro_place(GuQ3 *g,void *obj) {
    unsigned rec=FIELD(unsigned,obj,0x1428);
    for(unsigned k=0;k<3;k++) {
        float v=shen_intro.source.position[k]-(k==0?11600.f:k==2?13000.f:0.f);
        FIELD(float,rec,0x40+4*k)=v;FIELD(float,obj,0x40+4*k)=v;
    }
    FIELD(unsigned,rec,0x54)=shen_intro.source.yaw;
    g->motion.yaw=shen_intro.source.yaw;
}
static int intro_submit(GuQ3 *g,void *obj) {
    unsigned cam=intro_camera(g),res=FIELD(unsigned,obj,0x75f8);
    if(!cam || !res)return 0;
    typedef unsigned (__attribute__((pcs("aapcs-vfp"))) *Submit)(void *,void *,unsigned,
        void *,void *,unsigned,unsigned,unsigned,const float *,float);
    /* Owner is retained for native cancellation. World tracks have no target
     * actor, so GU must not add actor transform/position a second time. */
    unsigned ok=((Submit)(g->config.game_base+0x1d4a0))((void *)cam,obj,4,0,(void *)res,70,0,0,0,0.f);
    if(ok){shen_intro.camera=cam;shen_intro.requested=1;intro_music_start((unsigned)obj);}
    return ok;
}
static int intro_tick(GuM1 *s,void *obj,const GuM1Sample *sample,
                      const GuM1Observation *obs,const GuQ3Observation *root) {
    ShenIntro *n=&shen_intro;GuQ3 *g=&s->gu;
    if(n->owner!=(unsigned)obj || !obs || !root)return m1_release(s,BAD_INPUT);
    stop_host(g,obj);
    if(n->failed)return m1_release(s,BAD_INPUT);
    if(!n->requested) {
        if(!shen_intro_scene_ready())return s->phase;
        if(!intro_submit(g,obj)) {
            n->failed=1;return m1_release(s,BAD_INPUT);
        }
    }
    /* Retry only while the first request has not reached native control.
     * A stream replaced by normal GU control must never be forced back. */
    if(!shen_intro_music.starts)intro_music_start((unsigned)obj);
    unsigned cam=intro_camera(g),done=0;
    if(!cam || !FIELD(unsigned char,cam,0x230)
       || FIELD(unsigned,cam,0x24c)!=(unsigned)obj
       || FIELD(unsigned,cam,0x23c)!=4u || FIELD(unsigned char,cam,0x248)!=70u) {
        /* Loss of a request is not proof that the cinematic was displayed. */
        n->failed=3;
        if(!shen_intro_scene.loss_reason) {
            shen_intro_scene.loss_reason=3;
            shen_intro_scene.loss_update=n->updates;
        }
        return m1_release(s,BAD_INPUT);
    }
    n->updates++;
    /* GU type4 retains its last frame until its caller releases it. Active
     * ownership is not completion. This candidate deliberately pairs one
     * source VM update with one accepted monster logic call. GU's wall-time
     * camera dt varies, while this monster uses a fixed debug increment2;
     * letting those advance independently would desynchronize the scene.
     * Own only this request's cursor/rate; original GU samples/draws/restores.
     * The old cursor+20 proves the final track sample actually ran. */
    if(n->requested && cam && FIELD(unsigned,cam,0x24c)==(unsigned)obj
       && FIELD(unsigned,cam,0x23c)==4u && FIELD(unsigned char,cam,0x248)==70u
       ) {
        float end=FIELD(float,cam,0x258),cursor=(float)(n->updates-1u);
        if(cursor>end && FIELD(float,cam,0x250)>=end)done=1;
        FIELD(float,cam,0x254)=cursor>end?end:cursor;
        FIELD(float,cam,0x25c)=0.f;
    }
    const GuClip *clip=clip_for_slot(obs->slot);
    if(!clip)return m1_release(s,UNEXPECTED_CLIP);
    struct Input a={.owned=1,.alive=1,.stage=14,.play_flags=obs->play_flags,
        .current=obs->frame*clip->source_ticks_per_frame,
        .increment=sample->next_frame_increment*clip->source_ticks_per_frame,
        .end=clip->frames*clip->source_ticks_per_frame,
        .loop_start=clip->loop_start<0?0:clip->loop_start*clip->source_ticks_per_frame,
        .suppress=(int)sample->suppress};
    FuIntroInput in={.camera_done=done,.root_z=root->scaled_root_z,.animation=&a};
    unsigned sub=n->source.substate;
    if(sub==0)in.target_yaw=angle(7127.f-5875.f,10005.f-10253.f,0);
    else if(sub==1)in.target_yaw=angle(12961.f-9907.f,10152.f-9164.f,0);
    if(sub==3) {
        n->turn.yaw=FIELD(unsigned,FIELD(unsigned,obj,0x1428),0x54)&65535u;
        FuQ3MotionInput ti={1,sample->suppress,obs->play_flags,n->turn.turn_target,a.current,0};
        FuQ3MotionOutput to;shen_q3_align_step(&n->turn,&ti,&to);
        if(to.clip>=0)play(g,obj,(unsigned)to.clip);
        FIELD(unsigned,FIELD(unsigned,obj,0x1428),0x54)=n->turn.yaw&65535u;
        g->motion.yaw=n->turn.yaw;n->source.yaw=n->turn.yaw;
        in.turn_done=to.finished;
    }
    FuIntroOutput out;shen_fu_intro_step(&n->source,&in,&out);
    if(out.place)intro_place(g,obj);
    if(out.clip>=0)play(g,obj,(unsigned)out.clip);
    if(out.turn_begin) {
        for(unsigned i=0;i<sizeof(n->turn);i++)((unsigned char *)&n->turn)[i]=0;
        unsigned rec=FIELD(unsigned,obj,0x1428);
        n->turn.yaw=FIELD(unsigned,rec,0x54)&65535u;n->turn.speed=1.f;
        float x=FIELD(float,rec,0x40)+11600.f,z=FIELD(float,rec,0x48)+13000.f;
        unsigned target=(angle(11711.f-x,12920.f-z,n->turn.yaw)+0x8000u)&65535u;
        FuQ3MotionInput ti={1,0,1,target,0,0};FuQ3MotionOutput to;
        shen_q3_align_step(&n->turn,&ti,&to);
        /* This intro uses the generic turn helper without action1's rate30.
         * Keep the current rate0 established by the original action setter. */
        n->turn.rate=0;
        if(to.clip>=0)play(g,obj,(unsigned)to.clip);
    }
    g->motion.pose=n->source.pose;
    if(out.shot) {
        struct Event e={3,0,0xe800u,0x8000u};s->requests++;n->shots++;
        int result=s->emit?s->emit(s->user,obj,&e):-1;
        if(result>0)s->accepted++;else if(result==0)s->failed++;else s->unavailable++;
        if(!m1_guard(s,obj,1))return s->phase;
    }
    if(out.finished || out.skip_finish) {
        n->completed=1;intro_cancel(g,obj);
        /* Resume the existing Area1 script's q0 attack, then q3 march.
         * Preserve the cinematic landing; never reset to the SET spawn. */
        for(unsigned i=0;i<sizeof(s->combo);i++)((unsigned char *)&s->combo)[i]=0;
        a.play_flags=1;a.current=0;
        shen_low_combo_step(&s->combo,&a,&s->output);
        s->phase=M1_COMBO;m1_output(s,obj);
    }
    return s->phase;
}
