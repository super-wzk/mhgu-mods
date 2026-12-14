/* The production Host owns this source state, rather than asking a plugin
 * for an already-constructed foreign actor. Construction and common reset
 * are DISTINCT: 259E370 clears its DB0-byte record, whereas 25A64B4 later
 * installs quest parameters, services and reset state. No common reset or
 * complete frame is fabricated here. */
#ifndef DIRE_ENGINE_RESIDENT_H
#define DIRE_ENGINE_RESIDENT_H
#include "dire_engine_owner.h"
#include "dire_engine_action.h"
#include "dire_engine_action_group.h"
#include "dire_engine_frame_state.h"

typedef struct {
    DireCombatOwner actor;
    DireEngineOwner *engine;
    void *context;
    DireEngineCapture capture;
    DireEnginePublish publish;
    DireEngineStage think,frame;
    DireBattleHost other;
    float physics[4]; /* record140..14C */
    float mode3_offset,slope_timer; /* record2F0,954 */
    uint8_t hold_translation,hold_rotation,suppress_reaction,slope_hold; /*2C1/2C2/8AB/9E3 */
    DireCommonAction action;
    uint8_t selection_hold; /* source450, common frame/quest owns production */
    DireCommonFrame common_frame;
} DireEngineResident;
static inline bool dire_engine_resident_common_frame(DireEngineResident *s);

/* Only record-backed typed fields are cleared. Species payload/history not
 * written by 2589CDC must survive until the real virtual184 initializer.
 * C pointers represent our ownership graph, never source guest pointers. */
static inline void dire_engine_resident_record_construct(DireCombatOwner *s) {
    DireBattleState *b=&s->update.flow.battle;
    float timer=b->phase.timer;
    b->phase=(DirePhase){.timer=timer};
    b->record_flags=0;b->direction=0;b->lean=0;b->material=0;b->idle_kind=0;
    memset(b->position,0,sizeof b->position);memset(b->target,0,sizeof b->target);
    b->area=0;b->aim_enabled=0;b->action_seed=0;b->source_d18=0;
    b->target_distance=0;b->velocity_w=0;b->slot=0;b->target_kind=0;b->death_timer=0;
    DireBattleFlow *f=&s->update.flow;
    f->category=0;f->action=0;f->pending=0;f->pending_category=0;f->pending_action=0;
    f->script_handoff=0;f->state_9dc=0;f->state_9de=0;
    f->script_active=0;f->script_kind=0;f->script_index=0;
    s->update.rage=0;s->update.body_flags=0;s->update.part_health=0;
    s->update.part_max=0;s->update.sound_owner=0;s->change.movement_multiplier=0;
    s->common=(DireActionCommon){.change=s->common.change,
        .parameters=s->common.parameters,.area_rule=s->common.area_rule};
    s->admission=(DireActionAdmission){.common=s->admission.common};
    s->tail=(DireActionTail){.admission=s->tail.admission};
    s->actions.cleanup=(DireActionCleanup){0};
}

static inline void dire_engine_resident_construct(DireEngineResident *s,DireEngineOwner *h,
        const DireCombatNative *native) {
    dire_engine_resident_record_construct(&s->actor);
    /* Source2589CDC explicitly zeros23EC; all other species initialization
     * still belongs to258A098. Do not clear the entire battle/parts object. */
    s->actor.update.flow.battle.charge_state=0;
    s->engine=h;s->context=NULL;s->capture=NULL;s->publish=NULL;s->think=NULL;s->frame=NULL;
    s->other=(DireBattleHost){0};memset(s->physics,0,sizeof s->physics);
    s->mode3_offset=0;s->slope_timer=0;
    s->hold_translation=0;s->hold_rotation=0;s->suppress_reaction=0;s->slope_hold=0;
    s->action=(DireCommonAction){0}; /* mapped bytes in source259E370 DB0 clear */
    s->selection_hold=0;
    s->common_frame=(DireCommonFrame){0}; /* constructor clear; NOT common reset */
    dire_engine_owner_bind(h,&s->actor,native,NULL,NULL,NULL,NULL,NULL);
    /* 22772D8: D10/14/18/1C/20/30/34/38/40/44/48/4C/50/54/58/64
     * and D80/84/88 are zero. 2A05094 stores40003 as a BE word: the
     * HALFWORD at38 is4, not3. Common pose record90..A4 is still zero. */
    h->motion.frame=(DireFrameSource){.ready=true};
    h->presentation=(DirePresentationSource){.ready=true};
    h->playback.source=(DirePlaybackSource){.ready=true};
    h->root.source=(DireRootSource){.ready=true};
    h->matrix=(DireMatrixSource){.rotation_order=4,.ready=true};
    h->pending=(DirePendingSource){.ready=true};
    h->common_pose=(DireCommonPoseSource){.ready=true};
    h->height=(DireHeightSource){.ready=true};
    h->query=(DireQueryState){.ready=true};
    h->wall=(DireWallSource){.ready=true};
    h->visual=(DireVisualSource){.ready=true};
    h->extra_motion=(DireExtraMotion){.ready=true};
}

/* The unresolved services/common reset are supplied on THIS resident actor.
 * Unlike owner_bind, configuration must not discard constructor/model state. */
static inline void dire_engine_resident_configure(DireEngineResident *s,
        const DireActionTailHost *services,void *context,DireEngineCapture capture,
        DireEnginePublish publish,DireEngineStage think,DireEngineStage frame) {
    DireEngineOwner *h=s->engine;
    dire_combat_owner_bind(&s->actor,services,&h->native);
    h->context=context;h->capture=capture;h->publish=publish;h->think=think;h->frame=frame;
}

/* Source25A6DF0..E4C /25A6EC8..F24, AFTER virtual18C. These caches
 * derive from the initialized actor position, never the zero-filled class
 * record, static placement bytes, or an em_mappos behavior point. The real
 *25A6178 scene query follows in common reset; it remains a separate stage.
 * Preserve controls/flags not written by this original reset interval. */
static inline void dire_engine_resident_initial_position(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;
    const float *position=s->actor.update.flow.battle.position;
    memcpy(h->wall.previous,position,12);
    h->height.floor=position[1];h->height.water=0;
    h->height.floor_hit=UINT32_MAX;h->height.ceiling_hit=0;h->height.ceiling=0;
    h->query.other=position[1];h->query.upper_kind=0;
    s->actor.update.flow.battle.phase.surface=position[1];
}

/* Refresh the views from the SAME source owner at the stage which consumes
 * them. Capturing before an action and retaining that old mode/yaw/2C6 until
 * physics would undo a same-frame shoreline transition. */
static inline void dire_engine_resident_refresh(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;DireBattleState *b=&s->actor.update.flow.battle;
    h->motion.frame.ready=true;h->presentation.ready=true;
    h->playback.source.ready=true;h->root.source.ready=true;h->matrix.ready=true;
    h->pending.ready=true;h->common_pose.ready=true;h->height.ready=true;
    h->common_pose.mode=b->phase.mode;h->common_pose.angle[1]=b->direction;
    h->height.flag_2c6=b->phase.flag_2c6;
    /* Consume current mode/flags after actions, retaining source50/2C5 and
     * the contact cache supplied by the source frame. No native aliases. */
    h->wall.mode=b->phase.mode;h->wall.variant=h->common_pose.variant;
    h->wall.yaw=b->direction;h->wall.flags=b->record_flags;
    h->wall.category=s->actor.update.flow.category;
    h->wall.action=s->actor.update.flow.action;h->wall.area=b->area;
    h->wall.hold_translation=s->hold_translation;
    h->wall.special_radius=(b->phase.flag_ee&4)!=0;h->wall.radius_extra=b->weight;
    h->wall.base_scale=h->common_pose.base_scale;h->wall.scale_rate=h->common_pose.scale_rate;
    h->wall.floor=h->height.floor;memcpy(h->wall.offset,s->physics,12);
    if(h->common_motion.ready)h->wall.ready=true;
    b->phase.surface=h->height.floor; /* source130, NEVER the water134 */
}

static inline bool dire_engine_resident_mode(DireEngineResident *s,unsigned requested) {
    DireEngineOwner *h=s->engine;DireBattleState *b=&s->actor.update.flow.battle;
    unsigned mode=requested,variant=0;
    if(mode==0xfe){mode=1;variant=1;}else if(mode==0xff){mode=1;variant=2;}
    /* Actual em075 metadata50 points to10221910. Rows0/10/20 each
     * contain three ZERO floats; fourth140-vector component is also zero.
     * This is source data, not a borrowed Fatalis physics profile. */
    memset(s->physics,0,sizeof s->physics);h->common_pose.variant=(uint8_t)variant;
    if(b->phase.mode!=mode) {
        if(mode==0 || mode==4 || (mode==2 && b->phase.flag_2c6)) {
            b->phase.y=h->height.floor;b->position[1]=b->phase.y;
            if(!h->native.write(h->native.context,h->native.record+0x44,&b->phase.y,4))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(mode==3) {
            s->mode3_offset=0; /*25A6040 -> real metadata70 =0 */
        }
        b->phase.mode=(uint8_t)mode;
    }
    h->common_pose.mode=b->phase.mode;return true;
}

static inline bool dire_engine_resident_call(void *context,DireBattleCommand *q) {
    DireEngineResident *s=context;DireEngineOwner *h=s->engine;
    switch(q->api) {
    case DM_MODE:return dire_engine_resident_mode(s,q->a[0]);
    case DM_LIFT: {
        DireBattleState *b=&s->actor.update.flow.battle;
        if(b->phase.mode==0 || b->phase.mode==3) {
            float scale=h->common_pose.base_scale*h->common_pose.scale_rate;
            b->phase.y=fmaf(q->fp[0],scale,b->phase.y);b->position[1]=b->phase.y;
            if(!h->native.write(h->native.context,h->native.record+0x44,&b->phase.y,4))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        return dire_engine_resident_mode(s,1);
    }
    case DM_INTEGRATE: {
        if(!h->motion.frame.ready)return dmcap_false(__FILE__,__func__,__LINE__);
        DireBattleState *b=&s->actor.update.flow.battle;
        float step=h->motion.frame.dt*0.5f;
        b->position[1]=b->phase.y;
        for(unsigned i=0;i<3;i++) {
            float velocity=b->phase.velocity[i]*q->fp[0];
            b->position[i]=fmaf(velocity,step,b->position[i]);
        }
        b->phase.y=b->position[1];
        return h->native.write(h->native.context,h->native.record+0x40,b->position,12);
    }
    case DM_HOLD_HEIGHT:h->height.flag_2c0=1;return true;
    case DM_HOLD_TRANSLATION:s->hold_translation=1;return true;
    case 0x25b9898: {
        float factor=dire_engine_visual_factor(h->common_pose.base_scale,h->common_pose.scale_rate);
        for(unsigned i=0;i<3;i++)h->visual.offset[i]=q->fp[i]*factor;
        h->visual.offset[3]=0;return true;
    }
    case 0x25b9908:
        h->visual.offset[1]=q->fp[0]*dire_engine_visual_factor(
            h->common_pose.base_scale,h->common_pose.scale_rate);return true;
    case 0x25b9958:h->visual.drift=q->fp[0];h->visual.hold_decay=1;return true;
    case 0x25b996c:
        if(!h->motion.frame.ready)return dmcap_false(__FILE__,__func__,__LINE__);
        h->visual.drift=fmaf(q->fp[0],h->motion.frame.dt*0.5f,h->visual.drift);
        h->visual.hold_decay=1;return true;
    case 0x25b998c:h->wall.flag_2c5=1;return true;
    case 0x25ba89c:s->hold_rotation=1;return true;
    case 0x25ad2c4:h->height.flag_2c3=1;return true;
    case DM_SUPPRESS_REACTION:s->suppress_reaction=1;return true;
    case DM_SLOPE_HOLD:s->slope_timer=2;s->slope_hold=1;return true;
    case 0x25ba8c0:s->slope_timer=q->fp[0];s->slope_hold=1;return true;
    default:return s->other.call && s->other.call(s->other.context,q);
    }
}
static inline bool dire_engine_resident_flags(void *context,unsigned object,unsigned flags) {
    DireEngineResident *s=context;
    return s->other.effect_flags && s->other.effect_flags(s->other.context,object,flags);
}
static inline bool dire_engine_resident_capture(void *context,DireCombatOwner *actor,float *dt) {
    DireEngineResident *s=context;
    if(actor!=&s->actor || !s->capture || !s->capture(s->context,actor,dt))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_engine_resident_refresh(s);return true;
}
static inline bool dire_engine_resident_publish(void *context,const DireCombatOwner *actor) {
    DireEngineResident *s=context;
    /* Phase handlers write source44 through phase.y. Publish this alias
     * immediately; the next native capture must not restore the old height. */
    if(actor!=&s->actor)return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&s->actor.update.flow.battle;
    b->position[1]=b->phase.y;
    if(!s->engine->native.write(s->engine->native.context,
            s->engine->native.record+0x40,b->position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_engine_resident_refresh(s);
    return s->publish && s->publish(s->context,actor);
}
static inline bool dire_engine_resident_think(void *context) {
    DireEngineResident *s=context;
    return s->think && s->think(s->context);
}
static inline bool dire_engine_resident_frame(void *context) {
    DireEngineResident *s=context;
    return s->frame?s->frame(s->context):dire_engine_resident_common_frame(s);
}
/* Explicit25AE3AC phase, never an automatic wrapper around a whole frame:
 * that frame can return through area/state gates before reaching this code.
 * Clear only mapped fields written by25AE3AC..3F8. Other common reset fields
 * and the earlier clear60 service remain the common-frame owner's work. */
static inline bool dire_engine_resident_motion_begin(DireEngineResident *s) {
    if(!dire_engine_owner_motion_begin(s->engine))return dmcap_false(__FILE__,__func__,__LINE__);
    s->hold_translation=0;s->hold_rotation=0;
    dire_engine_resident_refresh(s);return true;
}
/* Source25AE394..3A8, called BEFORE motion_begin; it must not run at a
 * generic capture boundary or clear action-produced offsets afterwards. */
static inline void dire_engine_resident_visual_begin(DireEngineResident *s) {
    dire_engine_visual_begin(&s->engine->visual);
}
/* Contiguous mapped25AE394..25AE400 preamble, AFTER the entry gates.
 * The older motion_begin deliberately stops before25A7784. Full common
 * reset/earlier frame fields are still the common-frame owner's work. */
static inline bool dire_engine_resident_frame_begin(DireEngineResident *s) {
    dire_engine_resident_visual_begin(s);
    if(!dire_engine_resident_motion_begin(s))return dmcap_false(__FILE__,__func__,__LINE__);
    s->engine->common_pose.flag_881=0; /* actual25A7784 */
    return true;
}
/* Original physical stage precedes the visual producer and model/root.
 * Update the authoritative source record and its typed aliases together;
 * matrix.offset remains visual only. A hold-translation flag skips walls,
 * not this independent8AD-masked source movement. */
static inline bool dire_engine_resident_extra_motion_step(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;float position[3];
    if(!h->motion.frame.ready || !h->read ||
       !h->read(h->read_context,h->native.record+0x40,position,12) ||
       !dire_engine_extra_motion_step(&h->extra_motion,h->motion.frame.dt,position) ||
       !h->native.write(h->native.context,h->native.record+0x40,position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(s->actor.update.flow.battle.position,position,12);
    s->actor.update.flow.battle.phase.y=position[1];return true;
}
/* Source25AE74C..954, called after actions and25A5F90, before the model
 * stage. Only the model translation is affected; collision/record40 stays
 * authoritative and never inherits the visual drift. */
static inline bool dire_engine_resident_visual_step(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;
    if(!h->motion.frame.ready || !h->common_pose.ready || !h->matrix.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_engine_visual_step(&h->visual,s->actor.update.flow.battle.phase.mode,
        s->mode3_offset,h->common_pose.base_scale,h->common_pose.scale_rate,
        h->motion.frame.dt,h->matrix.offset);
}
/* Exact mapped25AE740..950 sequence. This stops BEFORE the D21 drawing
 * eligibility branch; callers still own that branch and the model update.
 * Publishing pose before visual/model matters: an action may have changed
 * mode, position, yaw or scale during this very frame. */
static inline bool dire_engine_resident_pre_model(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;
    return dire_engine_resident_extra_motion_step(s) &&
        dire_engine_owner_common_pose_load(h) && dire_engine_owner_pose_load(h) &&
        dire_engine_resident_visual_step(s);
}
/* The source2592874 handler writes the SAME record consumed by25AE740.
 * Our typed phase.y aliases record44, so publish those direct stores before
 * the physical/model stages. In particular258E078's dive handoff writes44
 * AFTER DM_MODE; publishing only at the end would let the root stage read
 * the old Y, then overwrite the handler's store. This stage neither captures
 * again nor clears the holds established by this dispatch. The full source
 *25AD094/entry/common scheduler still decides when a handler may execute. */
static inline bool dire_engine_resident_dispatch(DireEngineResident *s) {
    if(!dire_combat_owner_dispatch(&s->actor))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&s->actor.update.flow.battle;
    b->position[1]=b->phase.y;
    if(!s->engine->native.write(s->engine->native.context,
            s->engine->native.record+0x40,b->position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_engine_resident_refresh(s);return true;
}
static inline bool dire_engine_resident_action_handler(void *context) {
    DireEngineResident *s=context;
    return dire_combat_owner_dispatch(&s->actor);
}
/* Actual common25AD094 stage with its source virtual33=2592874 descriptor.
 * No capture between the gate, handler and commit. The common frame must
 * branch to its tail when *proceed is false; it must NOT treat that source
 * return0 as a transport error or continue running the model/physics. */
static inline bool dire_engine_resident_action_step(DireEngineResident *s,bool *proceed) {
    if(!dire_engine_action_step(&s->actor,&s->action,
            dire_engine_resident_action_handler,s,proceed))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&s->actor.update.flow.battle;
    b->position[1]=b->phase.y;
    if(!s->engine->native.write(s->engine->native.context,
            s->engine->native.record+0x40,b->position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_engine_resident_refresh(s);return true;
}
/* Source25AE720..73C: action880 also holds the slope/reaction/ceiling
 * paths before physics. None of these stores belongs in generic capture. */
static inline void dire_engine_resident_common_holds(DireEngineResident *s) {
    if(s->engine->common_pose.flag_880) {
        s->slope_timer=2.f;s->slope_hold=1;s->suppress_reaction=1;
        s->engine->height.flag_2c3=1;
    }
}
/* Shared25AE680..740, including the ONE immediate FE re-dispatch. The
 * selection service is still the source25C5484 boundary; no invented AI.
 * Commit only after all possible same-frame handlers/admissions have run. */
static inline bool dire_engine_resident_action_group(DireEngineResident *s,bool *proceed) {
    if(!dire_engine_action_group(&s->actor,&s->action,s->selection_hold,
            dire_engine_resident_action_handler,s,proceed))return dmcap_false(__FILE__,__func__,__LINE__);
    if(*proceed)dire_engine_resident_common_holds(s);
    DireBattleState *b=&s->actor.update.flow.battle;
    b->position[1]=b->phase.y;
    if(!s->engine->native.write(s->engine->native.context,
            s->engine->native.record+0x40,b->position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_engine_resident_refresh(s);return true;
}
static inline void dire_engine_resident_refresh_stage(void *context) {
    dire_engine_resident_refresh(context);
}

/* Called before native_inputs. Keep the provider's external stages/context;
 * only capture/publication and known source services gain resident owners. */
static inline void dire_engine_resident_attach(DireEngineResident *s) {
    DireEngineOwner *h=s->engine;
    s->context=h->context;s->capture=h->capture;s->publish=h->publish;
    s->think=h->think;s->frame=h->frame;
    s->other=s->actor.body.other;
    s->actor.body.other=(DireBattleHost){s,dire_engine_resident_call,dire_engine_resident_flags};
    h->context=s;h->capture=dire_engine_resident_capture;h->publish=dire_engine_resident_publish;
    h->think=dire_engine_resident_think;h->frame=dire_engine_resident_frame;
    h->refresh=dire_engine_resident_refresh_stage;
    h->animation.owned=true;
    if(h->root.sample==dire_engine_root_native_sample)dire_engine_root_history_bind(&h->root);
}
#include "dire_engine_frame.h"
#endif
