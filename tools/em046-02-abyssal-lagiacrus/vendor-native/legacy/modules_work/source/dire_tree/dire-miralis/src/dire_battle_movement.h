/* Source category2 dispatcher258DBB0. Scripted variants retain their original
 * source slot/area/target-kind gates. They produce velocity toward source
 * points102/104; they never set XYZ to a shore anchor. Turn-table services
 * name the already extracted four64B tables, not host addresses. */
#ifndef DIRE_BATTLE_MOVEMENT_H
#define DIRE_BATTLE_MOVEMENT_H
static inline bool dire_battle_movement(DireBattleState *s,unsigned action,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0;float f=0;
#define B(api,a,b,c,d,x,y) do {if(!dire_battle_call(h,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define PLAY(clip,blend) B(DM_PLAY,clip,blend,0,1,0,0)
#define FRAME(mode,lo,hi) B(DM_FRAME,mode,0,0,0,lo,hi)
#define DONE() do {B(DM_DONE,0,0,0,0,0,0);if(r)return dire_battle_finish(s,p->mode==2,h);} while(0)
    if(action>31 || (action>=8 && action<=11) || action==20)return true;
    if(action<=6) {
        if(action==6)B(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
        if(p->phase==0) {
            p->phase++;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);PLAY(3,60);
            B(0x25a5f7c,0,0,0,0,0,0);float distance=-(216.0f*f);
            float offset=action==1?-100:action==2?-900:action==3?-1200:0;
            B(0x25bb8e8,0,0,0,0,distance+offset,0);
            if(action>=4) {
                float limit=distance+(action==4?1000:1800);
                if(s->target_distance>limit)s->target_distance=limit;
            }
        } else if(p->phase==1) {
            B(0x25bb350,48,0,0,0,0,0);B(0x25bba04,0,0,0,0,0,0);if(r)p->phase++;
        } else if(p->phase==2) {
            FRAME(0,246,0);bool end=!!r;
            if(!end){FRAME(0,900,0);end=!!r;}
            if(end){p->phase++;PLAY(5,10);}
            else {FRAME(0,556,0);if(r){p->phase++;PLAY(4,10);}}
        } else if(p->phase==3)DONE();
        return true;
    }
    if(action==7 || action==12 || action==13 || action==14) {
        if(action==7)B(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
        if(p->phase==0) {
            p->phase++;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);
            PLAY(action==13?16:action==14?18:6,20);
        } else if(p->phase==1) {
            if(action==7 || action==12) {
                FRAME(3,110,150);if(r)B(0x25bb350,48,0,0,0,0,0);
                FRAME(3,250,320);if(r)B(0x25bb350,48,0,0,0,0,0);
            } else if(action==14){FRAME(1,40,0);if(r)B(0x25bb350,64,0,0,0,0,0);}
            DONE();
        }
        return true;
    }
    bool scripted=action==21 || action==22 || action==23 || action==24 || action==25 ||
        action==27 || action==30 || action==31;
    if(scripted) {
        s->source_d18=1;
        B(DM_SUPPRESS_REACTION,0,0,0,0,0,0);B(DM_SLOPE_HOLD,0,0,0,0,0,0);
        B(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
    }
    bool quarter=action==17 || action==18 || action==24 || action==25 || action>=28;
    bool first_set=action>=28;
    unsigned side=action==18 || action==25 || action==29 || action==31;
    unsigned table=action==15 || action==21?0:action==16 || action==22?1:
        action==19 || action==23?2:3;
    const unsigned ids[4]={0x1004bb98,0x1004bbd8,0x1004bc18,0x1004bc58};
    float begin=quarter?(first_set?90:60):table==0?26:table==1?90:60;
    float end=!quarter && table==0?172:!quarter && table==3?100:150;
    float duration=quarter?(first_set?60:90):table==0?146:table==1?60:table==2?90:40;
    if(p->phase==0) {
        p->phase++;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);
        if(quarter)PLAY(first_set?11+side:14+side,60);
        else B(0x25bc54c,ids[table],0,0,0,0,0);
        if(scripted) {
            /*25BDC40 clears only XYZ. The subsequent source special gate
             * also clears W, and multiplies each rounded velocity by rate. */
            for(unsigned i=0;i<3;i++)p->velocity[i]=0;
            if(s->slot==14 && s->area==1) {
                float point[3]={s->position[0],p->y,s->position[2]};
                if(s->target_kind==1 || s->target_kind==3) {
                    DireBattleCommand q={.api=0x25a25dc,.a={s->target_kind==1?0x102:0x104}};
                    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
                    for(unsigned i=0;i<3;i++)point[i]=q.local[i];
                }
                float x=point[0]-s->position[0],z=point[2]-s->position[2];
                p->velocity[0]=x/duration;p->velocity[1]=0;p->velocity[2]=z/duration;s->velocity_w=0;
                B(DM_RATE,0,0,0,0,0,0);
                for(unsigned i=0;i<3;i++)p->velocity[i]*=f;
            }
        }
    } else if(p->phase==1) {
        if(scripted) {
            B(0x25b9420,3,0,0,0,begin,end);
            if(r)B(DM_INTEGRATE,0,0,0,0,f,0);
        }
        if(quarter) {
            B(0x25bb568,side?0xffffc000u:0x4000,0,0,0,begin,end);DONE();
        } else {B(0x25bc71c,ids[table],0,0,0,0,0);if(r)return dire_battle_finish(s,p->mode==2,h);}
    }
#undef DONE
#undef FRAME
#undef PLAY
#undef B
    return true;
}
#endif
