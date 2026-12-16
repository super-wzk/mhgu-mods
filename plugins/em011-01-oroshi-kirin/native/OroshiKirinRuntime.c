/* CommonLarge, GU 1.4 ARM hard-float. The public Rust boundary carries integers
 * and pointers only, except the explicitly base-PCS trigonometry veneers. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint32_t U;
typedef uint8_t B;
typedef uint16_t H;
typedef struct {float x,y,z;} Vec;
U g_main_base;
#define MAIN g_main_base
#define GU(addr,ret,...) ((ret(*)(__VA_ARGS__))(uintptr_t)(MAIN+0x##addr))
#define u(a,k) (*(U *)((uintptr_t)(a)+(k)))
#define b(a,k) (*(B *)((uintptr_t)(a)+(k)))
#define f(a,k) (*(float *)((uintptr_t)(a)+(k)))
#define vec(a,k) (*(Vec *)((uintptr_t)(a)+(k)))
#define AI(a) u(a,0x1428)
#define phase(a) b(AI(a),417)
#define group(a) b(a,29664)
#define slot(a) b(a,29665)
#define call0(addr) GU(addr,U,U)(a)
#define call1(addr,x) GU(addr,U,U,U)(a,x)
#define call2(addr,x,y) GU(addr,U,U,U,U)(a,x,y)
#define call3(addr,x,y,z) GU(addr,U,U,U,U,U)(a,x,y,z)
__attribute__((pcs("aapcs"))) float oroshi_sinf(float),oroshi_cosf(float);
extern U ice_floor(U,Vec*),ice_effect(U,U,const Vec*,U),ice_submit(U,U,U,const Vec*,const Vec*);
extern int ice_contact(U,U);
extern void ice_stop(U),ice_cancel(U,U);

typedef struct {B count,short_life,linked; float delay[6]; Vec offset[6];} Shell11;
static const Shell11 fan[34]={
#include "Shell11.inc"
};
typedef struct {Vec origin; float age; H yaw; B kind,next; bool active;} Fan;
typedef struct {Vec origin; float remain,interval; H yaw; B kind,next,count;} Wave;
typedef struct {
    Vec pos,from,to; float age; U preview,main,hit,burst; H yaw; B sub;
    bool live,armed,finished,burst_finished;
} Pillar;
typedef struct {
    U actor,stamp,generation,frost,markers; int roster,turn,link;bool height_set;
    B g,s,area; bool initialized,changed_owner,charged,soft,broken,cancel;
    float rotation,cooldown,charge,glow,normal,horn,armor;
    Wave wave; Fan fans[16]; Pillar pillars[144];
} State;
static State states[8];
static U serial;
static State *find(U a){
    for(unsigned i=0;i<8;i++) if(states[i].actor==a)return states+i;
    return 0;
}
static void stop(U *id){U old=*id;*id=0;if(old)ice_stop(old);}
void oroshi_released(U unit){
    for(State *s=states;s<states+8;s++){
        if(!s->actor)continue;
        if(s->frost==unit)s->frost=0;
        for(Pillar *q=s->pillars;q<s->pillars+144;q++){
            if(q->preview==unit)q->preview=0;
            if(q->main==unit)q->main=0;
        }
    }
}
static void clear(State *s,bool current){
    stop(&s->frost);
    s->wave.count=0;
    memset(s->fans,0,sizeof s->fans);
    for(Pillar *q=s->pillars;q<s->pillars+144;q++)if(q->live){
        stop(&q->preview);stop(&q->main);
        if(current){ice_cancel(s->actor,q->hit);ice_cancel(s->actor,q->burst);}
        q->live=false;
    }
}
static U oroshi_psl(U a,U list,U header,U bit,U req);
void oroshi_create(U a,U stamp,int roster){
    // Same SDK-owned per-species dispatch as Molten. Never patch CommonLarge.
    U *table=*(U**)a,*parent=(U*)(MAIN+0x1734d44);
    if(table&&table!=parent&&table[5]!=parent[5]&&table[75]==parent[75])
        __atomic_store_n(table+75,(U)oroshi_psl,__ATOMIC_RELEASE);
    State *s=find(a);
    if(!s&&roster>=0)for(int i=0;i<8;i++)if(states[i].actor&&states[i].roster==roster)s=states+i;
    if(!s){
        s=states;
        for(int i=1;i<8;i++)if(states[i].generation<s->generation)s=states+i;
    }
    // Retired owner pointers are never dereferenced. SDK world::retire owns contacts.
    if(s->actor)clear(s,false);
    memset(s,0,sizeof *s);
    s->actor=a;s->roster=roster;s->stamp=stamp;s->generation=++serial;
    s->charge=4800;s->glow=80;s->g=s->s=255;
}
static void area_flag(U a){
    U *fl=&u(AI(a),424);
    U map=((U(*)(U))u(u(a,0),156))(a);
    *fl=(*fl&~0x10000000u)|((map==1&&b(a,4180)==10)?0x10000000u:0);
}
void oroshi_area(U a){
    State *s=find(a); if(!s)return;
    clear(s,true);s->area=b(a,4180);area_flag(a);
}
static bool horn_broken(U a){
    U parts=u(a,30192);if(!parts||!u(parts,100))return false;
    U rank=GU(3a8d68,U,U)(u(MAIN,0x188ad90));
    return call1(9d428,0)>=b(u(parts,100),rank<=4?1:2);
}
void oroshi_horn(U a){
    State *s=find(a);if(!s)return;
    s->broken=horn_broken(a);
    call1(72d34,0);call1(72d34,s->broken?4:1);
}
// 84450 reads GU's two per-actor script variables. Populate both before
// action completion can return to EMC, including same-action requests.
// They are initialized by 8272C and unused by the original 141 scripts.
static void publish_conditions(const State *s){
    U a=s->actor;
    b(a,0x7305)=s->cooldown<=0;    // D71044 selector 2
    b(a,0x7306)=call0(95c8c)!=0;   // D71044 selector 3
}
void oroshi_spawn(U a){
    State *s=find(a);if(!s||s->initialized||!AI(a))return;
    s->initialized=true;s->area=b(a,4180);
    call1(9d104,500);call3(71454,3,2,-1);
    area_flag(a);b(a,47058)=0;
    oroshi_horn(a);
    publish_conditions(s);
}
static bool timer(U a,float *v){return GU(72128,U,U,float*,float)(a,v,1.f)==1;}
static H aim(U a){
    U t=AI(a);
    return (H)(int)(GU(13efd70,float,float,float)(f(t,464)-f(t,64),f(t,472)-f(t,72))*10430.37835f+.5f);
}
static Vec rotate(Vec center,Vec d,H yaw){
    float rad=yaw*(6.28318530718f/65536.f);
    float sn=oroshi_sinf(rad),cs=oroshi_cosf(rad);
    return (Vec){center.x+d.x*cs+d.z*sn,center.y+d.y,center.z+d.z*cs-d.x*sn};
}
static void post(U a,U id){
    _Alignas(16) B request[320]={0};
    GU(40b10,U,B*)(request);
    GU(6ff74,U,U,U,U,B*)(a,2,id,request);
    GU(40b50,U,B*)(request);
}
static void frost(State *s){
    U a=s->actor;stop(&s->frost);
    s->frost=ice_effect(a,3223,&vec(AI(a),64),0);
}
/* 7EDF2C passes its +200 origin and rotation to BOTH Shell3[6C] and
 * em035_006. GU sh004's additional 650 belongs to a different shell. */
static void pillar(State *s,Vec pos,H yaw,B sub){
    if(!ice_floor(s->actor,&pos))return;
    for(Pillar *q=s->pillars;q<s->pillars+144;q++)if(!q->live){
        *q=(Pillar){.live=true,.pos=pos,.from=pos,.to=pos,.yaw=yaw,.sub=sub,.armed=sub>=3};
        if(sub==4){
            q->from=rotate(pos,(Vec){0,0,210},yaw);
            q->to=rotate(pos,(Vec){0,0,1000},yaw);
        }
        if(sub<3)q->preview=ice_effect(s->actor,sub==2?3230:3204,&q->pos,yaw);
        else q->main=ice_effect(s->actor,sub==4?3208:3203,&q->pos,yaw);
        return;
    }
}
static void attack(U a,Pillar *q,U *id,B row,float age,bool *done){
    static const B delay[]={20,20,20,4,0,38,28},length[]={8,8,8,34,50,6,99};
    if(*done||age<delay[row])return;
    // C84F6C renews the G contact duration every update until retirement.
    if(row!=6&&age>=delay[row]+length[row]){
        ice_cancel(a,*id);*id=0;*done=true;
    }else *id=ice_submit(a,*id,row,&q->from,&q->to);
}
static void pillars(State *s,float dt,bool local){
    static const float start[]={46,36,46,0,0},life[]={360,60,106,44,80};
    U a=s->actor;
    for(Pillar *q=s->pillars;q<s->pillars+144;q++)if(q->live){
        B sub=q->sub;
        q->age+=dt;
        if(!local){ice_cancel(a,q->hit);ice_cancel(a,q->burst);q->hit=q->burst=0;}
        int contact=-1;
        if(sub==3){
            if(q->hit)contact=ice_contact(a,q->hit);
            if((contact<0||contact==255)&&q->burst)contact=ice_contact(a,q->burst);
        }
        if(q->age>=life[sub]||(sub<3&&s->cancel)||(contact>=0&&contact!=255)){
            stop(&q->preview);stop(&q->main);
            ice_cancel(a,q->hit);ice_cancel(a,q->burst);
            q->hit=q->burst=0;q->live=false;
            if(sub!=4)ice_effect(a,3209,&q->pos,q->yaw);
            continue;
        }
        if(!q->armed&&q->age>=start[sub]){
            q->armed=true;stop(&q->preview);
            q->main=ice_effect(a,3203,&q->pos,q->yaw);
        }
        if(q->armed&&local){
            float elapsed=q->age-start[sub];
            attack(a,q,&q->hit,sub,elapsed,&q->finished);
            // C84F0C installs row 2 only after the initial attack expires.
            // Its own delay starts at that transition, not at preview onset.
            if(sub<3&&q->finished)
                attack(a,q,&q->burst,6,elapsed-(20+8),&q->burst_finished);
            if(sub==3)attack(a,q,&q->burst,5,elapsed,&q->burst_finished);
        }
    }
}
static void start_fan(State *s,B kind){
    U t=AI(s->actor);
    for(Fan *r=s->fans;r<s->fans+16;r++)if(!r->active){
        *r=(Fan){.active=true,.kind=kind,.origin=vec(t,64),.yaw=u(t,84)};return;
    }
}
static void advance_fans(State *s,float dt){
    U a=s->actor,t=AI(a);
    for(Fan *r=s->fans;r<s->fans+16;r++)if(r->active){
        const Shell11 *set=fan+r->kind;
        r->age+=dt;
        while(r->next<set->count&&r->age>set->delay[r->next]){
            Vec pos=rotate(r->origin,set->offset[r->next++],r->yaw);
            bool track=(r->kind>=16&&r->kind<=19)||r->kind==24||r->kind==25;
            if(track)r->origin=vec(t,64);
            if(r->kind==12||r->kind==13||r->kind==30||r->kind==31)pos=vec(t,464);
            pillar(s,pos,r->yaw,(track?2:0)+!set->short_life);
        }
        if(r->next==set->count)r->active=false;
    }
}
static void begin_wave(State *s,B kind){
    U a=s->actor,t=AI(a);
    float initial=f(MAIN,0x16a34e4+kind*12);
    s->wave=(Wave){.origin=vec(t,64),.kind=kind,.count=kind==6||kind>=12?1:3,
        .interval=initial,.remain=initial,.yaw=kind==0||kind==1||kind==9?u(t,84):aim(a)};
}
static void advance_wave(State *s){
    Wave *w=&s->wave;U a=s->actor;
    if(!w->count)return;
    timer(a,&w->remain);if(w->remain>0)return;
    B k=w->kind; Vec pos=w->origin;
    if(k==10||k==11)pos=vec(a,64);
    else{
        if(k!=0&&k!=1&&k!=9)pos=vec(AI(a),464);
        U table=u(MAIN,0x17a6d10+k*4);
        if(table&&k!=6&&k<12)pos=rotate(pos,vec(table,12*w->next),w->yaw);
    }
    pillar(s,pos,w->yaw,k>=12?2:0);
    if(++w->next>=w->count){w->count=0;return;}
    if(w->next<=2)w->interval=f(MAIN,0x16a34e4+k*12+w->next*4);
    w->remain=w->interval;
}

static bool ended(U a){return call0(b0a84)==1;}
static bool crossed(U a,float frame){return GU(b0a30,U,U,float)(a,frame)==1;}
static bool marker(State *s,U bit,float frame){
    if((s->markers&bit)||!crossed(s->actor,frame))return false;
    s->markers|=bit;return true;
}
static bool window(U a,U kind,float from,float to,float *weight){
    return GU(b0a24,U,U,U,float*,float,float)(a,kind,weight,from,to)==1;
}
static void turn(U a,int angle,float from,float to){
    GU(76e8c,U,U,int,float,float)(a,angle,from,to);
}
static void clip(U a,U motion,float blend,float start){
    GU(aff40,U,U,U,float,float)(a,motion,blend,start);
    // D76B90's additions to CommonLarge's motion setup.
    if(motion==516&&!(group(a)==7&&slot(a)==2))u(a,5108)|=0x7000000;
    if(motion==1031){
        if(group(a)==1&&slot(a)==6)u(a,5108)|=0x3c0000;
        if(group(a)==7)u(a,5108)|=0x238000;
    }
}
static void sequence(U a,U table,U flags,U angle){
    GU(7a314,U,U,U,U,U,U)(a,MAIN+table,0,flags,angle);
}
static bool advance(U a,U table){return call1(7a338,MAIN+table)==1;}
static void begin(U a){phase(a)=1;call1(bc8b0,0);}
static bool follow(U a,U g,U k){
    if(b(a,29728))call2(76984,g,k);
    // A rejected continuation still needs to yield to EMC.
    return group(a)!=g||slot(a)!=k;
}
static bool ordinary(State *s,U g,U k){
    U a=s->actor;
    if(g==1&&k==6){call0(7fcbc);call0(c0410);}
    if(!phase(a)){
        begin(a);
        if(!g){GU(affac,U,U,U,float,float)(a,k?1032:1,10,0);return false;}
        if(g==13){clip(a,1032,0,96);call0(53a984);return false;}
        static const H clips[]={2,3,4,6,5,1032,1031,1031,1037,1036,3,3};
        static const B blends[]={2,2,4,2,2,8,4,4,4,4,2,2};
        if(k==6)b(AI(a),418)=0;
        clip(a,clips[k],blends[k],0);
        if(k==6)post(a,3220);
        if(k==8)GU(aa418,U,U,U,U,U,float)(a,3,255,0,0);
        if(k==9){
            call3(7dc2c,0,8,8);call3(7dc2c,1,9,16);GU(aa418,U,U,U,U,U,float)(a,2,255,0,0);
        }
        if(k>=10)start_fan(s,k+2);
        return false;
    }
    if(g==1&&k==6&&marker(s,1,60))post(a,3221);
    if(g==1&&k==9){
        turn(a,-16384,130,140);turn(a,-16384,170,180);turn(a,-5461,350,460);
    }
    if(!ended(a))return false;
    if(g==1&&k==5&&phase(a)==1){phase(a)=2;return false;}
    return true;
}
static bool leap(U a){
    U t=AI(a);call0(7fcbc);call0(c0410);
    b(t,0x52a)=b(t,0x918)=b(t,0x990)=1;
    switch(phase(a)){
    case 0:begin(a);clip(a,1044,4,0);break;
    case 1:
        if(ended(a)){
            phase(a)=2;GU(bca40,U,U,float)(a,0);clip(a,1045,0,0);call0(7bdd4);
            float x=f(t,64)-f(t,464),y=f(t,68)-f(t,468),z=f(t,72)-f(t,472);
            f(t,24)=GU(13efddc,float,float)(x*x+y*y+z*z)/200.f;
            f(t,36)=(GU(49794,float,U)(b(a,4180))-1000.f)*-2.f/10000.f;
            f(t,20)=-100.f*f(t,36);
        }break;
    case 2:
        if(f(t,20)>0)b(t,0x5bd)=1;
        call2(7a8dc,t+80,1);
        if(GU(bf5e8,U,U,float)(a,89)==1){
            phase(a)=3;call1(bc8b0,0);clip(a,1046,0,0);
        }break;
    case 3:return ended(a);
    }
    return false;
}
/* D72410 produces these requests only for valid native links. */
static bool route(State *s,U source){
    U a=s->actor,t=AI(a);
    if(!b(a,29728))return false;
    int link=GU(a6d04,int,U,U,U,U,U)(a,0,1024,8192,4);
    U next;
    if(link==-1){
        link=GU(a6d04,int,U,U,U,U,U)(a,0,65536,8192,4);
        if(link==-1||GU(a77b0,float,U,int,float)(a,link,1.3f)>f(t,68))return false;
        next=19;
    }else{
        float diff=GU(a77b0,float,U,int,float)(a,link,1.3f)-f(t,68);
        if(call3(a6cd8,0,0x8000000,4)!=(U)-1||diff>1200)return false;
        next=diff<=700?17:18;
    }
    s->link=link;
    if(follow(a,2,next))return false;
    call2(82d8c,source,0);return true;
}
static bool crossing(State *s,U k){
    U a=s->actor,t=AI(a);
    if(k==19){
        if(!phase(a)){
            phase(a)=1;
            GU(7bd40,U,U,U,U,U,float)(a,MAIN+0x212b748,23,(H)(s->link+32768),50.f*GU(be5d4,float,U)(a));
            return false;
        }
        if(phase(a)==1){
            if(ended(a)){call3(7dc2c,0,3,3);phase(a)=2;}
            call1(7bd44,MAIN+0x212b748);return false;
        }
        if(call1(b0a0c,1049)&&crossed(a,12))call1(7e048,0);
        return call1(7bd44,MAIN+0x212b748)==1;
    }
    call0(7fcbc);call0(c0410);
    U table=MAIN+(k==17?0x212bc80:0x212bc30);
    if(!phase(a)){
        begin(a);
        if(k==17)call1(7a398,table);else call1(7a3c8,table);
        memset((void*)(t+48),0,16);
        f(t,52)=GU(a77b0,float,U,int,float)(a,s->link,1.3f);
        b(t,418)=0;s->height_set=false;return false;
    }
    U motion=call0(b0a00);
    if(!b(t,418)&&motion==(k==17?1045:1051)){b(t,418)=1;call3(7dc2c,0,3,3);}
    if(b(t,418)==1&&motion==(k==17?1046:1052)&&crossed(a,k==17?12:28)){
        b(t,418)=2;call1(7e048,0);
    }
    if(!b(t,419))turn(a,(int16_t)(s->link+32768-u(t,84)),0,10);
    if(k==17)return GU(7a3f8,U,U,U,float)(a,table,f(t,52))==1;
    bool done=GU(7b1d4,U,U,U,float,float)(a,table,f(t,52),0)==1;
    if(b(t,419)==2&&!s->height_set){
        float h=f(call0(712a4),16);
        f(t,2308)=h+GU(a756c,float,U)(a)+30;s->height_set=true;
    }
    return done;
}
static bool movement(State *s,U k){
    U a=s->actor,t=AI(a);
    if(k==40)return leap(a);
    if(k>=17&&k<=19)return crossing(s,k);
    if(k==43)call0(7fcbc);
    if(phase(a)==2)return ended(a);
    if(k==9||k==43){
        if(!phase(a)){begin(a);sequence(a,0x16a33a4,1,0);return false;}
        b(a,30024)=1;
        return advance(a,0x16a33a4);
    }
    if(k==5){if(!phase(a)){begin(a);clip(a,16,4,0);return false;}return ended(a);}
    if(k==3||k==4||k==6||k==7||(k>=32&&k<=39)){
        U side=k>=32?k%4:k-(k>=6?4:3);
        if(!phase(a)){
            begin(a);call0(7bdd4);
            f(t,16)=k>=32?10.8f:6.4800005f;f(t,24)=k>=32?16:9.6f;
            float scale=GU(be5d4,float,U)(a),speed=GU(b09bc,float,U)(a);
            for(int i=16;i<28;i+=4)f(t,i)=f(t,i)*scale*speed;
            u(t,28)=0;clip(a,11+(side&1),4,0);
            if(side&1)f(t,16)=-f(t,16);
            return false;
        }
        if(window(a,3,14,32,0))call2(7cab8,t+80,1);
        if(!ended(a))return false;
        if(side<2)return true;
        phase(a)=2;clip(a,13,2,26);return false;
    }
    bool straight=k==0||k==20||k==23||k==44;
    bool run=k>=11&&k<=14;
    bool traverse=k==41||k==42||group(a)==12;
    bool fast=k==2||k==22||k==25||(k>=26&&(k&1))||traverse;
    if(!phase(a)){
        begin(a);
        float distance=traverse||k==44?0:k==0||k==26||k==27?100:k==1||k==2?300:
            k==20||k==28||k==29?-500:k==21||k==22?-1000:500;
        clip(a,straight?8:run?1026:fast?1025:10,4,0);
        if(!straight&&!run&&fast)call2(7df94,0,4);
        GU(78b88,U,U,U,U,float)(a,0,0,distance);
        if(run){if(k>=13)GU(b0870,U,U,float)(a,1.15f);call2(7df94,0,5);}
        return false;
    }
    if(run)b(a,30024)=1;
    if((traverse||(k>=26&&k<=31))&&route(s,traverse?1101:1100))return false;
    if(call2(78c34,0,k>=26&&k<=31?256:32)!=1)return false;
    if(straight||traverse)return true;
    phase(a)=2;clip(a,run?1029:13,4,0);return false;
}
static bool chain(State *s,U variant){
    U a=s->actor,t=AI(a);
    if(b(t,23755))--b(t,23755);
    if(!b(t,23755)||!b(a,29728))return false;
    Vec old=vec(t,464);
    call2(c46c8,0,0);
    H diff=aim(a)-u(t,84);
    bool left=call1(c7ef8,0)!=0,ok=call2(af628,1,0)!=0;
    vec(t,464)=old;u(t,476)=0;
    if(!ok)return false;
    int angle=(int16_t)diff;if(angle<0)angle=-angle;
    U next=variant==2?(left?76:77):variant==1?(left?50:54):
        angle<=0x1555?56:angle>=0x6aab?79:left?51:55;
    return !follow(a,7,next);
}
static bool rush(State *s,U k){
    U a=s->actor,t=AI(a);call0(b0978);
    bool finisher=k==52||k==56,reverse=k>=78;
    bool right=k<64?k>=53:k<70?k>=67:k<76?k>=73:k==77;
    U type=k<64?(k-49)%4:k>=76?3:(k-64)%3;
    U table=k==79?0x16a34a4:0x16a33e4;
    if(!phase(a)){
        begin(a);b(t,418)=0;
        if(finisher){clip(a,514,k==56?10:4,k==56?10:0);call2(7df94,0,1);}
        else if(reverse){
            sequence(a,table,65,0x8000);call2(7df94,0,6);call2(7df94,1,7);
            call0(7b5d4);
            float v=GU(b09bc,float,U)(a);f(t,24)=v*(-8.333333f)*GU(be5d4,float,U)(a);
        }else{
            H angle=aim(a)-u(t,84);
            clip(a,right?1055:1054,type?f(MAIN,0x16a359c+(type-1)*4):4,type?4:0);
            s->turn=right?((U)angle-0x3000>0xb001?-8192:angle<32768?-32768:(int)angle-65536):
                ((U)angle-0x2000>0xb001?8192:angle>=32768?32768:angle);
            call2(7df94,0,10);
        }
        return false;
    }
    if(phase(a)==2)return ended(a);
    float weight;
    if(finisher){
        f(a,5032)=.85f;
        if(window(a,9,24,34,&weight))call2(76cc4,(H)(int)(GU(b09bc,float,U)(a)*1.5f*weight*182.04445f+.5f),0);
    }else if(reverse){
        if(window(a,9,130,124,&weight)){
            float speed=f(t,24);f(t,24)*=weight;call2(7cab8,t+80,1);f(t,24)=speed;
        }
        advance(a,table);
    }else{
        turn(a,s->turn,20,50);
        if(k>=64&&k<76&&marker(s,1,62))start_fan(s,k>=70?32:33);
    }
    if(!b(t,418)&&window(a,1,reverse?198:finisher?40:86,0,0)){
        if(chain(s,reverse?2:finisher?1:0))return false;
        b(t,418)=1;
    }
    if(!ended(a))return false;
    if(!finisher)return true;
    phase(a)=2;clip(a,13,2,26);return false;
}

static bool eruption(State *s,U k){
    U a=s->actor,t=AI(a);
    U variant=k==62?5:k>=41&&k<=44?k-40:0;
    bool second=phase(a)==2||k==63;
    if(!phase(a)){
        begin(a);
        if(k==27)clip(a,1033,4,0);
        else if(k==63){sequence(a,0x16a3464,65,0);frost(s);}
        else sequence(a,0x16a3424,65,variant==1?0xfc73:variant==3?0x38e:0);
        return false;
    }
    if(k==27){
        if(marker(s,1,115))pillar(s,vec(t,64),u(t,84),4);
        return ended(a)&&follow(a,1,1);
    }
    if(second){
        if(k==63)advance(a,0x16a3464);
        else{
            int angle=(int)u(MAIN,0x159793c+(variant-1)*4);
            turn(a,variant>2?-angle:angle,70,90);
        }
    }else if(marker(s,1,30))frost(s);
    if(marker(s,2,143)){
        Vec point=rotate(vec(t,64),(Vec){0,0,200},u(t,84));
        pillar(s,point,u(t,84),4);
    }
    if(second&&marker(s,4,150))stop(&s->frost);
    if(!second){
        bool complete=advance(a,0x16a3424);
        if(!variant)return complete&&follow(a,1,1);
        if(!marker(s,8,170))return false;
        if(variant==5)return follow(a,7,63);
        phase(a)=2;s->markers=0;clip(a,1033,14,70);frost(s);
        return false;
    }
    return ended(a)&&follow(a,1,1);
}
static bool combat(State *s,U k){
    U a=s->actor;
    if((k>=49&&k<=56)||k>=64)return rush(s,k);
    if(k==27||k==29||(k>=41&&k<=44)||k==62||k==63)return eruption(s,k);
    if(k<=2){
        if(!phase(a)){begin(a);clip(a,k+513,4,0);if(k==1)call2(7df94,0,1);return false;}
        if(!ended(a))return false;
        if(phase(a)==2)return true;
        phase(a)=2;clip(a,k==1?13:516,2,k==1?26:8);
        if(k==2)call2(7df94,0,2);
        return false;
    }
    if(k==19){
        if(!phase(a)){
            begin(a);sequence(a,0x16a33e4,65,0x8000);
            call2(7df94,0,6);call2(7df94,1,7);return false;
        }
        return advance(a,0x16a33e4);
    }
    if(k==15||k==16||k==36){
        if(!phase(a)){begin(a);clip(a,1027,4,0);return false;}
        return ended(a)&&follow(a,7,k==36?37:k==15?25:24);
    }
    if(k==24||k==25||k==37||k==58||k==59){
        if(!phase(a)){begin(a);clip(a,1028,4,0);return false;}
        if(marker(s,1,62)){
            if(k==37)begin_wave(s,6);
            else start_fan(s,k>=58?k-28:k-12);
        }
        return ended(a);
    }
    if(k>=30&&k<=40||k==60||k==61){
        static const B kinds[]={0,1,2,3,4,5,0,0,7,8,9};
        U pattern=k>=60?k-48:kinds[k-30];
        bool self=k==30||k==31||k==40;
        if(!phase(a)){begin(a);clip(a,self?1028:516,4,0);return false;}
        if(marker(s,1,self?80:20))begin_wave(s,pattern);
        return ended(a);
    }
    if(k==5||k==7||k==11||k==13||(k>=45&&k<=48)){
        bool combo=k>=45,right=combo?k>=47:k>=11,back=combo?!(k&1):k==7||k==13;
        if(!phase(a)){begin(a);clip(a,1031,4,0);return false;}
        if(marker(s,1,72))start_fan(s,b(MAIN,0x162a7a0+4*right+2*back+combo));
        return ended(a)&&follow(a,1,combo?10+right:1);
    }
    if(!phase(a)){begin(a);clip(a,516,4,0);return false;}
    if(k==57)return ended(a);
    if(k==3||k==9){
        if(marker(s,1,22))start_fan(s,k==3?0:6);
        return ended(a);
    }
    if(marker(s,1,10)){
        U n=k<=18?k-3:k;
        start_fan(s,n);
    }
    return ended(a)&&follow(a,1,1);
}
static void reaction(U a,U k){
    // GU A134C consumes motion tables, not species method addresses.
    static const H tables[211]={
        [8]=0x7210,[29]=0x7040,[30]=0x7050,[31]=0x7060,[32]=0x71d0,
        [37]=0x7190,[42]=0x7070,[43]=0x7070,[68]=0x70d0,[69]=0x70d0,
        [148]=0x7260,[150]=0x7210,[155]=0x70a0,[161]=0x70e8,[166]=0x70e8,
        [167]=0x73b0,[169]=0x7080,[171]=0x7090,[173]=0x7090,[175]=0x72b0,
        [180]=0x7300,[181]=0x7210,[187]=0x7130,[188]=0x70b0,[189]=0x7100,
        [190]=0x7118,[197]=0x7080,[210]=0x7350
    };
    U table=k<211?tables[k]:0;
    if(k==7)table=call0(9e994)==2?0x7260:call0(9e97c)==2?0x7030:0x7020;
    if(table)call2(a134c,MAIN+0x17a0000+table,k==8||k==37||k==150||k==181);
    else call0(76144);
}
U oroshi_accepts(U g,U k){
    switch(g){
    case 0:return k<2;
    case 1:return k<12;
    case 2:return k<=7||k==9||(k>=11&&k<=14)||(k>=17&&k<=44);
    case 7:return k&&k<=79&&k!=26&&k!=28;
    case 10:case 11:case 17:return 1;
    case 12:case 13:return !k;
    default:return 0;
    }
}
static bool execute(State *s,U g,U k){
    U a=s->actor;
    if(!oroshi_accepts(g,k)){
        if(g==0||g==1||g==2||g==7||g==12||g==13)call0(ca10c);
        else call0(ca118);
        return false;
    }
    switch(g){
    case 0:case 1:case 13:return ordinary(s,g,k);
    case 2:case 12:return movement(s,g==12?41:k);
    case 7:return combat(s,k);
    case 10:reaction(a,k);break;
    case 11:
        if(k<=1)call2(a134c,MAIN+(k?0x17a7160:0x17a70c0),k);
        else call0(76150);
        break;
    case 17:call0(af598);break;
    }
    return false;
}
static void transition(State *s,U g,U k){
    U a=s->actor,t=AI(a);
    stop(&s->frost);s->markers=0;s->g=g;s->s=k;
    b(t,586)=1;
    if(s->cooldown<=0)s->cancel=false;
    if(g==1&&k==6){call1(9d104,500);s->charged=true;s->glow=600;}
    if(g==10&&k==175){
        call1(9d104,-1);
        if(s->charged){s->charged=false;s->charge=4800;call0(bd128);}
    }
    if(g==7){
        if(k==29||(k>=41&&k<=44)||k==62){s->cancel=true;s->wave.count=0;}
        if(k>=30&&k<=40)s->cooldown=600;
        if(k==60){
            U target=0;
            if(b(t,564)!=255){
                if(b(t,560)==2)target=call3(c2f88,b(t,562),b(t,564),2);
                if(b(t,560)==1)target=call2(c2eb4,b(t,562),b(t,564));
            }
            if(target){vec(t,480)=rotate(vec(t,464),(Vec){0,0,300},u(target,4076));u(t,492)=0;}
        }
    }
}
/* GU 53B7E0 -> slot 75 -> 70028 -> slot 78. 31D1D4 needs the original
 * return value to bind the PSL stop bit. Never create an untracked copy. */
static bool terrain_dust(H id){
    switch(id){
#include "Dust.inc"
        return true;
        default:return false;
    }
}
static U oroshi_psl(U a,U list,U header,U bit,U req){
    U t=AI(a);
    if(req&&t&&list==1&&header&&bit<32&&u(header,0x44+bit*4)==4&&
       terrain_dust(*(H*)(header+4+bit*2))){
        U mgr=u(MAIN,0x21270e0);
        _Alignas(16) float start[4]={f(t,64),f(t,0x5b4)+100,f(t,72),0};
        _Alignas(16) float end[4]={start[0],start[1]-400,start[2],0};
        _Alignas(16) B hit[16]={0},out[256]={0};
        if(mgr)GU(183ad0,U,U,float*,float*,U,B*,B*,U)(mgr,start,end,b(a,4180),hit,out,64);
        u(req,20)|=0x80000;
        u(req,108)=*hit?GU(41e80,U,B*)(out):3;
    }
    return GU(70028,U,U,U,U,U,U)(a,list,header,bit,req);
}
/* D71578. Preserve the live translation of the two mapped model joints. */
static void update_joints(State *s,float dt){
    U a=s->actor;
    if(!u(a,1172)||!u(a,1176))return;
    s->rotation+=.5f*dt;
    if(s->rotation>=15)s->rotation=GU(13f0094,float,float,float)(s->rotation,15);
    for(U j=200;j<=201;j++){
        if(b(u(a,1176),j)==255)continue;
        _Alignas(16) float old[16],pose[16]={0};
        ((void(*)(float*,U,U))u(u(a,0),216))(old,a,j);
        float tick=s->rotation+(j==200?5.f:0.f);
        if(tick>=15.f)tick-=15.f;
        H yaw=(H)(int)(tick/15.f*(-360.f)*182.04445f+.5f);
        float angle=yaw*(6.28318530718f/65536.f);
        pose[0]=pose[15]=1;pose[5]=pose[10]=oroshi_cosf(angle);
        pose[6]=oroshi_sinf(angle);pose[9]=-pose[6];
        memcpy(pose+12,old+12,12);
        GU(72438,void,U,U,float*)(a,j,pose);
    }
}
static void body_update(State *s,U g,U k){
    U a=s->actor,t=AI(a);
    if(b(t,704)==1&&b(t,564)!=255&&s->charge>0)timer(a,&s->charge);
    if(s->charged&&timer(a,&s->glow))s->glow=80;
    if(s->cooldown>0)timer(a,&s->cooldown);
    if(g==10)b(t,23860)=2;
    if(s->charged==s->soft){
        for(U i=0;i<7;i++){
            if(s->charged)call1(bab88,i);
            else call2(babb8,i,i);
        }
        s->soft=!s->charged;
    }
    s->charged=call0(8172c)!=0;
    U motion=call0(b0a00);
    if(motion==1038)turn(a,0x8000,30,80);
    if(!s->charged||(g==1&&k==6)){s->horn=s->armor=0;}
    bool hidden=(motion>=772&&motion<=776&&motion!=774)||motion==1030;
    if(hidden)s->normal=40;
    if(!((U(*)(U))u(u(a,0),1012))(a)){
        if(s->charged&&!(g==1&&k==6)){
            if(!s->broken&&timer(a,&s->horn)){s->horn=32;post(a,3221);}
            if((motion!=1031||!window(a,2,60,0,0))&&timer(a,&s->armor)){s->armor=45;post(a,3222);}
        }
        if(!s->charged&&!hidden&&timer(a,&s->normal)){s->normal=40;post(a,3222);}
    }
    if(motion==1033&&crossed(a,150))call3(c24d8,-1,1,0);
    if((motion==772&&crossed(a,4))||(motion==1052&&crossed(a,34))||((motion==1046||motion==1049)&&crossed(a,6)))
        call3(c24d8,-1,8,0);
}
U oroshi_tick(U a,U stamp,int roster,U local,U alive){
    State *s=find(a);
    if(!s||!AI(a))return 0;
    if(s->stamp!=stamp&&roster>=0&&s->roster>=0){
        oroshi_create(a,stamp,roster);s=find(a);
    }
    if(roster>=0){s->roster=roster;s->stamp=stamp;}
    oroshi_spawn(a);
    if(b(a,4180)!=s->area)oroshi_area(a);
    U g=group(a),k=slot(a);float dt=f(a,28);
    if(!alive||g==11)clear(s,true);
    if(!local){
        if(s->changed_owner)clear(s,true);
        s->changed_owner=false;
        return 0;
    }
    s->changed_owner=true;
    if(dt<=0)return 0;
    if(s->g!=g||s->s!=k||!phase(a))transition(s,g,k);
    if(alive&&g!=11){
        body_update(s,g,k);publish_conditions(s);
        update_joints(s,dt);pillars(s,dt,local);advance_fans(s,dt);
    }
    bool done=phase(a)!=255&&execute(s,g,k);
    if(alive&&g!=11)advance_wave(s);
    if(done||g!=group(a)||k!=slot(a))stop(&s->frost);
    return done;
}
