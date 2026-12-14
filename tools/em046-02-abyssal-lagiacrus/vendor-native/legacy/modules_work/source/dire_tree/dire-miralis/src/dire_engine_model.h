/* Source2277520 +2277D08. Pending resources are source-owned tokens;
 * native object tokens use the separately verified native transport.
 * Unready is a successful deferred update, not a failed owner. */
#ifndef DIRE_ENGINE_MODEL_H
#define DIRE_ENGINE_MODEL_H
#include "dire_engine_matrix.h"
typedef bool (*DirePendingPoll)(void *,uint32_t,uint8_t *);
typedef bool (*DirePendingBind)(void *,uint32_t,uint32_t *);
typedef bool (*DirePendingRelease)(void *,uint32_t);
typedef bool (*DireModelStage)(void *);
typedef struct {
    uint32_t pending; /* sourceD58; re-read after bind, before release */
    bool ready;
    void *context;
    DirePendingPoll poll; /* source resource50 byte, bit0 */
    DirePendingBind bind; /* source2A2A3BC, may change live sourceD58 */
    DirePendingRelease release; /* source2947D74 */
} DirePendingSource;

/* Source2277438 releases a pending reference even when it is not ready.
 * The bound model belongs to the native actor and its native destructor. */
static inline bool dire_engine_model_release_pending(DirePendingSource *s) {
    if(!s->pending)return true;
    if(!s->release || !s->release(s->context,s->pending))return dmcap_false(__FILE__,__func__,__LINE__);
    s->pending=0;return true;
}

static inline bool dire_engine_model_pending(DirePendingSource *s,bool *blocked) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    *blocked=false;
    if(!s->pending)return true;
    uint8_t flags;
    if(!s->poll || !s->poll(s->context,s->pending,&flags))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!(flags&1)){*blocked=true;return true;}
    if(!s->bind || !s->bind(s->context,s->pending,&s->pending))return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_engine_model_release_pending(s);
}
static inline bool dire_engine_model_step(DirePendingSource *pending,
        DireMatrixSource *matrix,void *context,DireModelStage animation,DireModelStage first_matrix) {
    bool blocked;
    if(!dire_engine_model_pending(pending,&blocked))return dmcap_false(__FILE__,__func__,__LINE__);
    if(blocked)return true;
    if(!matrix->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!(matrix->flags&4) && (!animation || !animation(context)))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Original2277D3C re-reads D20 AFTER animation. */
    if(!(matrix->flags&2) && (!first_matrix || !first_matrix(context)))return dmcap_false(__FILE__,__func__,__LINE__);
    return true;
}
#endif
