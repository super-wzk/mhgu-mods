/* Source25B5F90 windows over the existing native body-slot constructor.
 * GU7DC2C flag800 skips only its signed16 timing reconstruction. Neither
 * model cursors nor native13C0 are temporarily overwritten. */
#ifndef DIRE_ENGINE_ATTACK_H
#define DIRE_ENGINE_ATTACK_H
#include "dire_engine_motion.h"

typedef struct {
    DireCombatNative transport;
    DireFrameSource *frame;
    DireEngineRead read;
    void *read_context;
} DireEngineAttack;
typedef struct {float start,duration;bool active;} DireAttackWindow;
/* Source25ADD20, invoked for slots0/1 after final2277B00. The source
 * CE4 byte bit1 is carried by GU B0C halfword bit2 (7DECC..7DEFC).
 * Source slot40 is duration, NOT GU slot40 damage data: native duration60
 * was independently mapped by the constructor/window comparisons above.
 * GU1696E4 owns singleton lookup and16B8BC owns its intrusive list. Never
 * manufacture that manager, overwrite the slot vtable or use7E084 (clear).
 * Registration is not the subsequent contact, timer update or damage pass. */
static inline bool dire_engine_attack_register(const DireCombatNative *native,
        DireEngineRead read,void *read_context) {
    for(unsigned index=0;index<2;index++) {
        unsigned slot=native->record+0x998+0xb8*index;
        uint8_t active;uint16_t status;
        if(!read(read_context,slot+5,&active,1))return dmcap_false(__FILE__,__func__,__LINE__);
        if(active) {
            if(!read(read_context,native->record+0xb0c+2*index,&status,2))return dmcap_false(__FILE__,__func__,__LINE__);
            if(status&2) {
                float duration=100;
                if(!native->write(native->context,slot+0x60,&duration,4))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
        unsigned result;
        if(!native->call(native->context,0x1696e4,&slot,1,NULL,0,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static inline DireAttackWindow dire_engine_attack_window(int16_t start,int16_t duration,
        float current,float blend,float dt,uint32_t flags) {
    DireAttackWindow w={.start=(float)-(int)start,.duration=(float)duration,.active=true};
    if(start>0) {
        float left=blend-dt;
        if(left<0 || (flags&1))left=0;
        w.start=(float)start+(left-current);
        if(w.start<0) {
            w.duration=w.duration+w.start;w.start=0;
            if(!(w.duration>0))w.active=false;
        }
    }
    return w;
}
static inline bool dire_engine_attack_write(void *context,unsigned address,const void *value,unsigned size) {
    DireEngineAttack *h=context;
    return h->transport.write(h->transport.context,address,value,size);
}
static inline bool dire_engine_attack_call(void *context,unsigned api,const unsigned *args,unsigned n,
        const float *fp,unsigned nf,unsigned *result) {
    DireEngineAttack *h=context;DireCombatNative *t=&h->transport;
    if(api!=0x7dc2c)return t->call(t->context,api,args,n,fp,nf,result);
    if(n!=4 || nf || args[0]!=t->actor || args[1]>=2 ||
       args[2]>=sizeof dire_attack_extensions/sizeof *dire_attack_extensions)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned query[]={t->actor,args[2]},row,shapes;
    if(!t->call(t->context,0x70ffc,query,2,NULL,0,&row))return dmcap_false(__FILE__,__func__,__LINE__);
    *result=0;if(!row)return true;
    if(!t->call(t->context,0x7105c,query,2,NULL,0,&shapes))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!shapes)return true;
    uint8_t raw[32];int16_t start,duration;
    if(!h->read(h->read_context,row,raw,sizeof raw))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(&start,raw,2);memcpy(&duration,raw+2,2);
    float current=0,blend=0;
    if(start>0) {
        if(!h->frame->ready)return dmcap_false(__FILE__,__func__,__LINE__);
        float model[7];
        if(!h->read(h->read_context,t->actor+0x4f4,model,sizeof model))return dmcap_false(__FILE__,__func__,__LINE__);
        blend=model[0];current=model[3];
    }
    DireAttackWindow w=dire_engine_attack_window(start,duration,current,blend,
        h->frame->dt,h->frame->flags);
    unsigned slot=t->record+0x998+0xb8*args[1];
    if(w.active) {
        unsigned native_args[]={t->actor,args[1],args[2],args[3]|0x800};
        if(!t->call(t->context,api,native_args,4,NULL,0,result))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!*result)return true; /* constructor/resource refusal remains observable */
    } else {
        /* Source expired path precedes212F098: no new serial, damage data,
         * type or reuse-serial state. Still clear flags, set shape/annotation,
         * sourceCE4 and the expired float interval before clearing active. */
        uint32_t flags=0,group=raw[25];uint16_t status=(args[3]&2)?2:0;
        if(!t->write(t->context,slot+0x30,&flags,4) ||
           !t->write(t->context,slot+0x84,&shapes,4) ||
           !t->write(t->context,slot+0x88,&group,4) ||
           !t->write(t->context,t->record+0xb0c+2*args[1],&status,2))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!(args[3]&1)) {
            unsigned clip,clip_args[]={t->actor};
            if(!t->call(t->context,0xb0a00,clip_args,1,NULL,0,&clip))return dmcap_false(__FILE__,__func__,__LINE__);
            unsigned annotation[]={slot,clip,0,0,0},unused;
            if(!t->call(t->context,0x1696c4,annotation,5,NULL,0,&unused))return dmcap_false(__FILE__,__func__,__LINE__);
            flags|=0x100;
        }
        flags|=0x10;if(!(args[3]&4))flags|=0x200;
        if(!t->write(t->context,slot+0x30,&flags,4))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    float interval[]={w.start,w.duration};
    if(!t->write(t->context,slot+0x5c,interval,sizeof interval))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!w.active) {
        uint8_t active=0;
        if(!t->write(t->context,slot+5,&active,1))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
#endif
