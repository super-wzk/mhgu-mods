/* Source258E580/258EEBC/258F360/2590B70/2591198. Included after
 * battle services: source bone identifiers stay query inputs, not GU indices.
 * Emitter commands preserve the source launch recipe, never a guessed class. */
#ifndef DIRE_BATTLE_PROJECTILE_ACTIONS_H
#define DIRE_BATTLE_PROJECTILE_ACTIONS_H
static inline uint16_t dire_battle_degrees(float degrees) {
    float a=degrees*65536.0f,b=a/360.0f,c=b+0.5f;
    return (uint16_t)(int32_t)c;
}
static inline bool dire_battle_aim_pair(DireBattleState *s,DireBattleHost *h,
        unsigned first,unsigned second,unsigned bone,float limit,float speed,float deadzone) {
    DireBattleCommand q={.api=0x258ec30,.a={first,second,s->direction,bone},
        .fp={limit,speed,deadzone},.float_result=s->lean};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    s->lean=q.float_result;return true;
}
static inline bool dire_battle_joint_fx(DireBattleHost *h,unsigned selector,unsigned bone,
        unsigned x,unsigned y,unsigned z,unsigned w) {
    unsigned bank=0;float f=0;
    if(!dire_battle_call(h,0x25be8a8,0,0,0,0,0,0,&bank,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleCommand q={.api=0x2371a54,.a={bank,selector,bone,x,y,z,w}};
    return h->call(h->context,&q);
}
/*258A714 with sound=-1 only builds this launch descriptor. Keep kind0,
 * bone4, local vector and16-bit pitch/yaw, then submit to the original emitter.
 *2187BDC additionally uses the current actor target vector, never a cached
 * enqueue pose;2187BD0 has no target/serial arguments. */
static inline bool dire_battle_projectile(DireBattleHost *h,unsigned api,unsigned shell,
        unsigned pitch,unsigned yaw,const float *local) {
    DireBattleCommand q={.api=api,.a={shell,0,4,(uint16_t)pitch,(uint16_t)yaw,
        api==0x2187bdc?65535:0},.local={local[0],local[1],local[2],0}};
    return h->call(h->context,&q);
}
static inline bool dire_battle_bone(DireBattleHost *h,unsigned api,unsigned bone,float *out) {
    DireBattleCommand q={.api=api,.a={bone}};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<3;i++)out[i]=q.local[i];
    return true;
}
static inline bool dire_battle_direction(DireBattleHost *h,const float *a,const float *b,unsigned *out) {
    DireBattleCommand q={.api=0x205d138,.local={a[0],a[1],a[2],0,b[0],b[1],b[2],0}};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    *out=q.result;return true;
}
static inline bool dire_battle_breath(DireBattleState *s,unsigned action,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0,unused=0;float f=0;
    bool side=action>=23;unsigned kind=action==23?0:action==24?1:2;
    const float zero[3]={0,0,0};
#define B(api,a,b,c,d,x,y) do {if(!dire_battle_call(h,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define FRAME(mode,value) B(DM_FRAME,mode,0,0,0,value,0)
#define FX(n) do {if(!dire_battle_effect(h,n,0,&unused))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define JOINT(n) do {if(!dire_battle_joint_fx(h,n,4,0,0,0,0))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    if(p->phase==0) {
        p->phase++;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);B(0x25ac8e4,0,0,0,0,0,0);
        B(DM_PLAY,side?56:action==4?70:69,60,0,1,0,0);return true;
    }
    if(p->phase==1 || (!side && action==5 && p->phase==2)) {
        bool second=!side && p->phase==2;
        FRAME(2,side?(kind==2?125:130):second?399:action==4?197:199);
        if(r) {
            B(0x25a2cbc,0,0,0,0,0,0);
            if(!dire_battle_aim_pair(s,h,side?73:action==4?71:77,side?74:action==4?72:78,
                    side?4:104,side?30:120,side?0.015f:0.03f,side?1.6f:0))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        if(!second) {FRAME(0,60);if(r)FX(side?(p->mode==2?98:96):8);}
        FRAME(0,side?80:second?370:action==4?140:160);
        if(r)JOINT(side?(p->mode==2?117:17):17);
        if(action==4) {FRAME(0,160);if(r)JOINT(17);}
        FRAME(0,side?110:second?390:180);
        if(r)JOINT(side?(p->mode==2?117:17):17);
        FRAME(0,side?140:second?404:action==4?202:204);
        if(r) {
            unsigned yaw=dire_battle_degrees(s->lean*(side?30.0f:120.0f));FX(18);
            if(!dire_battle_projectile(h,0x2187bdc,side?76:67,
                    side?(kind==0?0x250:kind==1?0x1000:0):0,yaw,zero))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        FRAME(side?0:1,side?150:second?412:212);
        if(r){JOINT(19);p->phase++;}
        return true;
    }
    if(p->phase==(action==5?3:2)) {
        B(DM_DONE,0,0,0,0,0,0);if(r)return dire_battle_finish(s,p->mode==2,h);
    }
#undef JOINT
#undef FX
#undef FRAME
#undef B
    return true;
}
static inline bool dire_battle_sweep(DireBattleState *s,unsigned kind,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0;float f=0;
#define B(api,a,b,c,d,x,y) do {if(!dire_battle_call(h,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define FRAME(mode,value) B(DM_FRAME,mode,0,0,0,value,0)
    if(p->phase==0) {
        p->phase++;s->saved_direction=0;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);
        B(DM_PLAY,(kind&1)?51:50,60,0,1,0,0);
        s->attack_bone=kind==0?10:kind==1?11:kind==2?14:15;return true;
    }
    if(p->phase==1) {
        B(0x25ad2b4,0,0,0,0,0,0);B(0x25ad298,0,0,0,0,0,0);
        FRAME(0,14);
        if(r) {
            B(0x25a2cbc,0,0,0,0,0,0);
            if(!dire_battle_direction(h,s->position,s->target,&r))return dmcap_false(__FILE__,__func__,__LINE__);
            int32_t delta=(int16_t)(uint16_t)(r-s->direction);
            float a=(float)delta*360.0f,b=a*0.0000152587890625f;
            float degrees=b < -45 ?45:b>45?45:b>-0.0f?b:-b;
            s->saved_direction=dire_battle_degrees(degrees);
        }
        FRAME(1,72);if(r)p->phase++;
        B(0x25b9420,4,0,0,0,14,72);
        if(r) {
            float fraction=f,rate=(float)s->saved_direction/58.0f;
            B(0x25b93ec,0,0,0,0,0,0);float a=rate*f,b=a*fraction;
            B(0x25bb350,(uint16_t)(int32_t)b,0,0,0,0,0);
        }
        return true;
    }
    if(p->phase==2) {
        FRAME(0,142);
        if(r) {
            bool emitting=kind<2;unsigned bone=(kind&1)?14:9,selector;
            float point[3];if(!dire_battle_bone(h,0x227afcc,bone,point))return dmcap_false(__FILE__,__func__,__LINE__);
            if(p->mode==2)selector=emitting?33:102;
            else if(emitting)selector=32;
            else {
                DireBattleCommand q={.api=0x2131218,.a={0x1220,s->area,0},
                    .local={point[0],point[1],point[2],0}};
                if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
                selector=q.result?40:101;
            }
            if(!dire_battle_joint_fx(h,selector,bone,0,1,1,0))return dmcap_false(__FILE__,__func__,__LINE__);
            if(emitting) {
                DireBattleCommand q={.api=0x21872e8,.a={p->mode==2?75:74,s->area,65535,0},
                    .local={point[0],point[1],point[2],0}};
                if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
        B(DM_DONE,0,0,0,0,0,0);if(r)return dire_battle_finish(s,p->mode==2,h);
    }
#undef FRAME
#undef B
    return true;
}
static inline bool dire_battle_discharge(DireBattleState *s,unsigned kind,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0,unused=0;float f=0;
#define B(api,a,b,c,d,x,y) do {if(!dire_battle_call(h,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define FRAME(mode,value) B(DM_FRAME,mode,0,0,0,value,0)
#define FX(n) do {if(!dire_battle_effect(h,n,0,&unused))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define JOINT(n) do {if(!dire_battle_joint_fx(h,n,4,0,0,0,0))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    B(0x25b5f68,0,0,0,0,0,0);
    if(r==58 || r==59) {
        B(DM_FRAME,3,0,0,0,r==58?40:120,r==58?210:240);
        if(r){B(0x25a2cbc,0,0,0,0,0,0);s->aim_enabled=1;}
    }
    if(p->phase==0) {
        p->phase++;B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);
        B(DM_PLAY,kind?59:58,60,0,1,0,0);return true;
    }
    if(p->phase==1) {
        if(kind==1) {
            B(0x25b9420,3,0,0,0,10,120);
            if(r) {
                float fraction=f;B(0x25b93ec,0,0,0,0,0,0);
                float a=0.1818181872367859f*f,b=a*fraction;
                B(0x25bb350,dire_battle_degrees(b),0,0,0,0,0);
            }
        }
        FRAME(0,kind?112:50);if(r)FX(p->mode==2?98:97);
        float base=kind?126:70;
        FRAME(0,base);if(r)JOINT(p->mode==2?117:17);
        FRAME(0,base+30);if(r)JOINT(p->mode==2?117:17);
        FRAME(0,kind?160:85);if(r)FX(kind?294:38);
        FRAME(0,kind?196:160);if(r)JOINT(p->mode==2?117:17);
        float fire=kind?240:210;
        FRAME(0,fire);
        if(r) {
            float a[3],b[3];unsigned angle;
            if(!dire_battle_bone(h,0x25a9460,3,a) || !dire_battle_bone(h,0x25a9460,4,b) ||
               !dire_battle_direction(h,a,b,&angle))return dmcap_false(__FILE__,__func__,__LINE__);
            unsigned yaw=(uint16_t)(angle-s->direction);FX(18);
            const float local[3]={0,-20,60};
            if(!dire_battle_projectile(h,0x2187bd0,69,0x2000,yaw,local))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        FRAME(0,fire+10);
        if(r) {p->flag_ee&=(uint8_t)~4;p->timer=900;JOINT(p->mode==2?531:275);p->phase++;}
        return true;
    }
    if(p->phase==2) {B(DM_DONE,0,0,0,0,0,0);if(r)return dire_battle_finish(s,p->mode==2,h);}
#undef JOINT
#undef FX
#undef FRAME
#undef B
    return true;
}
#endif
