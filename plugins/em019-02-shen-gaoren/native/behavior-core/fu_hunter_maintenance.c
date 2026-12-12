/* FU 09AC9C08 candidate expiry and 09AD2A60 contribution mirror.
 * Supplied FU-normalized records, never offsets interpreted against GU.
 * Call order/cadence are external. keep_mask producer: fu_hunter_keep.c.
 * No conversion of the source timer to seconds or GPU frames.
 */
#include "fu_hunter_production.c"

/* FU09C44E4C..09C44E84, admitted contact contribution writer only.
 * amount is the final S1 at this site, also added to +3B8 per-part pending
 * damage; it is NOT aggregate HP loss. Upstream damage calculation is not
 * implemented here. A contact owner of FF is skipped before attacker access.
 */
typedef struct {
    unsigned contact_owner,attacker_kind,attacker_id;
    int amount;
} FuHunterContributionHit;
void shen_hunter_contribution_hit(short ledger[4],const FuHunterContributionHit *hit) {
    if((unsigned char)hit->contact_owner==255 || (unsigned char)hit->attacker_kind!=0)return;
    unsigned slot=hit->attacker_id&3;
    ledger[slot]=(short)((unsigned)(int)ledger[slot]+(unsigned)hit->amount);
}

typedef struct {
    unsigned mask,keep_mask;
    int timer[4],table_timer;
} FuHunterExpiry;

unsigned shen_hunter_expire(FuHunterExpiry *s) {
    unsigned mask=(unsigned char)s->mask,keep=(unsigned char)s->keep_mask;
    for(unsigned i=0;i<4;i++) {
        unsigned bit=1u<<i;
        if(keep&bit) {
            mask|=bit;s->timer[i]=(short)s->table_timer;
        } else if(mask&bit) {
            /* Original signed-short store THEN signed-short comparison.
             * -32768 decrements to32767; do not clamp it or widen the test. */
            s->timer[i]=(short)((short)s->timer[i]-1);
            if(s->timer[i]<=0)mask&=~bit;
        }
    }
    s->mask=mask;return mask;
}

typedef struct {
    unsigned stage,mask;
    int priority[4],timer[4],contribution[4],mirror[4],table_timer;
    FuPriorityPlayer players[4];
    /* Already selected per-player category1 parameters. Skill and special
     * status mapping belongs at the adapter; no guessed default here. */
    FuPriorityParameter parameter[4];
} FuHunterContributions;

void shen_hunter_contributions(FuHunterContributions *s) {
    for(unsigned i=0;i<4;i++) {
        FuPriorityPlayer *h=&s->players[i];
        if(!h->present || (short)s->contribution[i]==(short)s->mirror[i])continue;
        s->mirror[i]=(short)s->contribution[i];
        FuHunterPriorityInput in={h->present,h->flags,h->action,s->stage,h->stage,i,s->mask,
            s->priority[i],s->parameter[i].increment,s->parameter[i].cap,s->timer[i],s->table_timer};
        FuHunterPriorityOutput out;shen_hunter_priority_add(&in,&out);
        s->priority[i]=out.priority;s->timer[i]=out.timer;s->mask=out.mask;
    }
}
