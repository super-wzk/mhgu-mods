/* Standalone core and opt-in body-package. Not in the installed M3a module.
 * Body identity is the actual validated record address, never bone alone:
 * several volumes share a bone; a foreign/unaligned pointer is not a contact.
 */
#include "body_adapter.h"
#include "body_candidate_data.h"
ShenBodyBinding shen_body_binding;

int shen_body_bind(ShenBodyBinding *s,unsigned owner,const void *rows,unsigned count) {
    if(!s || !owner || !rows || count!=SHEN_BODY_COUNT ||
       (s->owner && s->owner!=owner))return 0;
    const unsigned char *p=rows;
    for(unsigned i=0;i<SHEN_BODY_COUNT;i++)
        for(unsigned j=0;j<SHEN_BODY_STRIDE;j++)
            if(p[i*SHEN_BODY_STRIDE+j]!=shen_body_rows[i][j])return 0;
    /* Rebinding the same owner after a resource reload retains accumulated
     * source bits. A new lifetime must explicitly reset before claiming it. */
    if(!s->owner)s->mask=0;
    s->owner=owner;s->rows=(unsigned)rows;s->count=count;
    return 1;
}
unsigned shen_body_part(const ShenBodyBinding *s,unsigned owner,const void *body) {
    if(!s || s->owner!=owner || !owner || s->count!=SHEN_BODY_COUNT)return 8;
    unsigned delta=(unsigned)body-s->rows;
    if(delta>=SHEN_BODY_COUNT*SHEN_BODY_STRIDE || delta%SHEN_BODY_STRIDE)return 8;
    const unsigned char *p=body;
    const unsigned char *expected=shen_body_rows[delta/SHEN_BODY_STRIDE];
    for(unsigned j=0;j<SHEN_BODY_STRIDE;j++)if(p[j]!=expected[j])return 8;
    return expected[8];
}
unsigned shen_body_update_mask(ShenBodyBinding *s,unsigned owner,unsigned count) {
    if(!s || !owner || s->owner!=owner)return 0;
    /* Original 09D1E298..09D1E2D0 reads a byte and only ORs bits. This is
     * a private source state, NOT an assignment to GU record+3B4. */
    count=(unsigned char)count;
    if(count>=4)s->mask|=1u;
    if(count>=2)s->mask|=8u;
    s->mask=(unsigned char)s->mask;
    return s->mask;
}
int shen_body_reset(ShenBodyBinding *s,unsigned owner) {
    if(!s || !owner || s->owner!=owner)return 0;
    s->owner=s->rows=s->count=s->mask=0;
    return 1;
}
const unsigned char *shen_body_meat_row(unsigned row) {
    return row<7?shen_body_meat[row]:0;
}
