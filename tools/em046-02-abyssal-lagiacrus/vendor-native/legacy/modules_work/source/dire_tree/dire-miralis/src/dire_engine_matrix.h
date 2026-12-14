/* Source2277B00 final transform order. Source controller callbacks are
 * explicit; GU53A984's unrelated controller is never substituted for them. */
#ifndef DIRE_ENGINE_MATRIX_H
#define DIRE_ENGINE_MATRIX_H
#include "dire_engine_root.h"
typedef bool (*DireMatrixController)(void *,unsigned,uint8_t *);
typedef struct {
    float offset[3]; /* source D30, applied after local matrix + final blend */
    uint32_t controller_flags; /* D54 */
    uint16_t rotation_order; /* source38, not inherited from the host */
    uint8_t flags,index; /* D20, low byte D50 */
    bool controller_present,ready;
    void *context;
    DireMatrixController controller;
} DireMatrixSource;
static inline bool dire_engine_matrix_call(DireEnginePlayback *p,unsigned pc,
        unsigned scratch,bool rotation) {
    unsigned args[]={p->native->actor,scratch},result;
    return p->native->call(p->native->context,pc,args,rotation?2:1,NULL,0,&result);
}
static inline bool dire_engine_matrix_step(DireEngineRoot *root,DireMatrixSource *s) {
    DireEnginePlayback *p=root->playback;
    if(!s->ready || !root->source.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    /* Source25A5F90 has already published per-axis scale before2277B00,
     * including its skip-local branch. The provider supplies that value. */
    float scale[4]={root->source.scale[0],root->source.scale[1],root->source.scale[2],0};
    if(!p->native->write(p->native->context,p->native->actor+0x60,scale,16))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!(s->flags&4)) {
        if(!root->scratch)return dmcap_false(__FILE__,__func__,__LINE__);
        float radians[4]={0,0,0,0};
        for(unsigned i=0;i<3;i++) {
            radians[i]=((float)(uint16_t)root->source.angle[i]*6.2831854820251465f)*0.0000152587890625f;
        }
        if(!p->native->write(p->native->context,root->scratch,radians,16) ||
           !p->native->write(p->native->context,p->native->actor+0x38,&s->rotation_order,2) ||
           !dire_engine_matrix_call(p,0x8a7dc4,root->scratch,true) ||
           /* Match source2A309BC's two calls. GU94E224 additionally runs
            * 93F200 when hostFBE is set; that is not source behavior. */
           !dire_engine_matrix_call(p,0x8a8384,0,false) ||
           !dire_engine_matrix_call(p,0x950f50,0,false))return dmcap_false(__FILE__,__func__,__LINE__);
        /* Actual source virtualA4 builds local transform and finishes blend;
         * D30 is added afterwards, before optional controller and world FK. */
        float translation[3];
        if(!p->read(p->read_context,p->native->actor+0xa0,translation,12))return dmcap_false(__FILE__,__func__,__LINE__);
        for(unsigned i=0;i<3;i++)translation[i]=translation[i]+s->offset[i];
        if(!p->native->write(p->native->context,p->native->actor+0xa0,translation,12))return dmcap_false(__FILE__,__func__,__LINE__);
        if(s->controller_present && (s->controller_flags&1)) {
            uint8_t packet[]={ (uint8_t)s->controller_flags,s->index };
            unsigned count;
            if(!p->read(p->read_context,p->native->actor+0x490,&count,4))return dmcap_false(__FILE__,__func__,__LINE__);
            for(unsigned i=packet[1];i<count;i++) {
                if(packet[1]==i && (packet[0]&1)) {
                    if(!s->controller || !s->controller(s->context,0x6c,packet))return dmcap_false(__FILE__,__func__,__LINE__);
                    if(packet[1]==i)break;
                }
                if(!p->read(p->read_context,p->native->actor+0x490,&count,4))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
    }
    s->flags&=(uint8_t)~4u; /* clear BEFORE virtualAC, including skip branch */
    if(!dire_engine_matrix_call(p,0x94e250,0,false))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->controller_present && (s->controller_flags&4))
        return s->controller && s->controller(s->context,0x7c,NULL);
    return true;
}
#endif
