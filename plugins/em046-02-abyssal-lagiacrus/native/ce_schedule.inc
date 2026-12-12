#include <stdbool.h>
/* 76154 stores a halfword at +73E8. vt+204 is authoritative even if
 * old/new actions match. An accepted interruption takes ownership. */
static bool ce_same_source(CeGu *g){
    return g->source_seq==read16(g,g->actor+0x73e8) &&
           g->source_category==read8(g,g->actor+0x73e0) &&
           g->source_action==read8(g,g->actor+0x73e1);
}
static bool ce_queued(CeGu *g){
    return read8(g,g->actor+0x73e5) &&
           read8(g,g->actor+0x73e6)==g->pending_category &&
           read8(g,g->actor+0x73e7)==g->pending_action;
}
void ceadeus_resume(CeGu *g){
    uint32_t op=g->pending,a=g->pending_category,b=g->pending_action;
    if(!op)return;
    if(!ce_same_source(g)){g->pending=0;return;}
    /* 769EC sets the queue-valid byte. Leave the native consumer in
     * charge while it is live. If withdrawn, resubmit this request only. */
    if(op==CE_REQUEST_IMMEDIATE && ce_queued(g))return;
    uint32_t args[]={g->actor,a,b,2,0};
    uint32_t entry=op==CE_COMPLETE?0x76154:op==CE_REQUEST_IMMEDIATE?0x76984:0x76a58;
    invoke(g,entry,args,op==CE_COMPLETE?5:3,NULL,0);
    if(g->pending && ce_same_source(g))return;
    g->pending=0;
    if(op==CE_COMPLETE && read8(g,g->actor+0x73e0)==0 &&
       (read8(g,g->actor+0x73e1)==4 || read8(g,g->actor+0x73e1)==5)){
        /* 82510 sets the next-think byte at 72F0 only with r1 == 0. */
        args[1]=0;
        invoke(g,0x82510,args,2,NULL,0);
        g->completed=read8(g,g->actor+0x72f0)!=0;
    }
}
static uint32_t ce_schedule(CeGu *g,uint32_t op,uint32_t category,uint32_t action){
    g->source_seq=read16(g,g->actor+0x73e8);
    g->source_category=read8(g,g->actor+0x73e0);
    g->source_action=read8(g,g->actor+0x73e1);
    g->pending=op;g->pending_category=category;g->pending_action=action;
    ceadeus_resume(g);
    return !g->pending || (op==CE_REQUEST_IMMEDIATE && ce_queued(g));
}
