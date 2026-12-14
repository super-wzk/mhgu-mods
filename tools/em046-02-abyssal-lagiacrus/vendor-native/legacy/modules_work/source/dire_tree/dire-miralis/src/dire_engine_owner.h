/* Engine hook boundary for one already-constructed source actor. Input and
 * output producers are explicit: do not manufacture source defaults, infer
 * fields from similar GU offsets, or copy a fixture state every update. */
#ifndef DIRE_ENGINE_OWNER_H
#define DIRE_ENGINE_OWNER_H
#include "dire_combat_queries.h"
#include "dire_species_initialize.h"
#include "dire_engine_inputs.h"
#include "dire_engine_motion.h"
#include "dire_engine_playback.h"
#include "dire_engine_attack.h"
#include "dire_engine_aim.h"
#include "dire_engine_turn.h"
#include "dire_engine_travel.h"
#include "dire_engine_animation.h"
#include "dire_engine_root.h"
#include "dire_engine_position.h"
#include "dire_engine_matrix.h"
#include "dire_engine_model.h"
#include "dire_engine_model_native.h"
#include "dire_engine_common_pose.h"
#include "dire_engine_height.h"
#include "dire_engine_query.h"
#include "dire_engine_query_native.h"
#include "dire_engine_wall.h"
#include "dire_engine_wall_native.h"
#include "dire_engine_common_motion.h"
#include "dire_engine_visual.h"
#include "dire_engine_extra_motion.h"

typedef bool (*DireEngineCapture)(void *,DireCombatOwner *,float *);
typedef bool (*DireEnginePublish)(void *,const DireCombatOwner *);
typedef bool (*DireEngineStage)(void *);
typedef struct {
    DireCombatOwner *actor;
    DireCombatNative native;
    DireCombatQueryPose pose;
    void *context;
    DireEngineCapture capture;
    DireEnginePublish publish;
    DireEngineStage think,frame;
    void (*refresh)(void *);
    bool failed,interpreting;
    DireSpeciesAuxiliary auxiliary;
    DireEngineRead read;
    void *read_context;
    bool species_initialized;
    DireEngineMotion motion;
    DireEnginePlayback playback;
    DirePresentationSource presentation;
    DireEngineAttack attack;
    DireEngineAim aim;
    DireEngineTurn turn;
    DireEngineTravel travel;
    DireEngineAnimation animation;
    DireEngineRoot root;
    DireMatrixSource matrix;
    DirePendingSource pending;
    DirePendingNative pending_native;
    DireCommonPoseSource common_pose;
    DireHeightSource height;
    DireQueryState query;
    DireQueryScene query_scene;
    DireQueryNative query_native;
    DireWallSource wall;
    DireWallScene wall_scene;
    DireWallNative wall_native;
    DireCommonMotion common_motion;
    DireVisualSource visual;
    DireExtraMotion extra_motion;
} DireEngineOwner;

static inline void dire_engine_owner_native_query_bind(DireEngineOwner *h,
        DireQueryExecute execute,void *context) {
    dire_engine_query_native_attach(&h->query_scene,&h->query_native,&h->native,
        h->read,h->read_context,execute,context);
}
static inline void dire_engine_owner_native_wall_bind(DireEngineOwner *h,
        DireWallExecute execute,void *context) {
    dire_engine_wall_native_attach(&h->wall_scene,&h->wall_native,&h->native,
        h->read,h->read_context,execute,context);
}

/* Keep the existing resource/parameter/service bindings and actor identity.
 * In particular, do not rebind body.other around an installed reaction owner. */
static inline void dire_engine_owner_bind(DireEngineOwner *h,DireCombatOwner *actor,
        const DireCombatNative *native,void *context,DireEngineCapture capture,
        DireEnginePublish publish,DireEngineStage think,DireEngineStage frame) {
    *h=(DireEngineOwner){.actor=actor,.native=*native,.context=context,
        .capture=capture,.publish=publish,.think=think,.frame=frame};
    actor->body.native=&h->native;
}
/* Install once after provider construction/bind. Keep its remaining services
 * and reaction chain. Window queries require explicit current source history;
 * ordinary bind-only fixtures keep their explicit service inputs. */
static inline void dire_engine_owner_native_inputs(DireEngineOwner *h,
        DireEngineRead read,void *context) {
    /* Bootstrap runs BEFORE this transport is installed. Retain the source
     * constructor/quest state it supplied; assigning the transport must not
     * silently zero its clock or playback history. */
    DireFrameSource frame=h->motion.frame;
    DirePlaybackSource source=h->playback.source;
    DirePlaybackState state=h->playback.state;
    DireSourceTurnState turn=h->turn.state;
    uint16_t travel_flags=h->travel.flags;
    DireBattleHost other=h->actor->body.other;
    if(other.call==dire_engine_motion_call && other.context==&h->motion)
        other=h->travel.other;
    h->read=read;h->read_context=context;
    /* A transport refresh must retain the original native backend. Copying
     * the already wrapped native object would point attack.transport back
     * at attack itself, hanging the next play/write after reconfiguration. */
    DireCombatNative transport=h->native;
    if(transport.call==dire_engine_attack_call && transport.context==&h->attack)
        transport=h->attack.transport;
    h->attack=(DireEngineAttack){.transport=transport,.frame=&h->motion.frame,
        .read=read,.read_context=context};
    h->native.context=&h->attack;h->native.call=dire_engine_attack_call;
    h->native.write=dire_engine_attack_write;
    /* Resident pending ownership now has an actual native implementation.
     * Keep explicitly installed source-token transports for isolated ports;
     * ordinary production construction requires no provider callbacks here. */
    if(!h->pending.poll && !h->pending.bind && !h->pending.release)
        dire_engine_model_native_attach(&h->pending,&h->pending_native,
            &h->native,read,context);
    h->motion=(DireEngineMotion){.native=&h->native,.read=read,.read_context=context,
        .other=other,.presentation=&h->presentation,.frame=frame};
    h->playback=(DireEnginePlayback){.actor=h->actor,.native=&h->native,.read=read,
        .read_context=context,.frame=&h->motion.frame,.presentation=&h->presentation,
        .other=h->motion.other,.source=source,.state=state};
    if(h->root.history_owned)dire_engine_root_history_bind(&h->root);
    h->aim=(DireEngineAim){.playback=&h->playback,.other=h->playback.other};
    h->turn=(DireEngineTurn){.playback=&h->playback,.motion=&h->motion,
        .other=h->aim.other,.state=turn};
    h->travel=(DireEngineTravel){.playback=&h->playback,.pose=&h->common_pose,
        .wall=&h->wall,.motion=&h->common_motion,.other=h->turn.other,.flags=travel_flags};
    h->turn.other=(DireBattleHost){&h->travel,dire_engine_travel_call,dire_engine_travel_flags};
    h->aim.other=(DireBattleHost){&h->turn,dire_engine_turn_call,dire_engine_turn_flags};
    dire_engine_aim_native_source(&h->aim);
    h->playback.other=(DireBattleHost){&h->aim,dire_engine_aim_call,dire_engine_aim_flags};
    h->motion.other=(DireBattleHost){&h->playback,
        dire_engine_playback_call,dire_engine_playback_flags};
    h->actor->body.other=(DireBattleHost){&h->motion,
        dire_engine_motion_call,dire_engine_motion_flags};
}
/* Called by the existing capture provider, after obtaining actual source
 * D14/D64/D10 for this invocation. Do not use zero/default native aliases. */
static inline void dire_engine_owner_frame_source(DireEngineOwner *h,
        float delay,uint32_t updates,uint32_t flags) {
    h->motion.frame=(DireFrameSource){.delay=delay,.updates=updates,.flags=flags,.ready=true};
}
/* Actual source3F7 and optional status38. A NULL factor is an original
 * absent table, not permission to borrow a Fatalis rate table. */
static inline void dire_engine_owner_playback_source(DireEngineOwner *h,
        uint8_t state,const float *factor) {
    h->playback.source=(DirePlaybackSource){.state_3f7=state,
        .factor_present=factor!=NULL,.ready=true,.factor=factor?*factor:0};
}
/* SourceD1C must be captured for this invocation. GU13AC can contain a
 * different lifecycle/history; no equivalence is inferred here. */
static inline void dire_engine_owner_presentation_source(DireEngineOwner *h,float previous) {
    h->presentation=(DirePresentationSource){previous,true};
}
/* Optional source matrix override, valid for this capture only. Native
 * inputs otherwise resolve the current world matrix through GU C1628. */
static inline void dire_engine_owner_aim_source(DireEngineOwner *h,
        DireEngineAimBone bone,void *context) {
    h->aim.source=(DireAimSource){context,bone,true};
}
/* Opt in only with actual source constructor/history and the source root
 * service. Resident D14/D64/D10/D1C then survive captures and native plays;
 * a capture must not reinstall old fixture snapshots. This is a model stage,
 * not a replacement for the complete source frame scheduler. */
static inline void dire_engine_owner_animation_bind(DireEngineOwner *h,
        const DireFrameSource *initial,float previous,DireAnimationRoot root,void *context) {
    h->motion.frame=*initial;
    h->presentation=(DirePresentationSource){previous,true};
    h->animation=(DireEngineAnimation){context,root,true};
}
static inline bool dire_engine_owner_animation_step(DireEngineOwner *h) {
    return dire_engine_animation_step(&h->animation,&h->playback);
}
/* Explicit source-frame boundaries, not generic capture/publish hooks:
 * load before animation, store after animation, physics on record, load
 * again before final matrices. A full frame still owns those other stages. */
static inline bool dire_engine_owner_position_load(DireEngineOwner *h) {
    return dire_engine_position_load(&h->playback);
}
static inline bool dire_engine_owner_position_store(DireEngineOwner *h) {
    return dire_engine_position_store(&h->playback);
}
static inline void dire_engine_owner_matrix_source(DireEngineOwner *h,const DireMatrixSource *s) {
    h->matrix=*s;
}
static inline bool dire_engine_owner_matrix_step(DireEngineOwner *h) {
    return dire_engine_matrix_step(&h->root,&h->matrix);
}
static inline void dire_engine_owner_model_source(DireEngineOwner *h,const DirePendingSource *s) {
    h->pending=*s;
    /* A fresh source snapshot supplies pending/ready, not another set of
     * callbacks every frame. Keep the installed native default in that case;
     * an explicit alternate token transport remains authoritative. */
    if(!s->poll && !s->bind && !s->release && h->pending_native.native==&h->native)
        dire_engine_model_native_attach(&h->pending,&h->pending_native,
            &h->native,h->read,h->read_context);
}
static inline bool dire_engine_owner_model_animation(void *context) {
    return dire_engine_owner_animation_step(context);
}
static inline bool dire_engine_owner_model_matrix(void *context) {
    return dire_engine_owner_matrix_step(context);
}
static inline bool dire_engine_owner_model_step(DireEngineOwner *h) {
    return dire_engine_model_step(&h->pending,&h->matrix,h,
        dire_engine_owner_model_animation,dire_engine_owner_model_matrix);
}
/* Explicit pose portions of the source common frame. Physics and the other
 * common stages still run BETWEEN these two calls, on the authoritative
 * record. A deferred2277D08 does not suppress the final2277B00 call. */
static inline bool dire_engine_owner_pose_load(DireEngineOwner *h) {
    /*25A5F90 publishes source scale BEFORE model/animation, even if pending
     * state or D20 subsequently suppresses that model update. */
    if(!h->root.source.ready || !dire_engine_owner_position_load(h))return dmcap_false(__FILE__,__func__,__LINE__);
    float scale[4]={h->root.source.scale[0],h->root.source.scale[1],h->root.source.scale[2],0};
    return h->native.write(h->native.context,h->native.actor+0x60,scale,16);
}
static inline bool dire_engine_owner_pose_before_physics(DireEngineOwner *h) {
    return dire_engine_owner_pose_load(h) && dire_engine_owner_model_step(h) &&
        dire_engine_owner_position_store(h);
}
static inline bool dire_engine_owner_pose_after_physics(DireEngineOwner *h) {
    return dire_engine_owner_pose_load(h) && dire_engine_owner_matrix_step(h);
}
/* Opt-in source common inputs, captured from the current source record.
 * Keep the existing two pose portions usable without fabricating a common
 * constructor. The provider publishes angle/882 changes back to its owner. */
static inline void dire_engine_owner_common_pose_source(DireEngineOwner *h,
        const DireCommonPoseSource *s) {h->common_pose=*s;}
static inline bool dire_engine_owner_common_pose_load(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    DireCommonPoseSource *s=&h->common_pose;
    if(!s->ready || !h->root.source.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    float scale=s->base_scale*s->scale_rate;
    for(unsigned i=0;i<3;i++) {
        h->root.source.scale[i]=scale;h->root.source.angle[i]=s->angle[i];
    }
    /* Record50 -> C27CC -> both angle caches; root and matrix use the same
     * fresh source triplet. Never write guessed native D40 aliases. */
    if(!h->native.write(h->native.context,h->native.record+0x50,s->angle,12))return dmcap_false(__FILE__,__func__,__LINE__);
    h->actor->update.flow.battle.direction=s->angle[1];
    return true;
}
static inline bool dire_engine_owner_common_pose_before_physics(DireEngineOwner *h) {
    return dire_engine_owner_common_pose_load(h) && dire_engine_owner_pose_before_physics(h);
}
static inline bool dire_engine_owner_common_pose_after_physics(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    /*25AEB38 recovery is AFTER the solver, BEFORE25AEB40 load and final FK. */
    return h->motion.frame.ready && dire_common_pose_recover(&h->common_pose,h->motion.frame.dt) &&
        dire_engine_owner_common_pose_load(h) && dire_engine_owner_pose_after_physics(h);
}
static inline void dire_engine_owner_height_source(DireEngineOwner *h,const DireHeightSource *s) {
    h->height=*s;
}
/* Resident source150/138 and cached130/134 survive frames. Rebind only on
 * source construction, not with an old capture snapshot. Actual scene calls
 * run after wall movement using the current authoritative native position. */
static inline void dire_engine_owner_query_bind(DireEngineOwner *h,
        const DireQueryState *initial,const DireHeightSource *height,const DireQueryScene *scene) {
    h->query=*initial;h->height=*height;h->query_scene=*scene;
}
static inline bool dire_engine_owner_query_step(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    float position[3];
    if(!h->common_pose.ready || !h->read ||
       !h->read(h->read_context,h->native.record+0x40,position,12))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!dire_engine_query_step(&h->query,&h->height,&h->query_scene,position,
        h->common_pose.mode,h->actor->update.flow.battle.area))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Existing action/presentation handlers read SOURCE record150. Keep
     * their category consumer on this same newly selected source ground. */
    memcpy(&h->actor->update.flow.battle.material,h->query.primary,2);
    return true;
}
/* Called AFTER the source wall/query stages and BEFORE25ADAA0/final pose.
 * It replaces no GU query, does not run a guessed native height handler,
 * and never substitutes the water surface for the sampled ground. */
static inline bool dire_engine_owner_height_step(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    DireHeightSource *s=&h->height;
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->flag_2c0)return true;
    if(!h->common_pose.ready)return dmcap_false(__FILE__,__func__,__LINE__);
    float y;
    if(!h->read(h->read_context,h->native.record+0x44,&y,4))return dmcap_false(__FILE__,__func__,__LINE__);
    DireCommonPoseSource *p=&h->common_pose;
    float scale=p->base_scale*p->scale_rate;
    if(!dire_engine_height_step(s,&dire_source_height_parameters,p->mode,p->variant,scale,&y) ||
       !h->native.write(h->native.context,h->native.record+0x44,&y,4))return dmcap_false(__FILE__,__func__,__LINE__);
    h->actor->update.flow.battle.position[1]=y;
    h->actor->update.flow.battle.phase.y=y;return true;
}
static inline bool dire_engine_owner_height_and_final_pose(DireEngineOwner *h) {
    return dire_engine_owner_height_step(h) && dire_engine_owner_common_pose_after_physics(h);
}
static inline bool dire_engine_owner_query_height_and_final_pose(DireEngineOwner *h) {
    return dire_engine_owner_query_step(h) && dire_engine_owner_height_and_final_pose(h);
}
/* Source previous50/2C5/contact history belongs to the source frame. Never
 * obtain it from the similarly named GU record0/unit1000 history. */
static inline void dire_engine_owner_wall_source(DireEngineOwner *h,const DireWallSource *s) {
    h->wall=*s;
}
static inline bool dire_engine_owner_wall_step(DireEngineOwner *h,unsigned preserve) {
    if(h->refresh)h->refresh(h->context);
    float position[4];
    if(!h->read || !h->read(h->read_context,h->native.record+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!dire_engine_wall_step(&h->wall,&h->wall_scene,position,preserve))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!h->wall.hold_translation && !(h->wall.flags&0x400) &&
       !h->native.write(h->native.context,h->native.record+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(h->actor->update.flow.battle.position,position,12);
    h->actor->update.flow.battle.phase.y=position[1];return true;
}
static inline bool dire_engine_owner_wall_query_height_and_final_pose(DireEngineOwner *h,unsigned preserve) {
    return dire_engine_owner_wall_step(h,preserve) &&
        dire_engine_owner_query_height_and_final_pose(h);
}
/* Call at source25AE3AC AFTER the original frame-entry gates and clear60.
 * Generic capture/dispatch must never advance this history. Native record50
 * holds angles, so source previous50 remains in the resident wall owner. */
static inline bool dire_engine_owner_motion_begin(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    if(!h->common_pose.ready || !h->read ||
       !h->read(h->read_context,h->native.record+0x40,h->wall.previous,12))return dmcap_false(__FILE__,__func__,__LINE__);
    h->common_motion.previous_mode=h->common_pose.mode;
    h->common_motion.ready=true;h->wall.ready=true;
    h->height.flag_2c0=0;h->height.flag_2c3=0;h->height.flag_2c4=0;
    h->common_pose.flag_880=0;
    h->extra_motion.blocked=0; /* source25AE3DC */
    /*2C5,2C6,881/882 and contact history are NOT frame-reset here. */
    return true;
}
/* Source25AEA50..25AEB68, called after model/root position_store. It owns
 * projection, pre-solver displacement and the original collision gate.
 * finalFK followed by BOTH original body registrations. Earlier common
 * stages and the surrounding full frame entry remain separate. */
static inline bool dire_engine_owner_motion_finish(DireEngineOwner *h) {
    if(h->refresh)h->refresh(h->context);
    float position[4],normal[3];
    if(!h->common_pose.ready || !h->query.ready || !h->read ||
       !h->read(h->read_context,h->native.record+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(normal,h->query.primary+16,12);
    if(!dire_common_motion_step(&h->common_motion,h->wall.previous,normal,
           h->common_pose.mode,h->height.floor,position) ||
       !h->native.write(h->native.context,h->native.record+0x40,position,16))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(h->actor->update.flow.battle.position,position,12);
    h->actor->update.flow.battle.phase.y=position[1];
    bool collide=(h->actor->update.flow.battle.record_flags&1)!=0;
    if(!collide && (!h->common_pose.global ||
        !h->common_pose.global(h->common_pose.context,&collide)))return dmcap_false(__FILE__,__func__,__LINE__);
    if(collide && !(dire_engine_owner_wall_step(h,0) &&
        dire_engine_owner_query_step(h) && dire_engine_owner_height_step(h)))return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_engine_owner_common_pose_after_physics(h) &&
        dire_engine_attack_register(&h->native,h->read,h->read_context);
}
/* Provider reserves a private32B native output span. No guessed actor scratch
 * offset or shared global buffer is introduced. Native sample reads the
 * actual current channel bindings/weights, including overlay playback. */
static inline void dire_engine_owner_native_root_bind(DireEngineOwner *h,unsigned scratch) {
    DireRootSource source=h->root.source;
    bool history=h->root.history_owned;
    h->root=(DireEngineRoot){.playback=&h->playback,.scratch=scratch,
        .sample_context=&h->root,.sample=dire_engine_root_native_sample,.source=source};
    if(history)dire_engine_root_history_bind(&h->root);
    h->animation.context=&h->root;h->animation.root=dire_engine_root_step;
}
static inline void dire_engine_owner_root_source(DireEngineOwner *h,const DireRootSource *source) {
    h->root.source=*source;
}
static inline bool dire_engine_owner_capture(DireEngineOwner *h,float *source_dt) {
    if(h->failed || !h->actor)return dmcap_false(__FILE__,__func__,__LINE__);
    if(h->read && !dire_engine_inputs_capture(h->actor,&h->native,h->read,h->read_context)) {
        ((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(!h->animation.owned)h->motion.frame.ready=false;
    h->playback.source.ready=false;
    h->root.source.ready=false;
    h->matrix.ready=false;
    h->pending.ready=false;
    h->common_pose.ready=false;
    h->height.ready=false;
    h->wall.ready=false;
    if(!h->animation.owned)h->presentation.ready=false;
    if(h->read)dire_engine_aim_native_source(&h->aim);
    else h->aim.source.ready=false;
    if(!h->capture(h->context,h->actor,source_dt)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return dmcap_false(__FILE__,__func__,__LINE__);}
    h->motion.frame.dt=*source_dt;
    return true;
}
static inline bool dire_engine_owner_publish(DireEngineOwner *h,bool ok) {
    if(!ok || !h->publish(h->context,h->actor)){((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return dmcap_false(__FILE__,__func__,__LINE__);}
    return true;
}
/* Binding does not construct source common state. Once the provider has
 * supplied it, run the actual species initializer exactly once for this bind.
 * A later spawn/reset reason must not erase the accumulated phase meter. */
static inline bool dire_engine_owner_initialize(DireEngineOwner *h) {
    float dt;
    if(h->species_initialized)return !h->failed;
    if(!dire_engine_owner_capture(h,&dt))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_species_initialize(h->actor,&h->auxiliary);
    if(!dire_engine_owner_publish(h,true))return dmcap_false(__FILE__,__func__,__LINE__);
    h->species_initialized=true;return true;
}
static inline bool dire_engine_owner_dispatch(DireEngineOwner *h) {
    float dt;
    return dire_engine_owner_capture(h,&dt) &&
        dire_engine_owner_publish(h,dire_combat_owner_dispatch(h->actor));
}
static inline bool dire_engine_owner_species(DireEngineOwner *h) {
    float dt;
    return dire_engine_owner_capture(h,&dt) &&
        dire_engine_owner_publish(h,dire_combat_owner_species(h->actor,dt));
}
static inline bool dire_engine_owner_spawn(DireEngineOwner *h,unsigned reason) {
    float dt;
    return dire_engine_owner_capture(h,&dt) && dire_engine_owner_publish(h,
        dire_combat_owner_spawn(h->actor,reason,h->actor->update.flow.battle.slot));
}
static inline bool dire_engine_owner_think(DireEngineOwner *h) {
    float dt;
    if(!dire_engine_owner_capture(h,&dt))return dmcap_false(__FILE__,__func__,__LINE__);
    /* The supplied source scheduler runs at this real entry. Its callbacks
     * may request actions synchronously, but cannot recursively invoke guest.
     * No implicit GU scheduler or preview chooser is a valid fallback. */
    h->interpreting=true;
    bool ok=h->think && h->think(h->context);
    h->interpreting=false;
    return dire_engine_owner_publish(h,ok && !h->failed);
}
static inline bool dire_engine_owner_frame(DireEngineOwner *h) {
    float dt;
    return dire_engine_owner_capture(h,&dt) &&
        dire_engine_owner_publish(h,h->frame && h->frame(h->context));
}
/* Only the observed native ordinary EMC76154(kind0) call has this mapping:
 * it enters source25B5588(kind2), NOT source admission with native kind0.
 * Other native callers/kinds still require their own source provenance. */
static inline bool dire_engine_owner_script_request(DireEngineOwner *h,
        unsigned category,unsigned action,unsigned native_kind) {
    if(h->failed || !h->actor || !h->interpreting || native_kind!=0) {
        ((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return dire_engine_owner_publish(h,
        dire_combat_owner_script(h->actor,false,category,action));
}
static inline bool dire_engine_owner_query(DireEngineOwner *h,unsigned query,unsigned *result) {
    if(h->failed || !h->actor)return dmcap_false(__FILE__,__func__,__LINE__);
    /* Current-owner fields and pre-captured pose only; no guest recursion. */
    if(!dire_combat_queries_read(h->actor,&h->pose,query,result)) {
        ((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static inline bool dire_engine_owner_presentation_service(void *context,unsigned api,
        unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,unsigned *result,float *fp) {
    DireEngineOwner *h=context;
    if(api==DM_PRESENTATION_EVENT) {
        DireBattleCommand q={.api=DM_PRESENTATION_EVENT,.a={a}};
        DireBattleHost *services=&h->actor->body.other;
        if(!services->call(services->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        *result=q.result;*fp=q.float_result;return true;
    }
    if(api==DM_PRESENTATION_FRAME) {
        DireBattleCommand q={.api=api,.a={a,b,c,d},.fp={x,y}};
        if(!dire_engine_motion_call(&h->motion,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        *result=q.result;*fp=q.float_result;return true;
    }
    if(api==0x2592ec0) {
        DireBattleCommand q={.api=api,.a={a,b,c,d},.fp={x,y}};
        DireBattleHost *services=&h->actor->body.other;
        if(!services->call(services->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        *result=q.result;*fp=q.float_result;return true;
    }
    return dire_combat_native_service(&h->native,api,a,b,c,d,x,y,result,fp);
}
static inline bool dire_engine_owner_presentation(DireEngineOwner *h,unsigned clip) {
    if(h->failed || !h->actor)return dmcap_false(__FILE__,__func__,__LINE__);
    if(h->read) {
        float dt;
        DireBattleCommand event={.api=0x21119b8};
        DireBattleHost *services=&h->actor->body.other;
        if(!services->call(services->context,&event) || !dire_engine_owner_capture(h,&dt))return dmcap_false(__FILE__,__func__,__LINE__);
        bool ok=dire_presentation_events_step(clip,dire_engine_owner_presentation_service,h,true,event.result);
        DireBattleCommand esq={.api=0x2375c58};
        if(ok)ok=services->call(services->context,&esq);
        return dire_engine_owner_publish(h,ok);
    }
    /* Bind-only native-slot fixtures retain their explicitly supplied GU
     * presentation context. Production init always installs native inputs. */
    bool ok=dire_combat_native_presentation(&h->native,clip);
    if(!ok)((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);
    return ok;
}
#endif
