/* Missing 3U shell fragments, native GU transport. AI, motion, body attacks,
 * damage and status consumers remain in the existing game handlers.
 * Emission constants are extracted from the original PPC, not clip sampling.
 * GU hit/resource/effect adapters below are the accepted LB029/LB046 code. */
#include "legacy_stdlib.h"
#include "legacy_string.h"
#include "legacy_math.h"
#include "legacy_battle_attack.h"
#include "legacy_hit_resources.h"
#include "legacy_resource_bridge.h"
#include "legacy_host_effect_bridge.h"
#include "legacy_source_emissions.h"

enum {LC_CAP=48};
typedef struct LcSpike {
    LucentBattleAttack hit;
    float velocity[3],life;
    uint32_t type,token,angles[3],live;
    float delay_carry;
} LcSpike;
static struct {
    uint32_t owner,record,bones,tick,emitted_tick,serial,draining,fault,busy;
    uint32_t generations[LC_CAP],scanned_tick,contact_owner,hts;
    LcSpike spikes[LC_CAP];
    LrResources*resources;LucentHitResources*hitres;
    FxBridge*fx;uint8_t attack_row[56];
} lc;
static unsigned char lc_resource_scratch[0x100] __attribute__((aligned(16)));
static unsigned char lc_hit_scratch[0x100] __attribute__((aligned(16)));
static unsigned char lc_fx_scratch[0x200] __attribute__((aligned(16)));
typedef struct LcLife {uint32_t parent,child[2],alive,ready;} LcLife;
static LcLife lc_life[96];
static int lc_post=-1,lc_calling;
static int lc_find(uint32_t p){for(int i=0;p&&i<96;i++)if(lc_life[i].parent==p)return i;return -1;}
static void lc_child(int i,uint32_t p){
    if(i<0||!p)return;
    for(int k=0;k<2;k++)if(lc_life[i].child[k]==p)return;
    for(int k=0;k<2;k++)if(!lc_life[i].child[k]){lc_life[i].child[k]=p;return;}
    lc.fault=1;
}
static void lc_collect(int i){if(i>=0){lc_child(i,m_word(lc_life[i].parent+0x150));lc_child(i,m_word(lc_life[i].parent+0x154));}}
static void lc_reap(void){for(int i=0;i<96;i++)if(!lc_life[i].alive&&!lc_life[i].child[0]&&!lc_life[i].child[1])memset(lc_life+i,0,sizeof lc_life[i]);}
static unsigned lc_outstanding(void){unsigned n=0;for(int i=0;i<96;i++)n+=lc_life[i].alive+(lc_life[i].child[0]!=0)+(lc_life[i].child[1]!=0);return n;}
static void lc_ready(void){
    if(lc.busy||lc_calling||!lc.fx)return;
    for(int i=0;i<96;i++)if(lc_life[i].ready&&lc_life[i].alive){lc_life[i].ready=0;if(!fx_ready(lc.fx,lc_life[i].parent))lc.fault=2;}
}
static int lc_native_call(void*ctx,uint32_t pc,const uint32_t*args,uint32_t n,uint32_t*out){
    int slot=-1;
    if(pc==MAIN(0x53b500)){
        if(lc_post>=0)return 0;
        for(int i=0;i<96;i++)if(!lc_life[i].parent){slot=i;break;}
        if(slot<0)return 0;lc_post=slot;
    }
    lc_calling++;
    int ok=fx_cpu_call(ctx,pc,args,n,out);
    lc_calling--;
    if(slot>=0){lc_post=-1;if(ok&&*out){lc_life[slot].parent=*out;lc_life[slot].alive=1;lc_collect(slot);}}
    return ok;
}
/* MPJ1 uses the same native HDS row and per-projectile swept HTS resource. */
typedef struct LcSweep {
    uint32_t id,generation,area,hts,group;
    uint8_t row[56];
    float previous[3],current[3],scale;
    uint16_t power,amount;
    uint32_t flags;
    float delay,duration;
    uint32_t targets,monster_reaction;
} LcSweep;
_Static_assert(sizeof(LcSweep)==128, "MPJ1 Sweep ABI");
extern int lc_projectile_submit(uint32_t,const LcSweep*,uint32_t);
extern int lc_projectile_result(uint32_t,uint32_t,uint32_t);
extern int lc_projectile_release(uint32_t);
static GuSegmentHost lc_host(uint32_t scratch){
    GuSegmentHost h={1,MAIN_BASE,scratch,0x100,0,0,fx_cpu_read,fx_cpu_write,lc_native_call};return h;
}
static int lc_load(void){
    if(lc.fx&&lc.hts)return 1;
    /* The manager may not exist in an early callback. Wait without allocating. */
    if(!m_word(MAIN(0x2126a64)))return 0;
    if(!lc.resources){LrHost h={1,MAIN_BASE,(uint32_t)lc_resource_scratch,0,fx_cpu_read,fx_cpu_write,lc_native_call};lc.resources=lr_open(&h);}
    if(!lc.hitres){GuSegmentHost h=lc_host((uint32_t)lc_hit_scratch);lc.hitres=ls_hitres_open(&h);}
    if(!lc.resources||!lc.hitres){lc.fault=3;return 0;}
    if(!lc.fx){int r=lr_poll(lc.resources);if(r<0){lc.fault=4;return 0;}if(r==1){
        uint32_t a[16];lr_snapshot(lc.resources,a);
        FxHost h={2,MAIN_BASE,lc.owner,a[4],0,(uint32_t)lc_fx_scratch,3,0,fx_cpu_read,fx_cpu_write,lc_native_call};lc.fx=fx_open(&h);
        if(!lc.fx)lc.fault=5;
    }}
    if(!lc.hts){int r=ls_hitres_poll(lc.hitres);if(r<0){lc.fault=6;return 0;}if(r==1){
        if(!ls_hitres_get(lc.hitres,&lc.hts,lc.attack_row)){lc.fault=7;return 0;}
        lc.contact_owner=lc.owner;
    }}
    return lc.fx&&lc.hts&&!lc.fault;
}
static int lc_present(LcSpike*p,uint32_t op){
    if(!p->token||!lc.fx)return 1;
    LucentPresentation q={1,op,lc.tick,p->hit.object,p->hit.generation,20,p->token};
    memcpy(q.position,p->hit.current,12);memcpy(q.angles,p->angles,12);
    uint32_t accepted=0;if(!fx_event(lc.fx,&q,&accepted))return 0;
    if(op==1&&!accepted)p->token=0;
    if(op==3)p->token=0;
    return 1;
}
static void lc_cleanup(void){
    if(!lc.draining||lc.busy||lc_calling)return;
    lc.busy=1;
    for(int i=0;i<LC_CAP;i++)if(lc.spikes[i].live){lc_present(lc.spikes+i,3);lc.spikes[i].live=0;}
    if(lc.contact_owner){if(!lc_projectile_release(lc.contact_owner))goto done;lc.contact_owner=0;lc.hts=0;}
    if(lc.hitres){if(!ls_hitres_close(lc.hitres,0))goto done;if(!ls_hitres_destroy(lc.hitres))goto done;lc.hitres=0;}
    if(lc.fx){if(!fx_close(lc.fx))goto done;lc.fx=0;}
    lc_reap();if(lc_outstanding())goto done;
    if(lc.resources){if(!lr_close(lc.resources,0)||!lr_dispose(lc.resources))goto done;lc.resources=0;}
    memset(&lc,0,sizeof lc);
done:lc.busy=0;
}
static void lc_spike_forget(uint32_t self){if(self&&self==lc.owner){lc.draining=1;lc_cleanup();lc.owner=0;}}
static const uint8_t lc_joints[41]={0,1,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,2,3,4,9,5,6,7,8,27,28,29,30,31,32,33,34,35,36,37,38,39,40};
/* Source 027AEBD4: whole-tick steps and a final fractional step, each at
 * 0.5 source time. Life uses the same half-clock; attack windows use full dt. */
static void lc_integrate(LcSpike*p,float dt){
    int whole=(int)dt;float fraction=dt-whole;
    for(int k=0;k<whole;k++)for(int j=0;j<3;j++)p->hit.current[j]=fmaf(p->velocity[j],.5f,p->hit.current[j]);
    if(fraction>0.0001f)for(int j=0;j<3;j++)p->hit.current[j]=fmaf(p->velocity[j],fraction*.5f,p->hit.current[j]);
}
static void lc_birth(const LcEmission*e){
    int slot=-1;for(int i=0;i<LC_CAP;i++)if(!lc.spikes[i].live){slot=i;break;}if(slot<0)return;
    LcSpike*p=lc.spikes+slot;memset(p,0,sizeof *p);
    uint32_t yaw=(m_word(lc.record+0x54)+e->yaw)&65535;
    /* Original wrapper stores node position + world-axis offset*owner scale;
     * the shell initializer computes the same point from the node matrix. */
    const float*matrix=(const float*)(lc.bones+160*lc_joints[e->joint]+0x10);
    float scale=m_float(lc.owner+0x60),node[3],owner[3];
    memcpy(node,matrix+12,12);memcpy(owner,(void*)(lc.record+0x40),12);
    for(int j=0;j<3;j++)p->hit.current[j]=fmaf(e->offset[j],scale,node[j]);
    /* GU scene segment service replaces the source world-query boundary. */
    GuSegmentHost h=lc_host((uint32_t)lc_hit_scratch);GuSegmentQuery q={0};GuSegmentResult result;
    memcpy(q.start,owner,12);memcpy(q.end,p->hit.current,12);q.area=m_byte(lc.owner+0x1054);q.mask=0xffff;q.flags=0x400;
    if(!ls_segment(&h,&q,&result)){lc.fault=9;return;}if(result.object_mask)return;
    p->type=e->type;p->life=200;p->live=1;
    p->hit.object=slot+1;p->hit.generation=++lc.generations[slot];p->hit.tick=lc.tick;
    p->hit.area=q.area;p->hit.mode=1;p->hit.active=1;p->hit.contact=255;p->hit.mask=0xc0002;
    p->hit.radius=100;p->hit.power=(e->type==81?20.f:40.f)*LC_SOURCE_ATTACK_SCALE*lc_challenge_spike_scale(lc.owner);
    p->hit.amount=30;p->hit.window_start=e->type==81?14:0;p->hit.window_end=100;
    memcpy(p->hit.previous,p->hit.current,12);
    p->angles[0]=e->pitch;p->angles[1]=yaw;
    const float radians=6.2831853071795864769f/65536.f;
    float sy=sinf_gu(yaw*radians),cy=cosf_gu(yaw*radians),sx=sinf_gu(e->pitch*radians),cx=cosf_gu(e->pitch*radians);
    float speed=e->type==81?91.f:130.f;
    p->velocity[0]=(speed*cx)*sy;p->velocity[1]=-speed*sx;p->velocity[2]=(speed*cx)*cy;
    p->token=++lc.serial;if(!lc_present(p,1))lc.fault=10;
}
static void lc_emit(Cpu*c,unsigned kind,unsigned arg,unsigned stage){
    if(c->r[0]!=lc.owner||!lc.owner||lc.draining||lc.fault||lc.busy||!lc.fx||!lc.hts||lc.emitted_tick==lc.tick||
       !m_scope(lc.owner)||m_byte(lc.record+0x1a1)!=stage||m_float(lc.owner+0x1c)<=0)return;
    unsigned opened=m_byte(lc.record+0x5df3)!=0;if(!opened&&kind<4)return;
    lc.emitted_tick=lc.tick;lc.busy=1;
    float fired=-1;int any=0;
    for(unsigned i=0;i<sizeof lc_emissions/sizeof *lc_emissions;i++){
        const LcEmission*e=lc_emissions+i;if(e->kind!=kind||e->arg!=arg||e->opened!=opened)continue;
        /* Preserve source slam-chain OR: at most one twelve-shot ring. */
        if(kind==3&&any&&fired!=e->threshold)continue;
        if(motionCheck((void*)lc.owner,0,0,e->threshold,0)){lc_birth(e);fired=e->threshold;any=1;}
    }
    lc.busy=0;
}
static void lc_fly(LcSpike*p,float dt){
    if(!p->live)return;
    p->hit.tick=lc.tick;
    if(p->hit.mode==3){lc_present(p,3);p->live=0;return;}
    if(p->hit.mode==2){p->hit.active=0;p->hit.mode=3;lc_present(p,3);return;}
    p->life-=dt*.5f;
    if(p->life<0){p->life=10;p->hit.mode=2;return;}
    memcpy(p->hit.previous,p->hit.current,12);
    /* Source 027C3EC8 -> 027AE840 -> 0212F568 refreshes the end window
     * to 100 on EVERY live update; it is not a projectile lifetime. */
    p->hit.window_end=100;
    if(p->hit.contact!=255){p->hit.mode=2;lc_present(p,3);return;}
    lc_integrate(p,dt);
    GuSegmentHost h=lc_host((uint32_t)lc_hit_scratch);GuSegmentQuery q={0};GuSegmentResult result;
    memcpy(q.start,p->hit.previous,12);memcpy(q.end,p->hit.current,12);q.area=p->hit.area;q.mask=0xffff;q.flags=0x400;
    if(!ls_segment(&h,&q,&result)){lc.fault=11;return;}
    if(result.object_mask){memcpy(p->hit.current,result.point,12);p->hit.mode=2;lc_present(p,3);return;}
    /* Original 0212695C / 02126AC0: retain start-window overshoot in the
     * manager carry. Small overshoots activate on the next update; an
     * overshoot >=2 is consumed immediately. The live end is refreshed above. */
    float hit_dt=dt+p->delay_carry;p->delay_carry=0;
    if(p->hit.window_start>0){
        float remaining=p->hit.window_start-hit_dt;
        p->hit.window_start=fmaxf(0,remaining);p->hit.active=0;
        if(remaining<=0)p->delay_carry=-remaining;
        if(remaining<=-2){hit_dt=p->delay_carry;p->delay_carry=0;p->hit.window_end-=hit_dt;p->hit.active=1;}
    }else {p->hit.window_end-=hit_dt;p->hit.active=1;}
    if(!lc_present(p,2))lc.fault=12;
}
static void lc_spike_update(uint32_t self){
    lc_cleanup();
    if(!m_scope(self)){if(self==lc.owner)lc_spike_forget(self);return;}
    if(!lc.owner){
        if(lc.draining)return;
        uint32_t bones=m_word(self+0x494),rec=m_word(self+0x1428);
        if(!bones||!rec||m_word(self+0x490)!=41)return;
        lc.owner=self;lc.bones=bones;lc.record=rec;lc.emitted_tick=0xffffffffu;
    }
    if(lc.owner!=self)return;
    if(lc.fault){logf("[Lucent ARM] spike fault %u; native AI continues\n",lc.fault);lc.draining=1;lc_cleanup();return;}
    float dt=m_float(self+0x1c);if(!isfinite(dt)||dt<=0)return;
    if(!lc_load())return;
    lc.tick++;lc.busy=1;
    for(int i=0;i<LC_CAP;i++)lc_fly(lc.spikes+i,dt);
    lc.busy=0;lc_ready();
}
/* The SDK owns native shell storage and returns the original contact byte.
 * The monster receiver's reaction override preserves MT023; flight, rows,
 * poison amount, scale, windows and target masks remain Lucent's data. */
static uint32_t lc_submitted_tick;
void lc_projectile_before(uint32_t manager){
    lc_cleanup();
    if(!lc.hts||!lc.owner||lc.draining||lc.fault||lc.busy||!lc.tick||
       lc.scanned_tick==lc.tick||manager!=m_word(MAIN(0x1857830)))return;
    LcSweep batch[LC_CAP];unsigned n=0;
    for(unsigned i=0;i<LC_CAP;i++){
        LcSpike*p=&lc.spikes[i];LucentBattleAttack*q=&p->hit;
        if(!p->live||q->mode>=2||!q->active||q->window_start>0)continue;
        LcSweep *s=&batch[n++];memset(s,0,sizeof *s);
        s->id=q->object;s->generation=q->generation;s->area=q->area;
        s->hts=lc.hts;s->group=0;
        memcpy(s->row,lc.attack_row,56);
        if(p->type==81){s->row[0]=14;s->row[1]=0;s->row[4]=20;s->row[5]=0;s->row[11]=20;}
        memcpy(s->previous,q->previous,12);memcpy(s->current,q->current,12);
        s->scale=q->radius/100.f;s->power=(uint16_t)q->power;s->amount=(uint16_t)q->amount;
        s->flags=q->mask;s->delay=q->window_start;s->duration=q->window_end;
        s->targets=31;s->monster_reaction=2;
    }
    if(lc_projectile_submit(lc.owner,batch,n))lc_submitted_tick=lc.tick;
    else lc.fault=13;
}
void lc_projectile_after(uint32_t manager){
    if(lc.owner&&lc_submitted_tick&&lc_submitted_tick==lc.tick&&manager==m_word(MAIN(0x1857830))){
        for(unsigned i=0;i<LC_CAP;i++){
            LcSpike*p=&lc.spikes[i];if(!p->live)continue;
            int contact=lc_projectile_result(lc.owner,p->hit.object,p->hit.generation);
            if(contact>=0&&contact!=255)p->hit.contact=(uint32_t)contact;
        }
        lc.scanned_tick=lc.tick;
    }
    lc_submitted_tick=0;
    lc_cleanup();
}
void lc_child_ready_c(Cpu*c){
    uint32_t child=c->r[0];lc_forward(c);
    uint32_t p=m_word(child+0x374);int i=lc_find(p);
    if(i<0&&lc_post>=0&&p){i=lc_post;lc_life[i].parent=p;lc_life[i].alive=1;}
    if(i>=0){lc_child(i,child);lc_life[i].ready=1;lc_ready();}
}
void lc_parent_destroy_c(Cpu*c){
    uint32_t p=c->r[0];int i=lc_find(p);
    if(i>=0){lc_collect(i);if(lc.fx)fx_retiring(lc.fx,p);}
    lc_forward(c);
    if(i>=0){lc_life[i].alive=0;lc_life[i].ready=0;lc_reap();lc_cleanup();}
}
void lc_child_destroy_c(Cpu*c){
    uint32_t ch=c->r[0];lc_forward(c);
    for(int i=0;i<96;i++)for(int k=0;k<2;k++)if(lc_life[i].child[k]==ch)lc_life[i].child[k]=0;
    lc_reap();lc_cleanup();
}
#define LC_HANDLER(name,kind,arg,stage) extern void name##_original(void);void name##_c(Cpu*c){lc_emit(c,kind,arg,stage);lc_forward(c);}
LC_HANDLER(lc_side,0,m_byte(c->r[0]+0xcac1),1)
LC_HANDLER(lc_spin,1,m_byte(c->r[0]+0xcac1),1)
LC_HANDLER(lc_slam,2,0,2)
LC_HANDLER(lc_slam_chain,3,0,2)
LC_HANDLER(lc_forward,4,c->r[1],2)
LC_HANDLER(lc_forward_simple,5,0,2)
extern void lc_slam_spin_original(void),lc_double_spin_original(void);
void lc_slam_spin_c(Cpu*c){unsigned stage=m_byte(m_word(c->r[0]+0x1428)+0x1a1);if(stage==2)lc_emit(c,2,0,2);else if(stage==3)lc_emit(c,1,m_byte(c->r[0]+0xcac1),3);lc_forward(c);}
void lc_double_spin_c(Cpu*c){unsigned stage=m_byte(m_word(c->r[0]+0x1428)+0x1a1),side=m_byte(c->r[0]+0xcac1);if(stage==1||stage==2)lc_emit(c,1,stage==2?!side:side,stage);lc_forward(c);}
/* Offline snapshot; no hot-path filesystem logging. */
uint32_t lc_spike_snapshot(uint32_t*out){out[0]=lc.owner;out[1]=lc.tick;out[2]=lc.fault;out[3]=lc.draining;unsigned n=0;for(int i=0;i<LC_CAP;i++)n+=lc.spikes[i].live;out[4]=n;return n;}
