/* uShell001 kinds104..107 only: actual21872E8/27B3304/27B19B4/27B262C.
 * Explosion visuals originate in054 contact; these four child kinds do not
 * create a second effect. Native collision manager owns attack-window expiry. */
#ifndef DIRE_SHELL001_H
#define DIRE_SHELL001_H
#include "dire_shell054_active.h"
#include "dire_shell005.h"
typedef struct {unsigned owner,kind,area,serial;float position[3];} DireShell001Launch;

/* Preserve the existing four private rows; source005's water-impact and
 * sweep children append to the same root. These source kinds share the
 * ordinary001 updater, not its special kind8/18/54/84/91 controllers. */
static inline unsigned dire_shell001_row(unsigned kind) {
    if(kind>=104 && kind<=107)return kind-104;
    if(kind>=71 && kind<=75)return kind-71+4;
    if(kind==82)return 14; /* appended after native054 rows12/13 */
    return UINT32_MAX;
}
/* Source families remain distinct even when GU class231 carries both. */
static inline unsigned dire_shell_carrier_row(unsigned family,unsigned kind) {
    return family==54?(kind<4?12+kind:UINT32_MAX):
        family==3?(kind==22?17:kind==18?18:kind==21?19:UINT32_MAX):
        family==5?dire_shell005_row(kind):family==1?(kind==82?16:dire_shell001_row(kind)):UINT32_MAX;
}
static inline unsigned dire_shell001_hit_flags(unsigned kind) {
    /*27B2464 uses source owner-kind1 for73/75: flags17, mode2. */
    return kind==73 || kind==75?0x17u:0x1fu;
}
typedef struct {
    DireShell001Launch launch;float previous[3],time,previous_time;
    unsigned effect;uint8_t phase,subphase,live;
} DireShell001;
typedef enum {
    DS001_RESET,DS001_OWNER,DS001_CONTACT_INIT,DS001_ARM,DS001_SERIAL,
    DS001_BASE,DS001_CLEAR,DS001_CONTACT_END,DS001_REMOVE_EFFECT,DS001_RETIRE
} DireShell001Operation;
/* ARM: original kind maps to private row(kind-104); flags1F, mode2, scale1.
 * SERIAL follows ARM and only overrides its generated value if !=FFFF.
 * OWNER and CONTACT_INIT implement source owner-kind1 + collider-kind0.
 * RETIRE is original virtual84; native deletion belongs to host lifecycle. */
typedef bool (*DireShell001Call)(void *,DireShell001Operation,const DireShell001Launch *,unsigned);
typedef struct {void *context;DireShell001Call call;bool owner_valid,attack_active;float clock_step;} DireShell001Host;
static inline bool dire_shell001_begin(DireShell001 *s,const DireShell001Launch *launch,
                                      bool hitdata_ready,bool hitsize_ready,DireShell001Host *h) {
    if(dire_shell001_row(launch->kind)==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
    *s=(DireShell001){0};s->launch=*launch;s->launch.serial&=65535;
    s->effect=UINT32_MAX;s->live=1;
    for(unsigned i=0;i<3;i++)s->previous[i]=launch->position[i];
    if(!h->call(h->context,DS001_RESET,&s->launch,0) ||
       !h->call(h->context,DS001_OWNER,&s->launch,1) ||
       !h->call(h->context,DS001_CONTACT_INIT,&s->launch,0))return dmcap_false(__FILE__,__func__,__LINE__);
    s->phase=1;
    if(hitdata_ready && hitsize_ready && !h->call(h->context,DS001_ARM,&s->launch,dire_shell001_row(launch->kind)))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->launch.serial!=65535 && !h->call(h->context,DS001_SERIAL,&s->launch,s->launch.serial))return dmcap_false(__FILE__,__func__,__LINE__);
    return true;
}
static inline bool dire_shell001_retire(DireShell001 *s,DireShell001Host *h) {
    s->phase=3;s->live=0;
    return h->call(h->context,DS001_CLEAR,&s->launch,0) &&
           h->call(h->context,DS001_REMOVE_EFFECT,&s->launch,s->effect) &&
           h->call(h->context,DS001_RETIRE,&s->launch,0);
}
static inline bool dire_shell001_step(DireShell001 *s,DireShell001Host *h) {
    if(!h->call(h->context,DS001_BASE,&s->launch,0))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->phase==3)return true;
    if(s->phase==2)return dire_shell001_retire(s,h);
    s->previous_time=s->time;s->time+=h->clock_step;
    if(!h->owner_valid) {
        s->phase=2;return h->call(h->context,DS001_CLEAR,&s->launch,0);
    }
    if(!h->call(h->context,DS001_CONTACT_END,&s->launch,0))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Source10074570=100; this is accumulated clock, not hit duration. */
    if(!h->attack_active || s->time>=100.0f)s->phase=2;
    return true;
}
/* Attach directly at054's existing operation boundary; all non-child events
 * continue to the same host. The descriptor retains source owner/area/serial
 * and world coordinates; no parent-local transform or scale is applied twice. */
typedef bool (*DireShell001Submit)(void *,const DireShell001Launch *);
typedef struct {
    void *context;DireShell054OperationCall next;DireShell001Submit submit;
    unsigned owner,area,serial;
} DireShell054ChildrenHost;
static inline bool dire_shell054_children_call(void *context,DireShell054Command *command) {
    DireShell054ChildrenHost *h=context;
    if(command->op!=DS054_CHILD)return h->next(h->context,command);
    if(command->arg<104 || command->arg>107)return dmcap_false(__FILE__,__func__,__LINE__);
    DireShell001Launch launch={h->owner,command->arg,h->area,h->serial&65535,{0,0,0}};
    for(unsigned i=0;i<3;i++)launch.position[i]=command->point[i];
    return h->submit(h->context,&launch);
}
#endif
