/* GU registry/target eligibility follows C53E4..C5510; world position follows
 * C5514..C5534. FU rules never read these GU offsets directly.
 * Unknown skill/status mappings remain a mask, not silently false FU inputs. */
#include "gu_hunter_input.h"
#define HUF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
GuHunterInputs shen_m2_hunters;
static Hu32 hunter_stage(Hu32 area) {
    switch(area) {case 1:return 14;case 2:return 30;case 3:return 28;
        case 4:return 11;case 5:return 12;case 6:return 31;case 0:return 10;default:return 0xffffu;}
}
void shen_m2_hunters_reset(void) {
    for(Hu32 i=0;i<sizeof(shen_m2_hunters);i++)((volatile unsigned char *)&shen_m2_hunters)[i]=0;
}
void shen_m2_hunters_sample(Hu32 base,void *obj) {
    GuHunterInputs *s=&shen_m2_hunters;
    if(s->owner!=(Hu32)obj){shen_m2_hunters_reset();s->owner=(Hu32)obj;}
    s->updates++;s->area=HUF(unsigned char,obj,0x1054);
    void *list=HUF(void *,base+0x1885b58,0),*record=HUF(void *,obj,0x1428);
    for(Hu32 i=0;i<4;i++) {
        GuHunterInput *h=&s->hunters[i];
        for(Hu32 j=0;j<sizeof(*h);j++)((volatile unsigned char *)h)[j]=0;
        void *p=list?HUF(void *,list,0x1c+4*i):0;
        if(!p)continue;
        h->object=(Hu32)p;h->valid=HUNTER_PRESENT;
        Hu32 *vt=HUF(Hu32 *,p,0);
        void *d=((void *(*)(void *))vt[5])(p);
        for(;d;d=HUF(void *,d,0x10))
            if(HUF(Hu32,d,4)==HUF(Hu32,base+0x1898670,4)){h->valid|=HUNTER_CLASS;break;}
        if(!(h->valid&HUNTER_CLASS))continue;
        if(((int(*)(void *))vt[0x88/4])(p)==1)h->valid|=HUNTER_ACTIVE;
        if(((int(*)(unsigned))(base+0x49240))(HUF(unsigned char,p,0x1051))==0)
            h->valid|=HUNTER_TARGETABLE;
        h->area=HUF(unsigned char,p,0x1054);h->fu_stage=hunter_stage(h->area);
        h->action_category=HUF(unsigned short,p,0x2506);h->action_number=HUF(unsigned short,p,0x250a);
        float squared=0;int finite=record!=0;
        for(Hu32 j=0;j<3;j++) {
            h->xyz[j]=HUF(float,p,0x40+4*j);
            float delta=record?h->xyz[j]-HUF(float,record,0x40+4*j):0;
            finite=finite && __builtin_isfinite(delta);squared+=delta*delta;
        }
        if(finite && __builtin_isfinite(squared)) {
            __asm__("vsqrt.f32 %0,%1":"=t"(h->distance3d):"t"(squared));h->valid|=HUNTER_FINITE;
        }
        if(h->area==s->area)h->valid|=HUNTER_SAME_AREA;
        /* bit0 FU action3 correspondence; bit1 skill15/16; bit2 status1138;
         * bit3 status10000; bit4 special target point09ABA0C8. These still
         * prevent declaring a fully sourced FU priority producer in GU. */
        h->unresolved=31;
    }
}
