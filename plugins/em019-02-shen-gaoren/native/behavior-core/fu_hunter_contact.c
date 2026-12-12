/* Species55 admitted damage tail -> per-player ledger -> contribution/decay.
 * Source: sub09C449B0..44B64,44E4C..44E84;
 * task09AC676C/6774 and09AC6A50/6A58 call order.
 * This is a normalized core, NOT a GU damage-value conversion. The caller
 * supplies f27/f29/f26 AFTER original upstream computation/admission. No
 * defaults for those values, source eligibility, skill or player status.
 * Domain: finite binary32 with truncations representable in signed int32.
 * Target species is55; it cannot take the species29 quarter exemption/10x.
 */
#include "fu_hunter_maintenance.c"

/* The service9B67728(contact,0x40) branch only:09C43A80..43D3C.
 * Tables and the chosen hitzone row are supplied from the source resources.
 * Index/row selection and the OTHER attack branches belong to the caller.
 * No weapon names or GU offsets are inferred from FU species/field numbers. */
typedef struct {
    unsigned contact31,contact32,contact25;
    int attacking_body4;
    unsigned attacker_species,virtual18;
    float attack380,table_modes[4],table_raw,table_element;
    unsigned attacker10f0,attacker10f1,hitzone1,hitzone2,s7;
    unsigned skill2d,attacker424;
    float attacker1114;
} FuHunterContactFactorsInput;
typedef struct {
    float f27,f28,f29,attacker1114;
    unsigned stack84,stack88,mode;
} FuHunterContactFactorsOutput;

void shen_hunter_contact_factors(const FuHunterContactFactorsInput *in,
                                 FuHunterContactFactorsOutput *out) {
    unsigned c=(unsigned char)in->contact31;
    out->mode=c==255?0:c?1:!(unsigned char)in->contact32?0:
        (short)in->attacking_body4==1?3:2;
    out->f27=in->attack380;
    out->f28=in->table_element;
    volatile float factor=in->table_modes[out->mode]*in->table_raw;
    if((unsigned char)in->attacker_species==10) {
        factor=in->virtual18==5?1.3f:1.0f;out->f28=1.0f;
    }
    volatile float a=(float)(unsigned char)in->attacker10f0/100.0f;
    volatile float b=(float)(unsigned char)in->attacker10f1/100.0f;
    volatile float ha=(float)(unsigned char)in->hitzone1/100.0f;
    volatile float hb=(float)(unsigned char)in->hitzone2/100.0f;
    a=a*ha;b=b*hb;
    factor=factor*(a<b?b:a);
    out->stack84=1;out->stack88=!!((unsigned char)in->contact25&1);
    if((unsigned char)in->contact25&1) {
        if(a<b)out->stack84=0;else out->stack88=0;
    }
    if((unsigned char)in->s7 && factor>0.1f)factor=0.1f;
    out->attacker1114=in->attacker1114;
    if((unsigned char)in->skill2d==1 && ((unsigned short)in->attacker424&0x2000)) {
        volatile float boost=in->attacker1114*1.05f;
        factor=factor*boost;out->attacker1114=boost;
    }
    out->f29=factor;
}

typedef struct {
    unsigned base1e,percent77,type1f,contact_f,target_3cf;
    int target_4c0; /* Original LB: SIGNED BYTE, not short. */
    unsigned cancel_fp;
    float multiplier_f27,multiplier_f29,additional_f26;
    unsigned contact_owner,attacker_kind,attacker_id;
} FuHunterContactInput;
typedef struct {int amount;unsigned admitted,slot;} FuHunterContactOutput;

/* Source4393C..43A70 seeds f24/f22/f20/f23/f21 in this order. The other
 * branches may subsequently change them: never assume the seed is final. */
typedef struct {unsigned flags28,value2a;float components[5];} FuContactElementSeed;
void shen_hunter_contact_element_seed(FuContactElementSeed *s) {
    static const unsigned masks[5]={0x10,0x20,0x80,0x40,0x100};
    for(unsigned i=0;i<5;i++)if((unsigned short)s->flags28&masks[i])
        s->components[i]=(float)(unsigned char)s->value2a;
}
/* Source446D4..44818. Input components are AFTER all attack-side modifiers.
 * Preserve binary32 operations and the unusual accumulation order; moving
 * truncation before this sum changes small elemental contributions. */
typedef struct {float components[5];unsigned hitzone[5];float multiplier;} FuContactElements;
typedef struct {float scaled[5],additional;} FuContactElementsOutput;
void shen_hunter_contact_elements(const FuContactElements *in,FuContactElementsOutput *out) {
    for(unsigned i=0;i<5;i++) {
        volatile float ratio=(float)(unsigned char)in->hitzone[i]/100.f;
        volatile float value=in->components[i]*ratio;out->scaled[i]=value;
    }
    volatile float sum=out->scaled[0]+out->scaled[1];
    sum=out->scaled[3]+sum;sum=out->scaled[4]+sum;sum=out->scaled[2]+sum;
    out->additional=in->multiplier*sum;
}

int shen_hunter_contact_amount(const FuHunterContactInput *in) {
    unsigned base=(unsigned char)in->base1e;
    volatile float value=(float)base;
    if((unsigned char)in->percent77) {
        volatile float ratio=(float)(unsigned char)in->percent77/100.0f;
        value=value*ratio;
    }
    switch((unsigned char)in->target_3cf) {
    case 4:value=value*1.1f;break;
    case 2:if((signed char)in->target_4c0<=0)value=value*3.0f;break;
    }
    int amount;
    if((unsigned char)in->type1f==11)amount=-(int)base;
    else {
        value=value*in->multiplier_f29;
        value=in->multiplier_f27*value;
        amount=(short)(int)value;
    }
    if((unsigned char)in->contact_f)amount=(short)(amount/4);
    /* This fallback precedes the additive term, including negative values. */
    if(!amount && base)amount=1;
    return (short)((unsigned)amount+(unsigned)(int)in->additional_f26);
}

void shen_hunter_contact(FuHunterContributions *s,const FuHunterContactInput *in,
                         FuHunterContactOutput *out) {
    out->amount=shen_hunter_contact_amount(in);
    out->admitted=0;out->slot=255;
    if((unsigned char)in->cancel_fp || (unsigned char)in->contact_owner==255 ||
       (unsigned char)in->attacker_kind!=0)return;
    short ledger[4];
    for(unsigned i=0;i<4;i++)ledger[i]=(short)s->contribution[i];
    FuHunterContributionHit hit={in->contact_owner,in->attacker_kind,in->attacker_id,out->amount};
    shen_hunter_contribution_hit(ledger,&hit);
    for(unsigned i=0;i<4;i++)s->contribution[i]=ledger[i];
    out->admitted=1;out->slot=in->attacker_id&3;
}

void shen_hunter_contact_with_elements(FuHunterContributions *s,
    const FuHunterContactInput *in,const FuContactElements *elements,FuHunterContactOutput *out) {
    FuContactElementsOutput e;shen_hunter_contact_elements(elements,&e);
    FuHunterContactInput hit=*in;hit.additional_f26=e.additional;
    shen_hunter_contact(s,&hit,out);
}

typedef struct {
    unsigned selected,target_kind,near_mask,field542,species,map;
    int decay[4];
    FuPriorityParameter category2,category8;
} FuHunterContributionCycle;

void shen_hunter_contribution_cycle(FuHunterContributions *s,
                                    const FuHunterContributionCycle *in) {
    /* Called at the original pair's boundary, AFTER09AD52E0. This does not
     * implement that producer, candidate keep/expiry, or an update clock. */
    shen_hunter_contributions(s);
    FuPriorityUpdate u;
    u.stage=s->stage;u.mask=s->mask;u.table_timer=s->table_timer;
    u.selected=in->selected;u.target_kind=in->target_kind;u.near_mask=in->near_mask;
    u.field542=in->field542;u.species=in->species;u.map=in->map;
    u.category2=in->category2;u.category8=in->category8;
    for(unsigned i=0;i<4;i++) {
        u.priority[i]=s->priority[i];u.timer[i]=s->timer[i];
        u.players[i]=s->players[i];u.decay[i]=in->decay[i];
    }
    shen_hunter_priority_update(&u);
    s->mask=u.mask;
    for(unsigned i=0;i<4;i++){s->priority[i]=u.priority[i];s->timer[i]=u.timer[i];}
}
