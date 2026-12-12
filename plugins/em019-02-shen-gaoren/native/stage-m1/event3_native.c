/* GU engine connections for the bounded FU event3 path. Only private shells.
 * Full-quest Area5 uses source finite-candidate height selection; elsewhere
 * GU's downward query is not claimed equivalent to FU terrain selection.
 * No visual/acid identity, FU auxiliary accumulation or rehit parity claimed. */
#include "event3_native.h"
#include "../behavior-core/gu_shen_attachment.c"
#ifdef SHEN_FULL_QUEST
#include "../stage-m4/projectile_ground.c"
#endif
#define EF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
typedef struct {
    ShenEvent3State fu;
    float unit;
    unsigned armed, power;
    unsigned hit_result, hit_flags, hit_target;
#ifdef SHEN_PROJECTILE_VISUAL
    unsigned visual[112]; /* checked against compiled runtime size at setup */
    unsigned visual_owner,visual_pitch,visual_yaw,visual_area;
#endif
} EventState;
#ifdef SHEN_PROJECTILE_VISUAL
#include "../stage-m4/projectile_secondary_manager.h"
extern unsigned shen_projectile_visual_size(void);
extern unsigned __attribute__((pcs("aapcs"))) shen_projectile_visual_begin(void *,unsigned,unsigned,float,const float *,const unsigned *,unsigned,unsigned);
extern void shen_projectile_visual_step(void *,const float *,unsigned);
extern void shen_projectile_visual_stop(void *);
#endif
typedef float (__attribute__((pcs("aapcs-vfp"))) *HardTrig)(float);
typedef float (__attribute__((pcs("aapcs-vfp"))) *Ground)(void *,const float *,const float *,unsigned,unsigned char *,void *,unsigned);
typedef void (__attribute__((pcs("aapcs-vfp"))) *Arm)(void *,unsigned,int,int,unsigned,unsigned,unsigned,float);
extern unsigned shen_gu_owned_attack_tick(void *,unsigned,void *,unsigned,unsigned);
#ifdef SHEN_ATTACK_LAB
extern void shen_lab_point(unsigned,void *,const float *,unsigned);
#endif
/* Only used synchronously on the engine main thread during initialization. */
static unsigned trig_base;
static float sine(float x) {return ((HardTrig)(trig_base+0x13efde8))(x);}
static float cosine(float x) {return ((HardTrig)(trig_base+0x13efdf4))(x);}
static void *owner(void *shell) {
    void *p=EF(void *,shell,0x136c);return p?EF(void *,p,12):0;
}
static int alive(void *shell) {
    void *o=owner(shell);if(!o)return 0;
    unsigned status=EF(unsigned,o,12)&7;
    void *r=EF(void *,o,0x1428);
    return (status==1 || status==2) && r && EF(int,r,0x370)>0;
}
static void log_event(ShenEventNative *c,void *shell,EventState *s,unsigned kind) {
    ShenEventNativeLog *l=&c->logs[c->log_head];
    l->sequence=++c->log_sequence;l->kind=kind;l->shell=(unsigned)shell;
    l->owner=(unsigned)owner(shell);l->phase=s->fu.phase;l->reason=s->fu.reason;
    l->moves=s->fu.moves;l->descriptor_calls=s->fu.descriptor_calls;
    l->armed=s->armed;l->power=s->power;l->native_enabled=EF(unsigned char,shell,0x13ad);
    for(unsigned i=0;i<3;i++){l->position[i]=s->fu.position[i];l->previous[i]=s->fu.previous[i];}
    l->hit_result=s->hit_result;l->hit_flags=s->hit_flags;l->hit_target=s->hit_target;
    l->state88=s->fu.event_state88;l->step89=s->fu.event_step89;l->hit16=s->fu.hit16;
    l->hit_requests=s->fu.hit_requests;l->hit_dispatches=s->fu.hit_dispatches;
    c->log_head=(c->log_head+1)%64;
    if(c->log_count<64)c->log_count++;else c->log_dropped++;
}
unsigned shen_event3_native_log_pop(ShenEventNative *c,ShenEventNativeLog *out,unsigned cap) {
    unsigned n=cap<c->log_count?cap:c->log_count;
    for(unsigned i=0;i<n;i++) {
        const volatile unsigned char *src=(const volatile unsigned char *)&c->logs[(c->log_head+64-c->log_count+i)%64];
        volatile unsigned char *dst=(volatile unsigned char *)(out+i);
        for(unsigned j=0;j<sizeof(*out);j++)dst[j]=src[j];
    }
    c->log_count-=n;return n;
}
static void positions(void *shell,EventState *s) {
    /* This event has no AI navigation/root mover. These two world endpoints
     * are owned exclusively here; previous is the immediately prior FU step. */
    for(unsigned i=0;i<3;i++) {
        EF(float,shell,0x40+4*i)=s->fu.position[i];
        EF(float,shell,0x1000+4*i)=s->fu.previous[i];
    }
}
typedef struct { ShenEventNative *context;void *shell;float unit; } HeightContext;
static int ground(void *user,const float *p,float *y) {
    HeightContext *h=user;unsigned base=h->context->main_base;
#ifdef SHEN_FULL_QUEST
    if(EF(unsigned char,h->shell,0x1054)==5)
        return shen_projectile_stage12_ground(p,h->unit,y);
#endif
    void *mgr=EF(void *,base+0x21270e0,0);if(!mgr)return 0;
    unsigned char hit=0;
    unsigned flags=((unsigned (*)(void *))(base+0x4a2a8c))(h->shell);
    float v=((Ground)(base+0x183ad0))(mgr,p,0,EF(unsigned char,h->shell,0x1054),&hit,0,flags);
    if(!hit || !__builtin_isfinite(v))return 0;
    *y=v;return 1;
}
#ifdef SHEN_PROJECTILE_VISUAL
static void present(void *user,const ShenEvent3State *fu,unsigned phase,unsigned mode) {
    EventState *s=user;
    if(phase==E3_PRESENT_CHILDREN){shen_projectile_visual_step(s->visual,fu->position,fu->subtype);return;}
    ShenSecondaryEvent e={.owner=s->visual_owner,.phase=phase,.subtype=fu->subtype,
        .event_area=s->visual_area,.view_area=((unsigned(*)(void))(trig_base+0x4971c))(),
        .mode=mode,.pitch=s->visual_pitch,.yaw=s->visual_yaw,.counter=fu->counter,.unit=s->unit};
    const float *p=phase==E3_PRESENT_CONTACT?fu->contact_position:fu->position;
    for(unsigned j=0;j<3;j++)e.position[j]=p[j];
    shen_secondary_event(&e);
}
#endif
static int step(ShenEventNative *c,void *shell,EventState *s) {
    HeightContext h={c,shell,s->unit};
#ifdef SHEN_PROJECTILE_VISUAL
    s->visual_area=EF(unsigned char,shell,0x1054);
    int result=shen_event3_move_present(&s->fu,s->unit,ground,&h,present,s);
    if(!result)shen_projectile_visual_stop(s->visual);
#else
    int result=shen_event3_move(&s->fu,s->unit,ground,&h);
#endif
    positions(shell,s);log_event(c,shell,s,2);
#ifdef SHEN_ATTACK_LAB
    /* Finite point markers leave a short visible trail; they own no attacks. */
    shen_lab_point(c->main_base,owner(shell),s->fu.position,0);
#endif
    return result;
}
static int setup(void *user,void *shell,void *state,const void *seed,unsigned bytes) {
    ShenEventNative *c=user;EventState *s=state;
    if(bytes!=sizeof(ShenEvent3Seed) || c->debug_cadence!=SHEN_EVENT_DEBUG_GU_PASSES || !alive(shell))return 0;
    trig_base=c->main_base;s->unit=((const ShenEvent3Seed *)seed)->world_unit;
    if(!shen_event3_initialize(&s->fu,seed,sine,cosine))return 0;
#ifdef SHEN_PROJECTILE_VISUAL
    if(shen_projectile_visual_size()>sizeof(s->visual))return 0;
    float landing[3]={0};
    if(s->fu.subtype==8)for(unsigned k=0;k<3;k++)landing[k]=s->fu.target[k]+(k==1?20.f*s->unit:0);
    /* Source has three RNG calls. These are fixed DEBUG inputs until GU RNG
     * stream ownership and FU initialization draw order are jointly checked. */
    const unsigned random[3]={0x1234,0x1234,0x1234};
    const ShenEvent3Seed *vseed=seed;
    s->visual_owner=(unsigned)owner(shell);s->visual_pitch=vseed->pitch;s->visual_yaw=vseed->yaw;
    if(!shen_projectile_visual_begin(s->visual,(unsigned)owner(shell),s->fu.subtype,
        s->unit,landing,random,vseed->pitch,vseed->yaw))return 0;
#endif
#ifdef SHEN_MARCH_ROUTE
    if(s->fu.subtype==8) {
        /* Same virtual area setter as native4A253C..54; never write owner area. */
        unsigned vt=EF(unsigned,shell,0);
        ((void(*)(void *,unsigned))EF(unsigned,vt,0xa4))(shell,5);
    }
#endif
    /* Do not import default GU owner modifiers or model scale into the event. */
    EF(unsigned char,shell,0x15ac)=0;
    for(unsigned i=0;i<3;i++)EF(float,shell,0x60+4*i)=1.f;
    EF(float,shell,0x13bc)=s->unit;
    log_event(c,shell,s,1);
    return step(c,shell,s); /* FU immediate birth move; no descriptor tick */
}
static void move(void *user,void *shell,void *state) {
    ShenEventNative *c=user;EventState *s=state;
    if(!alive(shell)){shen_native_kill(shell);return;}
    if(EF(float,shell,0x1c)<=0)return;
    if(!step(c,shell,s))shen_native_kill(shell);
}
static int event_power(ShenEventNative *c,EventState *s) {
    if(!shen_event3_attack_power(c->fu_owner_multiplier,s->fu.percent77,&s->power))return 0;
#ifdef SHEN_MARCH_ROUTE
    /* Original descriptor byte2: 150 for5/8 versus120 for3. */
    if(s->fu.subtype==5 || s->fu.subtype==8) {
        float value=150.f*c->fu_owner_multiplier;
        if(!__builtin_isfinite(value) || value>32767.f)return 0;
        s->power=(unsigned)value;
    }
#endif
    return 1;
}
static void prepare(void *user,void *shell,void *state) {
    ShenEventNative *c=user;EventState *s=state;
    if(s->fu.terminal || !alive(shell)){shen_native_kill(shell);return;}
    if(EF(float,shell,0x1c)<=0)return;
    shen_event3_descriptor(&s->fu);
    if(s->fu.phase!=2) {
        ((void (*)(void *))(c->main_base+0x4a2a50))(shell);return;
    }
    if(!event_power(c,s)) {
        shen_event3_end(&s->fu,E3_BAD_INPUT);shen_native_kill(shell);return;
    }
    if(!s->armed) {
        s->armed=1; /* attempt once; native disabling cannot resurrect */
        if(((int (*)(void *))(c->main_base+0x4a2744))(shell)!=1) {
            shen_native_kill(shell);return;
        }
        ((Arm)(c->main_base+0x43b51c))(shell,0,0,0,31,2,65535,s->unit);
        if(!EF(unsigned char,shell,0x13ad)) {shen_native_kill(shell);return;}
        /* Family scalar must be 1; independent unit conversion belongs to HTS
         * coefficient, never the owner scale or world-position coordinates. */
        EF(float,shell,0x13bc)=s->unit;
    }
    EF(short,shell,0x13e0)=(short)s->power;
    log_event(c,shell,s,3);
}
static void tick(void *user,void *attack,void *shell,void *state,unsigned terminal) {
    ShenEventNative *c=user;EventState *s=state;
    if(!alive(shell)) {shen_native_kill(shell);terminal=1;}
    if(!terminal && !event_power(c,s)) {
        shen_event3_end(&s->fu,E3_BAD_INPUT);shen_native_kill(shell);terminal=1;
    }
    if(!terminal)EF(short,shell,0x13e0)=(short)s->power;
    shen_gu_owned_attack_tick(attack,c->main_base,shell,s->fu.phase,terminal||s->fu.terminal);
    log_event(c,shell,s,4);
}
static void kill(void *user,void *shell,void *state) {
    EventState *s=state;shen_event3_end(&s->fu,E3_ENGINE_END);log_event(user,shell,s,5);
#ifdef SHEN_PROJECTILE_VISUAL
    shen_projectile_visual_stop(s->visual);
#endif
}
static void destroy(void *user,void *shell,void *state,unsigned stage) {
#ifdef SHEN_PROJECTILE_VISUAL
    shen_projectile_visual_stop(((EventState*)state)->visual);
#endif
    if(stage>=2) {EventState *s=state;shen_event3_end(&s->fu,E3_ENGINE_END);log_event(user,shell,s,6);}
}
static void target_result(void *user,void *shell,void *state,unsigned result,unsigned flags,void *target) {
    ShenEventNative *c=user;EventState *s=state;
    s->hit_result=result;s->hit_flags=flags;s->hit_target=(unsigned)target;
    /* Only the retained target result on this native path. The rollback bit
     * is essential even if restored old result==2 and old target==this target.
     * GU reduction/HP/cooldown stay native. No kill, rearm or timer restart. */
    int accept=!(flags&0x8000) && result==2 && target &&
        EF(void *,shell,0x13a8+0xb0)==target && s->armed &&
        EF(unsigned char,shell,0x13ad) && !s->fu.terminal &&
        s->fu.phase==2 && alive(shell);
    if(accept)shen_event3_hit_context(&s->fu);
    log_event(c,shell,s,accept?7:8);
}
static const ShenNativeOps ops={setup,move,tick,kill,destroy,prepare,target_result};
const ShenNativeOps *shen_event3_native_ops(void) {return &ops;}
unsigned shen_event3_native_state_size(void) {return (sizeof(EventState)+255u)&~255u;}
int shen_event3_native_emit(void *user,void *obj,const ShenEventRequest *e) {
    ShenEventNative *c=user;
    if(!c || !obj || !e ||
#ifdef SHEN_MARCH_ROUTE
       (e->kind!=3 && e->kind!=5 && e->kind!=8) || (e->kind!=8 && e->variant!=0) ||
#else
       e->kind!=3 || e->variant!=0 ||
#endif
       c->debug_cadence!=SHEN_EVENT_DEBUG_GU_PASSES)return -1;
    unsigned ignored;
    if(!shen_event3_attack_power(c->fu_owner_multiplier,0,&ignored))return -1;
    float matrix[16];ShenEvent3Seed seed;
#ifdef SHEN_MARCH_ROUTE
    if(e->kind==8) {for(unsigned i=0;i<3;i++)seed.position[i]=0;}
    else
#endif
    {
        ((void (*)(void *,unsigned,float *))(c->main_base+0xc1660))(obj,143,matrix);
        if(!shen_attachment_point(matrix,c->model_unit,seed.position))return -1;
    }
    void *record=EF(void *,obj,0x1428);if(!record)return -1;
    seed.pitch=e->angle90&65535u;seed.yaw=EF(unsigned,record,0x54)+(e->yaw_offset&65535u);
    seed.world_unit=c->world_unit;
#ifdef SHEN_MARCH_ROUTE
    seed.subtype=e->kind;seed.sequence=e->variant;
    if(e->kind==8) {seed.yaw=e->yaw_offset;for(unsigned i=0;i<3;i++)seed.position[i]=0;}
#endif
    ShenNativeRequest r;
    for(unsigned i=0;i<sizeof(r);i++)((volatile unsigned char *)&r)[i]=0;
    r.owner=obj;r.kind=0;r.field_3c=65535;
    r.seed=&seed;r.seed_bytes=sizeof(seed);r.flag=1;
    for(unsigned i=0;i<3;i++)r.position[i]=seed.position[i];
    return shen_native_post(c->native,&r)?1:0;
}
