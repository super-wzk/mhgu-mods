/* em07.ovl 6934..6c28. Coordinates below already use m51 area 1's origin.
 * A camera belongs to this actor only after GU retains and activates its LCM.
 * No guessed event flags, control locks or second scene clock. */
enum AshShot { ASH_WAIT, ASH_ESTABLISH, ASH_WALK, ASH_RISE, ASH_WATCH,
               ASH_SWING, ASH_LOWER, ASH_END, ASH_DONE };
static struct {
    unsigned owner,camera,stage,skip_ready;
    float cursor;
} ash_film;

static unsigned ash_cam(void) {
    unsigned mgr=AW(main_base,0x184d750);
    return mgr?AW(mgr,0x54):0;
}
static int ash_owns_cam(unsigned a) {
    unsigned c=ash_film.camera;
    return c && c==ash_cam() && ash_film.owner==a && AB(c,0x230)
        && AW(c,0x24c)==a && AW(c,0x23c)==4 && AB(c,0x248)==70;
}
static void ash_cut(unsigned a) {
    if(ash_film.owner!=a)return;
    unsigned cam=ash_film.camera;
    int owns=ash_owns_cam(a);
    ash_film.camera=0;ash_film.stage=ASH_DONE;
    if(owns)AG(unsigned(*)(unsigned,unsigned,unsigned,unsigned),0x1d728)(cam,a,4,1);
}
static unsigned ash_dtor0(unsigned a) {
    ash_env_end(a);
    ash_cut(a);
    if(ash_film.owner==a)ash_film.owner=0;
    return AG(AshCall,0xd78344)(a);
}
static unsigned ash_dtor1(unsigned a) {
    ash_env_end(a);
    ash_cut(a);
    if(ash_film.owner==a)ash_film.owner=0;
    return AG(AshCall,0xd78440)(a);
}
static void ash_place(unsigned a,float x,float z,unsigned yaw) {
    unsigned s=AW(a,5160);
    AF(s,64)=AF(a,64)=x;
    AF(s,68)=AF(a,68)=ash_ground[1];
    AF(s,72)=AF(a,72)=z;
    AW(s,84)=yaw;
}
static void ash_resume(unsigned a,unsigned skipped) {
    ash_cut(a);
    /* FU 6be4..6c18, subspecies event 159h. The first waypoint is
     * already behind the cinematic landing. Continue directly to point 1. */
    /* The native rise and lower already contribute -685.59 and -700
     * along yaw 9696. Do not teleport again in the hunter's first frame. */
    if(skipped)ash_place(a,889.7001953125f,-3078.7998046875f,9696);
    ash.leg=1;ash.phase=MARCH;
    ash_request(a,2,1,8,0);
}
static void ash_shot(unsigned a,unsigned stage,unsigned group,unsigned slot) {
    ash_film.stage=stage;
    /* No combat events in the area-1 demonstration. Native 755B4 still
     * initializes the action; row FF leaves the contact channels unbound. */
    ash_request(a,group,slot,255,0);
}
static unsigned ash_demo_step(unsigned a) {
    unsigned r=AG(AshCall,0xd789f4)(a);
    if(AB(a,29664)==0)AG(AshTwo,0x82524)(a,0);
    return r;
}
/* The FU script explicitly replaces eye and aim at these keys. GU's
 * AFE6D4 interpolates between adjacent vector keys for a fractional cursor.
 * Keep the fraction on the film clock, never interpolate across a cut. */
static void ash_submit_sample(unsigned cam) {
    static const unsigned short cuts[]={120,190,373,456,528,580,671,763,814,873,922,993,1003,1123,1333,1383,1503,1578,1653,1833};
    float t=ash_film.cursor;
    for(unsigned i=0;i<sizeof(cuts)/sizeof(cuts[0]);i++){
        if(t<cuts[i]){
            if(t>cuts[i]-1)t=cuts[i]-1;
            break;
        }
    }
    AF(cam,0x254)=t;
    AF(cam,0x25c)=0;
}
static void ash_pose_time(unsigned a) {
    /* The four native clips share the FU lengths (excluding endpoint).
     * Drive the camera from the live primary samples and the native
     * upright wait timer. A transition still showing the old clip must
     * not be mistaken for the last sample of the new shot. */
    unsigned clip=FIELD(u16,a,1204);
    float sample=AF(a,1280),elapsed;
    switch(ash_film.stage) {
    case ASH_RISE: if(clip!=30)return;elapsed=sample;break;
    case ASH_WATCH: if(clip!=31)return;elapsed=992.f-AF(AW(a,5160),444);break;
    case ASH_SWING: if(clip!=0x202)return;elapsed=992.f+sample;break;
    case ASH_LOWER: if(clip!=32)return;elapsed=1590.f+sample;break;
    case ASH_END: ash_film.cursor=AF(ash_film.camera,0x258);return;
    default:return;
    }
    float next=1003.f+elapsed*(1010.f/2226.f);
    if(next>ash_film.cursor && next<2013.f)ash_film.cursor=next;
}
static unsigned ash_intro_tick(unsigned a) {
    unsigned s=AW(a,5160);
    unsigned started=ash_film.stage==ASH_WAIT;
    if(started) {
        unsigned player=intro_local_player();
        if(player && AB(player,4180)>=2 && AB(player,4180)<=5) {
            /* The hunter took a different exit. Never strand the siege. */
            ash_cut(a);ash_choose(a);return ash_demo_step(a);
        }
        if(!shen_intro_scene_ready()) {
            if(FIELD(u16,a,29664)!=1 || !ash.expected)ash_shot(a,ASH_WAIT,1,0);
            return ash_demo_step(a);
        }
        unsigned cam=ash_cam();
        if(!cam || AB(cam,0x230) || !fort_intro_submit(main_base,cam,(void *)a)) {
            ash_cut(a);ash_choose(a);return ash_demo_step(a);
        }
        ash_film.camera=cam;
        if(!ash_owns_cam(a)){
            ash_cut(a);ash_choose(a);return ash_demo_step(a);
        }
        /* Like the fortress intro, submit the pending sample to GU
         * and let 1DF60 publish the consumed sample at +250. */
        ash_film.cursor=0.f;
        ash_place(a,-3450,-3690,16633);
        ash_shot(a,ASH_ESTABLISH,1,0);
    }
    unsigned cam=ash_film.camera,pl=intro_local_player();
    if(!ash_owns_cam(a) || !intro_transition_finished() || !pl || AB(pl,4180)!=1) {
        ash_resume(a,1);return ash_demo_step(a);
    }
    /* GU's native Pad snapshot, before weapon filtering. Ignore B already
     * held on entry. Do not intercept input from another hunter or scene. */
    if(!(AW(pl,5116)&0x80))ash_film.skip_ready=1;
    unsigned skipped=ash_film.skip_ready && (AW(pl,5124)&0x80);
    unsigned stage=ash_film.stage;
    if(skipped || (stage==ASH_END && AF(cam,0x250)>=AF(cam,0x258))) {
        ash_resume(a,skipped);return ash_demo_step(a);
    }
    if(!started && stage<=ASH_WALK && AF(a,28)>0.f)
        ash_film.cursor+=AF(a,28)*.5f;
    if(stage==ASH_ESTABLISH && ash_film.cursor>=240.f) {
        ash_shot(a,ASH_WALK,2,1);
    } else if(stage==ASH_WALK && ash_film.cursor>=1003.f) {
        /* The change to (13600,10750) belongs to the new view. Submit
         * both in the same actor update, never on the walk's early exit. */
        ash_film.cursor=1003.f;
        ash_place(a,2000,-2250,9696);
        ash.leg=1;
        ash_shot(a,ASH_RISE,1,2);
    } else if(AB(a,29664)==0) {
        switch(stage) {
        case ASH_RISE:ash_shot(a,ASH_WATCH,1,0);break;
        case ASH_WATCH:ash_shot(a,ASH_SWING,7,1);break;
        case ASH_SWING:ash_shot(a,ASH_LOWER,1,3);break;
        case ASH_LOWER:ash_shot(a,ASH_END,1,0);break;
        default:ash_shot(a,stage,1,0);break;
        }
    }
    if(ash_film.stage==ASH_WALK)ash_target(a);
    unsigned first=AB(s,417)==0;
    unsigned r=ash_demo_step(a);
    /* 1:0 is the Lao posture-dependent idle. Keep the two FU durations
     * instead of repeating the native 300-sample idle during a shot. */
    if(first && FIELD(u16,a,29664)==1) {
        if(ash_film.stage==ASH_ESTABLISH)AF(s,444)=480.f;
        if(ash_film.stage==ASH_WATCH)AF(s,444)=400.f;
    }
    ash_pose_time(a);
    ash_submit_sample(cam);
    return r;
}
