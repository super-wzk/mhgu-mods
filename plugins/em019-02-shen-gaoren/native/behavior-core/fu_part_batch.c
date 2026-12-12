/* FU species55 mode8 batch, from AC8450's eight-slot aggregation and
 * AC7C04..AC7CEC. One call is ONE source damage batch, not one GU contact.
 * Effective reset thresholds are caller inputs from AD3C10/AD3C88; this is
 * not a claim that quest1218 uses the unscaled base500.
 */
typedef struct {
    int remaining[8];
    unsigned counts[8],active[8],mask;
} FuPartBatchState;
typedef struct {
    int damage[8],reset[8];
    float rate;
} FuPartBatchInput;
typedef struct {
    int damage,heal,scaled[8];
    unsigned part,crossed,reset_mask;
} FuPartBatchOutput;

/* Source wrap is SH/LH, not saturation. Conversions are explicit so the
 * portable core does not depend on signed-overflow behavior. */
static int part_s16(unsigned x) {return (int)(x&32767u)-(int)(x&32768u);}
void shen_part_batch(FuPartBatchState *s,const FuPartBatchInput *in,FuPartBatchOutput *o) {
    int max_raw=0;
    o->damage=o->heal=0;o->part=o->crossed=o->reset_mask=0;
    s->mask=(unsigned char)s->mask;
    for(unsigned i=0;i<8;i++) {
        int raw=part_s16((unsigned)in->damage[i]);
        /* Callers must supply a finite source rate with int32-convertible
         * product, as required by the original TRUNC.W.S instruction. */
        float product=(float)raw*in->rate;
        int scaled=part_s16((unsigned)(int)product);
        if(raw>0 && scaled==0)scaled=1;
        o->scaled[i]=scaled;
        if(scaled<0)o->heal=part_s16((unsigned)(o->heal-scaled));
        else {
            o->damage=part_s16((unsigned)(o->damage+scaled));
            if(raw>max_raw){max_raw=raw;o->part=i;}
        }
        int left=part_s16((unsigned)(part_s16((unsigned)s->remaining[i])-scaled));
        if(left>4000)left=4000;
        s->remaining[i]=left;
        if(left<=0) {
            o->crossed=1;o->reset_mask|=1u<<i;
            /* AD3C10 returns without writing an inactive slot. Count/mask
             * handling still occurs in its caller. */
            if((unsigned char)s->active[i])s->remaining[i]=part_s16((unsigned)in->reset[i]);
            if(!(s->mask&(1u<<i))) {
                s->mask|=1u<<i;
                unsigned count=(unsigned char)((unsigned char)s->counts[i]+1u);
                s->counts[i]=count<15?count:15;
            }
        }
    }
}
