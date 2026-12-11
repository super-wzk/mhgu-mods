/* Private M2 ordinary-leg-hit adapter. Included after GuM1's definition.
 * Real GU per-contact effective amounts -> explicit DEBUG FU input units.
 * Baseline threshold500/rate1 are NOT confirmed task1218 parameters. The
 * opt-in SHEN_COMBAT_PARTS uses source base thresholds, explicit multiplier1.
 * GU keeps HP and
 * part/break bookkeeping. Only damage-dispatch result2 (ordinary flinch) is
 * replaced; zero is observed. Other dispatch categories/lifecycle pass through.
 * Complete FU status/break services and original task timing are not implied.
 */
#include "../behavior-core/fu_part_batch.c"
#include "../behavior-core/fu_damage_classify.c"
#include "../behavior-core/fu_reaction_select.c"
#include "../behavior-core/fu_reaction.c"
#ifdef SHEN_COMBAT_PARTS
#include "../stage-m3b/combat_parts.c"
#endif
enum { M2_REACTION=7 };
#ifdef SHEN_FORTRESS_BATTLE
static int fortress_reaction_source(GuM1 *,unsigned *,unsigned *);
#endif
typedef struct {
    unsigned owner,batches,contacts,rejected,handled,pending,active,sub;
    unsigned entered,finished,start_tick,last_result,last_part,last_dispatch;
    unsigned packet_contacts,packet_unknown,packet[8];
    FuPartBatchState parts;
    FuReactionEntryState entry;
    FuReactionState action;
    unsigned last_damage[8],last_crossed,saved_q,saved_area;
} ShenM2Reaction;
ShenM2Reaction shen_m2_reaction;
#ifdef SHEN_COMBAT_VISUAL
extern void shen_combat_visual_reset(void);
unsigned shen_combat_visual_input(unsigned owner,int *stages,unsigned *count) {
    if(shen_m2_reaction.owner!=owner)return 0;
    for(unsigned i=0;i<4;i++)stages[i]=shen_m2_reaction.entry.stages[i];
    *count=shen_m2_reaction.parts.counts[2];return 1;
}
#endif
/* Visible named debug parameters, recorded by installer/reader. */
int shen_m2_debug_part_threshold=500;
float shen_m2_debug_part_rate=1.f;
#ifdef SHEN_BODY_PORT
unsigned shen_m2_body_part2_count(unsigned owner) {
    return shen_m2_reaction.owner==owner?shen_m2_reaction.parts.counts[2]:0;
}
#endif
void shen_m2_reaction_reset(void) {
#ifdef SHEN_COMBAT_VISUAL
    shen_combat_visual_reset();
#endif
    for(unsigned i=0;i<sizeof(shen_m2_reaction);i++)((volatile unsigned char *)&shen_m2_reaction)[i]=0;
#ifdef SHEN_COMBAT_PARTS
    combat_parts_reset();
#endif
}
static void reaction_clear_packet(void) {
    shen_m2_reaction.packet_contacts=shen_m2_reaction.packet_unknown=0;
    for(unsigned i=0;i<8;i++)shen_m2_reaction.packet[i]=0;
}
/* The body-port candidate supplies identity from a validated record address.
 * Legacy packages retain the original bone mapping below. Neither input API
 * changes GU damage or the debug threshold/rate policy. */
void shen_m2_reaction_contact_part(unsigned owner,unsigned part,int effective,unsigned kind) {
    ShenM2Reaction *r=&shen_m2_reaction;
    if(r->owner!=owner)return;
    r->contacts++;r->packet_contacts++;
    if(part>=8 || kind>1 || effective<0){r->packet_unknown++;r->rejected++;return;}
    r->packet[part]=(r->packet[part]+(unsigned)effective)&65535u;
}
void shen_m2_reaction_contact(unsigned owner,unsigned bone,int effective,unsigned kind) {
    unsigned part=bone==5||bone==6?3:bone==13||bone==14?4:
                  bone==9||bone==10?5:bone==17||bone==18?6:8;
    shen_m2_reaction_contact_part(owner,part,effective,kind);
}
/* Called after native HP/part arithmetic and BEFORE GU animation dispatch.
 * It never changes HP, host action/category, BDD, world position or death. */
static int reaction_dispatch(GuM1 *s,void *obj,unsigned dispatch) {
    ShenM2Reaction *r=&shen_m2_reaction;
    if(r->owner!=(unsigned)obj)return 0;
    r->last_dispatch=dispatch;
#ifdef SHEN_FORTRESS_BATTLE
    unsigned source_main=r->active?4u:1u,source_sub=r->active?r->sub:0u;
    int phase_ok=s->phase==M1_ROUTE || s->phase==M2_REACTION;
    if(!r->active)phase_ok=fortress_reaction_source(s,&source_main,&source_sub);
#endif
    unsigned rec=FIELD(unsigned,obj,0x1428);
    unsigned fatal=rec && FIELD(int,rec,0x370)<=0;
    if(!rec || FIELD(u16,obj,0x73e0) ||
#ifdef SHEN_FORTRESS_BATTLE
       !phase_ok ||
#else
       (s->phase!=M1_ROUTE && s->phase!=M2_REACTION) ||
#endif
       (FIELD(u8,obj,0x1054)==1 && s->gu.route.q==5) ||
       (dispatch!=0 && dispatch!=2 && !(fatal && dispatch==1)) ||
       r->packet_unknown || !r->packet_contacts) {
        reaction_clear_packet();return 0;
    }
    FuPartBatchInput in;FuPartBatchOutput out;
    for(unsigned i=0;i<8;i++) {
        in.damage[i]=(int)(short)r->packet[i];
#ifdef SHEN_COMBAT_PARTS
        in.reset[i]=combat_threshold(i);
#else
        in.reset[i]=shen_m2_debug_part_threshold;
#endif
        r->last_damage[i]=r->packet[i];
    }
    in.rate=shen_m2_debug_part_rate;r->parts.mask=0;
    shen_part_batch(&r->parts,&in,&out);r->batches++;r->last_crossed=out.crossed;r->last_part=out.part;
#ifdef SHEN_COMBAT_PARTS
    combat_shell_break(out.reset_mask,r->parts.counts[2]);
#endif
    /* FU AC7C04..7E94 commits parts / AD4A40 BEFORE AC8008's death
     * decision. A fatal shell count4 therefore still awards its mark.
     * Leg completion is an action-entry service (main4 sub6/8), so death
     * must bypass that selector and any previously pending hit response.
     * Return0 preserves GU dispatch1 and its native death registration. */
    if(fatal) {
        r->last_result=1;r->pending=0;
        reaction_clear_packet();return 0;
    }
    FuDamageClassState cs={s->gu.motion.pose,
#ifdef SHEN_FORTRESS_BATTLE
        source_main,
#else
        r->active?4u:1u,
#endif
        1,0,0,0,0,0,0,0};
    FuDamageClassInput ci={out.crossed,0,0};FuDamageClassOutput co;
    shen_damage_classify(&cs,&ci,&co);r->last_result=co.result;
    /* Only the ordinary classifier subset is supported. Auxiliary services
     *4/5 are FU housekeeping; GU lifecycle remains native, not FU-equivalent. */
    if(co.result==12 && !r->pending) {
        FuReactionSelectInput si;
        si.result=12;si.pose=s->gu.motion.pose;
#ifdef SHEN_FORTRESS_BATTLE
        si.main=source_main;si.sub=source_sub;
#else
        si.main=1;si.sub=0;
#endif
        si.part=out.part;
        for(unsigned i=0;i<4;i++)si.stages[i]=r->entry.stages[i];
        for(unsigned i=0;i<8;i++)si.counts[i]=r->parts.counts[i];
        FuReactionSelectOutput so;shen_reaction_select(&si,&so);
        if(so.kind==1 && so.main==4
#ifndef SHEN_COMBAT_PARTS
           && so.sub!=6 && so.sub!=8
#endif
           ) {
            r->pending=1;r->sub=so.sub;r->saved_q=s->gu.route.q;r->saved_area=FIELD(u8,obj,0x1054);
        }
    }
    reaction_clear_packet();if(dispatch==2)r->handled++;
    return dispatch==2;
}
static int reaction_tick(GuM1 *s,void *obj,const GuM1Observation *obs) {
    ShenM2Reaction *r=&shen_m2_reaction;
    if(!r->owner) {
        r->owner=(unsigned)obj;
#ifdef SHEN_FULL_QUEST
        extern volatile unsigned shen_test_red_legs;
        if(shen_test_red_legs)for(unsigned i=0;i<4;i++) {
            r->entry.stages[i]=i==0?2:i==1?1:0;
            r->parts.counts[i+3]=(unsigned)r->entry.stages[i];
        }
#endif
#ifdef SHEN_COMBAT_PARTS
        combat_parts_bind(r->owner,s->gu.config.game_base);
        for(unsigned i=0;i<8;i++){r->parts.remaining[i]=combat_threshold(i);r->parts.active[i]=1;}
#else
        for(unsigned i=0;i<8;i++){r->parts.remaining[i]=shen_m2_debug_part_threshold;r->parts.active[i]=1;}
#endif
    }
    if(!r->pending && !r->active)return 0;
    if(r->pending) {
        r->pending=0;r->active=1;r->entered++;
        for(unsigned i=0;i<sizeof(r->action);i++)((volatile unsigned char *)&r->action)[i]=0;
        unsigned args[2]={r->sub,2};FuReactionEntryOutput eo;
        shen_reaction_enter(&r->entry,args,&eo);s->phase=M2_REACTION;
#ifdef SHEN_COMBAT_PARTS
        if(eo.mark_service)combat_mark(r->sub);
#endif
        r->action.speed=r->entry.speed;
    }
    FuReactionInput in={r->sub,obs?obs->play_flags:1};FuReactionOutput out;
    shen_reaction_step(&r->action,&in,&out);stop_host(&s->gu,obj);
    s->gu.motion.pose=r->action.pose;s->gu.motion.speed=r->action.speed;
    if(out.clip>=0){play(&s->gu,obj,(unsigned)out.clip);r->start_tick=out.start_tick;s->gu.reason=76;}
    if(out.finished) {
#ifdef SHEN_COMBAT_PARTS
        if(r->sub==6 || r->sub==8)shen_combat_parts.special_finished++;
#endif
        r->active=0;r->finished++;s->gu.motion.wake=1;s->gu.motion.remaining=0;
        play(&s->gu,obj,r->action.pose?1:30);s->gu.reason=77;s->phase=M2_ROUTE_RESUME;
        /* Existing original-VM-checked route adapters reselect from preserved q.
         * Do not increment q, move XYZ, or resume an obsolete movement budget. */
    }
    return 1;
}
