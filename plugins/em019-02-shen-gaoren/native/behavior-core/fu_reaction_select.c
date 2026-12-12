/* ULUS-10391 em55, 09D1DF58..09D1E298 plus 09D1A9E0 entry.
 * Input result is the byte returned by original 09AC7A08, NOT a GU action ID
 * or an HP delta. This module does not produce hit accumulation/classification.
 * Limb names are deliberately neutral: no inferred anatomical side or color.
 */
typedef unsigned int RsU32;
typedef struct {
    RsU32 result,pose,main,sub,part;
    int stages[4];             /* signed bytes entity+7B9..7BC */
    RsU32 counts[8];           /* unsigned bytes entity+582+8*i */
} FuReactionSelectInput;
typedef struct {
    RsU32 kind,main,sub,priority; /* 0=no request, 1=action, 2=ACCA30 service */
} FuReactionSelectOutput;

void shen_reaction_select(const FuReactionSelectInput *s,FuReactionSelectOutput *o) {
    unsigned result=(unsigned char)s->result,pose=(unsigned char)s->pose;
    unsigned main=(unsigned char)s->main,sub=(unsigned char)s->sub;
    unsigned part=(unsigned char)s->part;
    o->kind=o->main=o->sub=o->priority=0;
    if(result==1 || result==2) {
        o->kind=1;o->main=5;o->priority=2;return;
    }
    if(result==17) {o->kind=2;return;}
    if(result==3) {
        unsigned next=pose==1?7u:21u;
        if(main==4 && sub==next)return;
        o->kind=1;o->main=4;o->sub=next;o->priority=2;return;
    }
    if(result!=12)return;
    unsigned next;
    if(pose==1) {
        if(part>=8)return;
        if(part==0 || part==1)next=7;
        else if(part==2 || part==7)next=(unsigned char)s->counts[part]>=2?7u:0u;
        else next=part+((signed char)s->stages[part-3]>0?10u:6u);
    } else {
        unsigned all=1;
        for(unsigned i=0;i<4;i++)if((signed char)s->stages[i]<2)all=0;
        if(all)next=main==3 && sub==1?8u:6u;
        else {
            if(part>=8)return;
            next=(part>=3 && part<=6)?part+((signed char)s->stages[part-3]>0?14u:(unsigned)-1):1u;
        }
    }
    o->kind=1;o->main=4;o->sub=next;o->priority=2;
}

typedef struct {float speed;int stages[4];} FuReactionEntryState;
typedef struct {RsU32 mark_service,main,sub,priority;} FuReactionEntryOutput;
void shen_reaction_enter(FuReactionEntryState *s,const RsU32 *args,FuReactionEntryOutput *o) {
    unsigned raw=args[0],sub=(unsigned short)raw;
    s->speed=1.f;
    o->mark_service=0;o->main=4;o->sub=raw;o->priority=args[1];
    if(sub>=2 && sub<=5)s->stages[sub-2]=1;
    else if(sub==6 || sub==8) {
        for(unsigned i=0;i<4;i++)s->stages[i]=0;
        o->mark_service=1; /* original 09AD8048(entity,1), external effects required */
    } else if(sub>=9 && sub<=12)s->stages[sub-9]=1;
    else if(sub>=13 && sub<=16)s->stages[sub-13]=2;
    else if(sub>=17 && sub<=20)s->stages[sub-17]=2;
}
