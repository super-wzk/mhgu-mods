/* Bounded input observation inside existing part scope, plus opt-in player
 * contribution adapter. GU effective-part unit1 is NOT original FU damage;
 * retain unresolved flags even when admitted to the development AI ledger. */
#include "gu_hit_source.c"
#include "gu_hit_identity.c"
#include "gu_ai_input.h"
typedef struct {
    unsigned sequence,token,owner,part,area;
    GuHitSource source;
    int effective;
    unsigned unresolved;
    GuHitIdentity identity;
} GuHitObservation;
typedef struct {
    unsigned version,head,count,total,pending,unpaired;
    GuHitObservation active,rows[32];
} GuHitObservations;
GuHitObservations shen_m4_hit_inputs={.version=2};
void shen_m4_hit_reset(void) {
    unsigned *p=(unsigned *)&shen_m4_hit_inputs;
    for(unsigned i=0;i<sizeof(shen_m4_hit_inputs)/4;i++)p[i]=0;
    shen_m4_hit_inputs.version=2;
}
void shen_m4_hit_begin(unsigned base,const unsigned *frame,unsigned token,unsigned area) {
    GuHitObservations *s=&shen_m4_hit_inputs;
    if(s->pending){s->unpaired++;return;}
    GuHitObservation *r=&s->active;
    r->sequence=0;r->token=token;r->owner=frame[0];r->part=frame[1];r->area=area;
    shen_gu_hit_source(base,frame,&r->source);
    shen_gu_hit_identity(base,r->source.site,r->source.attack,r->source.object,
                         r->source.resolution,&r->identity);
    r->effective=0;
    /* bit0 FU amount conversion, bit1 FU source eligibility are unresolved.
     * bit2 no unique source slot; bit3 GU shared-category semantics. */
    r->unresolved=3|(r->source.resolution!=3?4:0)|(r->source.native_category==3?8:0);
    s->pending=1;
}
void shen_m4_hit_end(unsigned owner,int effective) {
    GuHitObservations *s=&shen_m4_hit_inputs;
    if(!s->pending || s->active.owner!=owner){s->unpaired++;return;}
    s->active.effective=effective;s->active.sequence=++s->total;
    GuHitObservation *r=&s->active;
    if(r->identity.identity==3 && r->source.slot<4 &&
       (r->source.kind==0 || r->source.kind==1) && effective>0)
        shen_ai_contact(owner,r->source.slot,r->source.object,effective);
    else if(shen_m4_ai_inputs.owner==owner)shen_m4_ai_inputs.unsupported++;
    /* Freestanding module: larger observation copies must not introduce an
     * unprovided compiler memcpy runtime. Copy the entire fixed-size row. */
    volatile unsigned char *to=(volatile unsigned char *)&s->rows[s->head];
    const volatile unsigned char *from=(const volatile unsigned char *)&s->active;
    for(unsigned i=0;i<sizeof(s->active);i++)to[i]=from[i];
    s->head=(s->head+1)%32;
    if(s->count<32)s->count++;
    s->pending=0;
}
