/* Species55 classification decision AC80A4..AC8390, after HP/death/protection
 * and part processing. No GU action aliases. Exact service outputs are input
 * dependencies; service requests below must be performed by the caller.
 * Shared commit/animation reset AC8390..8420 remains outside this function.
 */
typedef struct {
    unsigned pose,main,hit_active,hit_kind,hit_state;
    int field5f0,field5f2;
    unsigned status521,status522,flags638;
} FuDamageClassState;
typedef struct {
    unsigned crossed,query8310,query8458;
} FuDamageClassInput;
typedef struct {
    unsigned result,commit;
    /* Ordered calls: 1=AD0A98, 2=AC93B0(1,species param),
     * 3=virtual E4, 4=AC7478(0), 5=AC74B0(0). Queries are inputs. */
    unsigned count,services[5];
} FuDamageClassOutput;
static unsigned damage_special(const FuDamageClassState *s) {
    return (signed char)s->field5f0!=0 || (signed char)s->field5f2!=0;
}
static void damage_service(FuDamageClassOutput *o,unsigned id) {o->services[o->count++]=id;}
static unsigned damage_status(const FuDamageClassState *s,FuDamageClassOutput *o) {
    unsigned kind=(unsigned short)s->hit_kind;
    if(kind==8 || kind==12)return 0;
    unsigned mask=(unsigned char)s->status522&~4u;
    switch((unsigned char)s->status521) {
    case 4:mask&=~8u;break;case 1:mask&=~1u;break;
    case 2:mask&=~2u;break;case 5:mask&=~16u;break;
    }
    if(!mask)return 0;
    if((unsigned char)s->pose==2){damage_service(o,1);return 1;}
    if(mask&8)return 4;
    if(mask&1)return 2;
    /* Original tests bit16 after bit2 and overrides result3 with5. */
    if(mask&16)return 5;
    return mask&2?3u:0u;
}
void shen_damage_classify(FuDamageClassState *s,const FuDamageClassInput *in,FuDamageClassOutput *o) {
    unsigned result=0,kind=(unsigned short)s->hit_kind;
    o->result=o->commit=o->count=0;
    for(unsigned i=0;i<5;i++)o->services[i]=0;
    if(!damage_special(s) && kind==9 && (unsigned char)in->query8310==1){result=18;goto commit;}
    if((signed char)s->field5f0==0) {
        if(kind==12){result=3;goto commit;}
        if(kind==8){result=4;goto commit;}
    }
    result=damage_status(s,o);
    if(result || (s->flags638&0x1000))damage_service(o,2);
    if(result==1){result=5;goto commit;}
    if(result==4){result=6;goto commit;}
    if(result==2 && damage_special(s) && (unsigned char)in->query8458==1){result=7;goto commit;}
    if(!damage_special(s) || !(unsigned char)in->query8458)s->status522=(unsigned char)s->status522&~1u;
    if(result==3){s->flags638&=~0x1000u;result=8;goto commit;}
    if(result==5){s->flags638&=~0x1000u;result=17;goto commit;}
    if(s->flags638&0x1000) {
        s->flags638&=~0x1000u;damage_service(o,3);result=9;goto commit;
    }
    if(!(unsigned char)s->hit_active)return;
    if((unsigned char)s->hit_state==2){result=10;goto commit;}
    if((unsigned char)s->hit_state!=4 && !damage_special(s))s->hit_state=0;
    if(s->flags638&0x2000){result=11;goto commit;}
    if((unsigned char)s->main==4)return;
    if((unsigned char)kind>=26 && (unsigned char)kind<31){result=in->crossed?16u:15u;goto commit;}
    if(in->crossed){result=12;goto commit;}
    if((unsigned char)s->hit_state==3){result=13;goto commit;}
    if(damage_special(s))return;
    damage_service(o,4);damage_service(o,5);result=14;
commit:
    o->result=result;o->commit=1;
}
