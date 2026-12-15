/* Private 090c controller. Runs on the GU quest thread. Native DTI, motion,
 * damage, staggers, death, foot contacts and moving back stay on Lao. */
#include "stage-m2/gu_hunter_input.h"
#define AG(t,r) ((t)(main_base+(r)))
#define AB(p,o) FIELD(u8,p,o)
#define AW(p,o) FIELD(u32,p,o)
#define AF(p,o) FIELD(float,p,o)
typedef unsigned (*AshCall)(unsigned);
typedef void (*AshTwo)(unsigned,unsigned);
typedef void (*AshThree)(unsigned,unsigned,unsigned);
typedef void (*AshCheck)(unsigned,u8 *,u8 *);
typedef struct {float x,z;unsigned yaw,op;} AshNode;
enum {GO,BRIDGE,CRASH,EXIT,FORT,PLATFORM,RETURN};
static const float ash_ground[]={0,-266.827f,10,-40,-60,-2.609f};
/* placement.csv, transitions.csv. Yaw is atan2(dx,dz) in GU binary units. */
static const AshNode ash_in[]={
 {5370,-14300,64006,0},{11370,8600,44032,0},
 {14500,6300,49152,0},{-200,14700,32768,0}};
static const AshNode ash_road[][5]={
 {{-2000,-4000,19210,GO},{4200,100,10290,GO},{3300,7700,64307,EXIT}},
 {{5070,-230,65314,GO},{-1788,2270,52798,BRIDGE},{-5275,2445,49675,GO},{-15350,3070,49798,EXIT}},
 {{-5524,-2166,43234,CRASH},{-11000,-5800,43041,EXIT}},
 {{200,5160,48322,GO},{-1922,-2020,35765,BRIDGE},{-1874,-5520,32625,GO},{-1600,-20600,32579,EXIT}},
 {{-100,4100,32670,GO},{-282.8999f,3458.7002f,35666,FORT},
  {-282.8999f,2400,32768,PLATFORM},{-282.8999f,3458.7002f,32768,RETURN}}};
enum {MARCH,SWEEP,BUMP,BREAK1,BREAK2,ROLL,SLAM,REST,HIGH};
typedef struct {u32 type,clip,cond; float frame,end,value,aux,angle,last;} AshEvent;
static struct {
    unsigned area,leg,phase,expected,commit,fired,hero;
    int last_hp;
    float anger,remaining,ramp,rate,stride,applied;
    AshEvent event[38];AshEvent *channels[2];
} ash;
static int ash_repel(void *q) {
    if(FIELD(u16,q,0x1774)==0)return 0;
    unsigned list=AW(main_base,0x1851fe0);
    unsigned actor=list?AG(unsigned(*)(unsigned,unsigned),0x5d108)(list,0x090c):0;
    unsigned s=actor?AW(actor,5160):0;
    if(!s)return 0;
    int hp=FIELD(int,s,0x370),max=FIELD(int,s,0x374);
    return hp>0 && max>0 && hp<=max/2;
}
static const AshNode *ash_node(void){return &ash_road[ash.area-1][ash.leg];}
static void ash_target(unsigned a);
static void ash_choose(unsigned a);
static void ash_request(unsigned,unsigned,unsigned,unsigned,unsigned);
extern void ash_env_end(unsigned);
extern void ash_env_tick(unsigned,unsigned,unsigned);
#include "ashen_intro.c"
static void ash_target(unsigned a) {
    unsigned s=AW(a,5160);const AshNode *p=ash_node();
    if(ash_film.stage==ASH_WALK && ash_film.owner==a) {
        AF(s,464)=-940;AF(s,468)=ash_ground[1];AF(s,472)=-3750;AW(s,476)=0;return;
    }
    AF(s,464)=p->x;AF(s,468)=ash_ground[ash.area];AF(s,472)=p->z;AW(s,476)=0;
}
static void ash_validate(unsigned a,u8 *group,u8 *slot) {
    if(*group==2 && *slot<=1 && ash.area)ash_target(a);
    AG(AshCheck,0xd79b8c)(a,group,slot);
}
static int ash_active(unsigned a) {
    unsigned q=AW(main_base,0x188ad90);
    return q && AW(q,0xe0)==ASH_QUEST_ID && AB(a,4180)>=1 && AB(a,4180)<=5 && AB(a,29728);
}
/* BBG1 reads these on the GU game thread. Leave candidate selection and
 * playback to sSoundControl, including fade-out on leaving the encounter. */
unsigned ash_bgm_phase(void) {
    if(!ash_film.owner)return 0;
    if(ash.area==5)return ash.hero?3:2;
    return 1;
}
/* GU D7B314 checks attack +58 for 32, then requires m26 area 2.
 * Keep the native notification and its return value; only the old fort's
 * private actor latches a local cue, never the global sound flag. */
static unsigned ash_hit_music(unsigned a,unsigned hit,unsigned src,unsigned index) {
    if(a==ash_film.owner && hit && AB(hit,58)==32 && AB(a,4180)==5 && ash_active(a))
        ash.hero=1;
    return AG(unsigned(*)(unsigned,unsigned,unsigned,unsigned),0xd7b314)(a,hit,src,index);
}
static unsigned ash_before(unsigned a) {
    /* A paused motion can return before consuming its one-shot multiplier. */
    if(ash.applied>1.f && AF(a,5032)==ash.applied)AF(a,5032)=1.f;
    ash.applied=0.f;
    unsigned r=AG(AshCall,0xd78794)(a);
    if(ash_active(a)) {
        AG(AshTwo,0x82524)(a,0);
        fortress_gu_bind(main_base);
    }
    return r;
}
/* D78B6C consumes two sentinel-terminated lists. Never modify the shared
 * event tables. Keep type 1/3 and motion conditions. Drop m26 transform FX.
 * Only a gate slam can invoke GU 3AEC00, at the native 201 crossing. */
static void ash_events(unsigned a,unsigned row) {
    unsigned pair=AW(a,51936);
    if(!pair || (row!=1 && row!=3))return;
    const AshEvent *src=(const AshEvent *)AW(pair,0);
    unsigned n=0;
    for(;src && src->type && n<37;++src) {
        if(src->type==5)continue;
        if(src->type==4 && ash.phase!=SLAM)continue;
        ash.event[n]=*src;
        if(src->type==4)ash.event[n].value=10;
        ++n;
    }
    ash.event[n].type=0;
    ash.channels[0]=ash.event;ash.channels[1]=(AshEvent *)AW(pair,4);
    AW(a,51936)=(unsigned)ash.channels;
}
static void ash_request(unsigned a,unsigned g,unsigned sub,unsigned row,unsigned commit) {
    AG(AshThree,0xd7ac04)(a,0,row);
    AG(AshThree,0x76ab0)(a,g,sub);
    ash.fired=0;
    ash.expected=FIELD(u16,a,29664);
    ash.commit=(ash.expected==(g|(sub<<8)))?commit:0;
    if(g==7 && ash.commit)ash_events(a,row);
}
static void ash_arrive(unsigned a) {
    unsigned op=ash_node()->op;
    ash.expected=ash.commit=0;
    if(op==EXIT) {
        unsigned old=ash.area,s=AW(a,5160);
        const AshNode *in=ash_in+old-1;
        AF(s,64)=in->x;AF(s,68)=old==2?-43.65f:ash_ground[old+1];AF(s,72)=in->z;
        AW(s,84)=in->yaw;AB(a,0x73f8)=old+1;
        AG(AshTwo,0xb5d6c)(a,0);
        AG(AshCall,0x95ca0)(a);
        if(AB(a,4180)==old+1){ash.area=old+1;ash.leg=0;}
        return;
    }
    if(op==BRIDGE) {
        shen_m2_hunters_sample(main_base,(void *)a);
        for(unsigned i=0;i<4;i++){
            const GuHunterInput *h=shen_m2_hunters.hunters+i;
            /* Top bridge capsule in FU group 10/9, centred at Y=1700. */
            if((h->valid&63)==63 && h->xyz[1]>=1700.f-300.f) {
                ash.phase=SWEEP;return;
            }
        }
    }
    if(op==CRASH){ash.phase=BREAK1;return;}
    if(op==FORT || op==RETURN){ash.leg=1;ash.phase=ROLL;return;}
    if(op==PLATFORM){ash.phase=HIGH;return;}
    ++ash.leg;
}
static void ash_finish(void) {
    switch(ash.phase) {
    case SWEEP:ash.phase=BUMP;break;
    case BREAK1:ash.phase=BREAK2;break;
    case BREAK2:case BUMP:case HIGH:++ash.leg;ash.phase=MARCH;break;
    case SLAM:case REST:ash.phase=ROLL;break;
    }
}
static void ash_choose(unsigned a) {
    unsigned s=AW(a,5160);
    if(ash.phase==ROLL) {
        unsigned roll=AG(unsigned(*)(void),0x27c8f8)()&31;
        if(roll<12){ash.leg=2;ash.phase=MARCH;}
        else ash.phase=roll<28?SLAM:REST;
    }
    unsigned upright=AB(s,443)==1;
    if(ash.phase==SWEEP || ash.phase==HIGH) {
        if(!upright)ash_request(a,1,2,19,0);
        else ash_request(a,7,2,3,1);
        return;
    }
    if(upright){ash_request(a,1,3,7,0);return;}
    if(ash.phase==REST){ash_request(a,1,0,17,1);return;}
    if(ash.phase==BUMP){
        unsigned side=ash.area==2?3:4;
        ash_request(a,7,side,side+1,1);return;
    }
    if(ash.phase==SLAM){
        /* Point 5 lies directly ahead of point 3. Turn without walking
         * onto the elevated platform. */
        int angle=(short)(32768-AW(s,84));
        if(angle>=2731 || angle<=-2731){
            unsigned turn=angle<0?3:2;
            ash_request(a,2,turn,turn+8,0);return;
        }
    }
    if(ash.phase==BREAK1 || ash.phase==BREAK2 || ash.phase==SLAM){
        ash_request(a,7,0,1,1);return;
    }
    const AshNode *p=ash_node();
    int diff=(short)(p->yaw-AW(s,84));
    unsigned delta=diff<0?-diff:diff;
    if(delta>=2731){
        unsigned sub=(delta>=12288?6:delta>=6827?4:2)+(diff<0);
        ash_request(a,2,sub,sub+8,0);
    }else if(p->op==RETURN)ash_request(a,2,0,9,0);
    else ash_request(a,2,1,8,0);
}
/* MHF G6 Goushu Lao. Use actual lost life to drive only the march.
 * The GU actor clock stays at 60 units/s through staggers and area changes. */
extern void ash_walk_rate(unsigned actor,unsigned rate_bits);
static void ash_anger(unsigned a,unsigned area) {
    unsigned s=AW(a,5160);
    int hp=FIELD(int,s,0x370),max=FIELD(int,s,0x374),prev=ash.last_hp;
    ash.last_hp=hp;
    if(area==1 || hp<=0 || max<=0)return;
    if(ash.remaining>0.f) {
        float dt=AF(a,28);
        if(dt>0.f)ash.remaining-=dt;
    }else if(prev>hp) {
        ash.anger+=(prev-hp)*(prev*2>=max?3.f:prev*5>=max?1.5f:1.f);
        if(ash.anger>=1000.f) {
            ash.anger=0.f;ash.remaining=180.f*60.f;
        }
    }
}
#include "ashen_stride.c"
static unsigned ash_act(unsigned a) {
    unsigned group=AB(a,29664),area=AB(a,4180);
    if(!ash_active(a)) {ash_speed(a,0);if(ash_film.camera)ash_cut(a);return AG(AshCall,0xd789f4)(a);}
    if(area!=1 && ash_film.stage!=ASH_DONE)ash_cut(a);
    if(ash.area!=area) {
        ash.area=area;ash.leg=ash.phase=ash.commit=ash.expected=0;
    }
    unsigned running=fortress_gu_running(main_base);
    if(running)ash_anger(a,area);
    if(!running || group!=2 || ash.remaining<=0.f)ash_speed(a,0);
    if(group==10 || group==11 || group==12 || group==17) {
        if(ash_film.camera || group==11)ash_cut(a);
        if(ash.commit && ash.fired && (ash.phase==BREAK1 || ash.phase==BREAK2))ash_finish();
        ash.commit=ash.expected=0;
        unsigned result=AG(AshCall,0xd789f4)(a);
        if(AB(a,29664)==0)AG(AshTwo,0x82524)(a,0);
        return result;
    }
    if(shen_fortress_gu.status==1 && !running){if(ash_film.camera)ash_cut(a);return a;}
    if(ash_film.stage!=ASH_DONE && ash_film.owner==a && area==1)return ash_intro_tick(a);
    if(!ash.expected || FIELD(u16,a,29664)!=ash.expected || group==0 || group==13)
        ash_choose(a);
    unsigned active=FIELD(u16,a,29664),walking=active==0x0102 || active==2;
    if(walking)ash_target(a);
    unsigned r=AG(AshCall,0xd789f4)(a);
    if(walking && FIELD(u16,a,29664)==active && AB(AW(a,5160),417)==2) {
        ash_arrive(a);
        if(ash.area==AB(a,4180) && AB(a,29664)==2)ash_choose(a);
    }else if(active==0x0501 && ash.phase==MARCH && FIELD(u16,a,29664)==active) {
        const AshNode *p=ash_node();
        unsigned status=AW(a,5160);
        float dx=p->x-AF(status,64),dz=p->z-AF(status,72);
        if(dx*dx+dz*dz<=1500.f*1500.f)ash_arrive(a);
    }else if(AB(a,29664)==0) {
        if(ash.commit && ash.expected==active)ash_finish();
        ash.commit=ash.expected=0;
        AG(AshTwo,0x82524)(a,0);
    }
    ash_speed(a,running && ash.remaining>0.f && FIELD(u16,a,29664)==active && ash_locomotion(a));
    return r;
}
extern void ash_platform(unsigned actor,unsigned area);
static unsigned ash_after(unsigned a) {
    /* FU platform 160 is retimed to GU side contact 560 / upright impact
     * 150. Use primary motion samples, not elapsed wall or render time. */
    if(!ash.fired && ash.commit && (ash.phase==BUMP || ash.phase==HIGH)
       && FIELD(u16,a,29664)==ash.expected && ash_active(a)
       && fortress_gu_running(main_base)) {
        unsigned clip=ash.phase==HIGH?0x203:ash.area==2?0x204:0x205;
        float mark=ash.phase==HIGH?150.f:560.f;
        if(FIELD(u16,a,1204)==clip && AF(a,1280)>=mark) {
            ash.fired=1;ash_platform(a,ash.area);
        }
    }
    if(ash_active(a) && fortress_gu_running(main_base)){
        unsigned action=FIELD(u16,a,29664),clip=FIELD(u16,a,1204),impact=0;
        if(!ash.fired && ash.commit && action==ash.expected && clip==0x201 &&
           (ash.phase==BREAK1 || ash.phase==BREAK2) && AF(a,1280)>=720.f){
            ash.fired=1;
            impact=ash.phase==BREAK1?1:2;
        }
        unsigned walk=ash.phase==MARCH && ash_film.stage==ASH_DONE &&
            ((action==0x102 && clip==3)||(action==2 && clip==2))?clip:0;
        ash_env_tick(a,walk,impact);
    }
    unsigned r=AG(AshCall,0xd78a8c)(a),area=AB(a,4180);
    if(area>=1 && area<=5) {
        unsigned s=AW(a,5160);
        AF(s,68)=AF(s,1460)=AF(s,1464)=AF(a,4336)=ash_ground[area];
    }
    return r;
}
unsigned ash_attach(unsigned a) {
    unsigned vt=AW(a,0);
    if(!main_base || vt==main_base+0x17a76fc)return 0;
    const unsigned slots[][3]={
      {0,0xd78344,(unsigned)ash_dtor0},{4,0xd78440,(unsigned)ash_dtor1},
      {0x50,0x94e250,(unsigned)ash_world},{0x98,0xd7b314,(unsigned)ash_hit_music},
      {0xcc,0xca128,(unsigned)ash_orient},
      {0x1dc,0xd78794,(unsigned)ash_before},{0x1f4,0xd789f4,(unsigned)ash_act},
      {0x1fc,0xd79b8c,(unsigned)ash_validate},{0x2a8,0xd78a8c,(unsigned)ash_after}};
    for(unsigned i=0;i<sizeof(slots)/sizeof(slots[0]);i++) {
        unsigned cur=AW(vt,slots[i][0]);
        if(cur!=main_base+slots[i][1] && cur!=slots[i][2])return 0;
    }
    ash.area=ash.leg=ash.phase=ash.expected=ash.commit=ash.fired=ash.hero=0;
    ash.last_hp=0;ash.anger=ash.remaining=ash.ramp=ash.rate=ash.stride=ash.applied=0.f;
    fortress_gu_reset();
    ash_film.owner=a;ash_film.stage=ASH_WAIT;ash_film.camera=ash_film.skip_ready=0;
    shen_intro_scene.ready=0;
    for(unsigned i=0;i<sizeof(slots)/sizeof(slots[0]);i++)AW(vt,slots[i][0])=slots[i][2];
    return 1;
}
#undef AG
#undef AB
#undef AW
#undef AF
