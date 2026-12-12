/* MT-001: keep GU's uEm032_00 constructor, dispatcher, motion, AI conditions,
 * state queries, damage and interruptions. No foreign frame loop/controller.
 * Forge bridge saves r0-r12, incoming sp and lr, then d0-d15 at +64.
 */
#include <stdint.h>
#include "game.h"
#include "mt_smoke_rows.h"
#include "mt4_events.h"

#define MOLTEN_TIGREX_EM_ID 0x220
uint32_t g_main_base, mt_originals[6];
extern void mt_note(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern void molten_boundary_call(uint32_t *frame, uint32_t target);

enum { R0, R1, R2, R3, R4, R5, R12, LR };
typedef struct {
    void *self;
    uint32_t generation, cut, material_state, last_action, lines, shots, shells;
} Molten;
static Molten instances[8];
static uint32_t generation;

static Molten *find(void *self)
{
    for (unsigned i = 0; i < 8; ++i)
        if (instances[i].self == self) return &instances[i];
    return 0;
}

void mt_created(uint32_t actor)
{
    void *self=(void *)actor;
    Molten *b=find(self);
    if (!b) {
        for (unsigned i = 0; i < 8; ++i)
            if (!instances[i].self) { b = &instances[i]; break; }
    }
    if (!b) {
        b = &instances[0];
        for (unsigned i = 1; i < 8; ++i)
            if (instances[i].generation < b->generation) b = &instances[i];
    }
    b->self = self; b->generation = ++generation;
    b->cut=0; b->material_state=b->last_action=~0u;
    b->lines=b->shots=b->shells=0;
}

void mt_parts_post(uint32_t *r)
{
    void *self = (void *)r[R4];
    if (!self || FIELD(uint16_t, self, EN_ID) != MOLTEN_TIGREX_EM_ID) return;
    void *rec = FIELD(void *, self, EN_RECORD);
    Molten *b = find(self);
    if (!rec || !b) return;
    uint32_t (*rank)(void *, uint32_t) = FN(uint32_t (*)(void *, uint32_t), 0x9d428);
    uint32_t head = rank(self, 0) >= 3;
    uint32_t left = rank(self, 4) >= 1, right = rank(self, 6) >= 1;
    uint32_t rage = FIELD(uint8_t, rec, 0x518);
    /* Keep the GU eye states. The extra 4U cond-7 rows consume the SAME mask
     * values that GU's retained variant-2 E23764 computes, including breaks.
     * Read the mask; never write or approximate it with rage != 0. */
    applyPartsState(self, FIELD(uint32_t, rec, 0x5cfc) & 1u);
    applyPartsState(self, 5 + head);
    applyPartsState(self, 7 + left);
    applyPartsState(self, 9 + right);
    /* Both Tigrex calls E23E70/E39808 pass cut index zero.
     * C2398 sets the corresponding bit only on an accepted cut. */
    uint8_t kind=FIELD(uint8_t,self,0x8b94);
    static const uint8_t cut_mask[4]={0,1,2,8};
    if (kind<=3 && (FIELD(uint16_t,rec,0x3b4)&cut_mask[kind])) b->cut=1;
    applyPartsState(self, 11 + b->cut);
    static const uint8_t groups[] = {16,17,18,19,4,20,21,22,23,24};
    static const uint16_t masks[] = {2,4,8,16,32,64,128,256,512,1024};
    uint32_t word = FIELD(uint32_t, rec, 0x5cfc);
    uint32_t *visible = (uint32_t *)((uint8_t *)self + EN_GROUP_VIS);
    /* 4U cond7 eye pair. Use GU E23764 bit zero after applying all part states. */
    *visible = (*visible & ~6u) | ((word & 1u) ? 4u : 2u);
    for (unsigned i = 0; i < sizeof groups; ++i) {
        uint32_t bit = 1u << groups[i];
        *visible = (*visible & ~bit) | ((word & masks[i]) ? bit : 0);
    }
    void *work = FIELD(void *, self, 0xcac0);
    void *material = work ? FIELD(void *, work, 0x30) : 0;
    if (material && rage <= 2 && b->material_state != rage) {
        void *set = FIELD(void *, material, 0x74);
        /* 4U 7158e4: state 1 Angry, state 2 Gekkou. */
        static const char *const names[] = {"Normal", "Angry", "Gekkou"};
        int k = set ? FN(int (*)(void *, const char *), 0xb0bb0c)(set, names[rage]) : -1;
        if (k >= 0) {
            FN(void (*)(void *, uint32_t, uint32_t), 0xb0cab0)(material, 0, k);
            b->material_state = rage;
        }
    }
}

static void *family_def(void *owner, uint32_t id);
static void *private_def(void *req);
static void *post_private_cloud(void *self, const float *p, uint32_t kind);

/* MT-002: GU dispatches 7:58 -> E2D8E8(param=4), 7:59 ->
 * E3196C(param=2). Both retained special branches calculate aim but skip
 * every rock post, unlike their common branches. Restore ONLY those two
 * omissions, using recovered 4U special event times and GU's E2DC44.
 * No action/phase/timer writes: original GU still runs the entire handler.
 * 4U 709C18 / 70D944 post one aimed rock, not the ordinary three-shot fan.
 */
static void restore_rocks(void *self, void *rec, Molten *b, uint32_t cat, uint32_t num)
{
    if (cat != 7 || (num != 58 && num != 59) ||
        FIELD(uint8_t, self, 0xb5f5) != 2 || FIELD(uint8_t, rec, 0x1a1) != 1)
        return;
    void *work = FIELD(void *, self, 0xcac0);
    if (!work || FIELD(uint8_t,work,0x29)>3) return;
    uint32_t m = curMotion(self), reverse = 0;
    float base;
    if (num == 58 && m == 0x205) base = 70;
    else if (num == 59 && (m == 0x21a || m == 0x21b)) {
        base = m == 0x21a ? 74 : 72;
        reverse = m == 0x21b;
    } else return;
    /* 4U kind137: separate invisible near-field sphere, before the flying
     * rock on the turning sequence. GU's shell owns its attack and cleanup. */
    float near_frame = num==58 ? 70 : (m==0x21a ? 70 : 68);
    if (FN(int (*)(void *,float),0xb0a30)(self,near_frame)==1) {
        float point[4]={0,0,0,0};
        jointPos(self,reverse ? 40 : 50,point);
        post_private_cloud(self,point,13);
    }
    /* 4U special branch is one targeted rock, not the common three-shot fan.
     * Refresh the same native cache, then take the centered slot. Slot 0/2
     * applies the ordinary fan's lateral velocity, absent in the source. */
    if (FN(int (*)(void *,float),0xb0a30)(self,base)!=1) return;
    /* E2DCBC reads the GOT entry, E2DCCC dereferences it. Same manager
     * as Lucent's native hit path. Never increment a counter in the GOT. */
    void *hit=*(void **)MAIN(0x1857830);
    void *mgr=*(void **)MAIN(0x1892550);
    if (!hit || !mgr) return;
    jointPos(self,reverse ? 40 : 50,(float *)work);
    FIELD(uint16_t,work,0x2c)=FN(uint32_t (*)(void *),0x16b920)(hit);
    /* E2DEA0 reads the preloaded family at +CAC8. Restore MT's definition
     * before GU's first cache read, including the synchronous water bridge. */
    uint32_t id=FIELD(uint32_t,self,0xcac8);
    void *def=id==0xbd ? family_def(self,id) : 0;
    void **slot=(void **)((uint8_t *)mgr+0x1c+4*0xbd);
    void *prev=*slot;
    if (def) *slot=def;
    void *shot=FN(void *(*)(void *,uint32_t,uint32_t,uint32_t),0xe2dc44)(self,1,0,reverse);
    if (def) *slot=prev;
    if (b->shots++<12) mt_note(2,m,FIELD(uint8_t,work,0x29),def!=0,shot!=0);
}

/* 4U 7163F4: size, roll, pitch, yaw, then entity translation. Animated
 * joint 0 is not equivalent: root motion would shift the cloud a second time. */
void mt_smoke_world(void *self, const float *local, float *p)
{
    void *rec=FIELD(void *,self,EN_RECORD);
    float scale=speedFactor(self),x=local[0]*scale,y=local[1]*scale,z=local[2]*scale;
    float a=(float)(FIELD(uint32_t,rec,0x58)&0xffff)*0x1.921fb6p-14f;
    float sn=sinf_gu(a),cs=cosf_gu(a),t=x*cs-y*sn;
    y=x*sn+y*cs; x=t;
    a=(float)(FIELD(uint32_t,rec,0x50)&0xffff)*0x1.921fb6p-14f;
    sn=sinf_gu(a);cs=cosf_gu(a);t=y*cs-z*sn;
    z=y*sn+z*cs;y=t;
    a=(float)(FIELD(uint32_t,rec,REC_YAW)&0xffff)*0x1.921fb6p-14f;
    sn=sinf_gu(a);cs=cosf_gu(a);
    p[0]=x*cs+z*sn+FIELD(float,rec,0x40);
    p[1]=y+FIELD(float,rec,0x44);
    p[2]=z*cs-x*sn+FIELD(float,rec,0x48);
    p[3]=0;
}

static void restore_red_smoke(void *self, void *rec, Molten *b,
                              uint32_t cat, uint32_t num, uint32_t phase)
{
    void *work=FIELD(void *,self,0xcac0);
    /* GU E23B08 retains the same state-2 snapshot as 4U 714EB4. */
    if (!work || FIELD(uint8_t,work,0x2e)!=1) return;
    uint32_t event_num=num;
    if (cat==1 && num==28) {
        /* 4U 2:28 -> 70913C(arg1=1), GU 1:28 -> E2767C.
         * Both play motion 204 and share the 142/180 smoke events with
         * attack 7:0. GU 2:28 plays motion 49; never copy the source enum. */
        if (curMotion(self)!=0x204) return;
        event_num=0;
    } else if (cat!=7) return;
    for (unsigned i=0; i<MT4_SMOKE_COUNT; ++i) {
        if (mt4_smoke[i].action!=event_num || mt4_smoke[i].phase!=phase) continue;
        if (FN(int (*)(void *,float),0xb0a30)(self,mt4_smoke[i].frame)!=1) continue;
        float p[4],local[]={mt4_smoke[i].x,mt4_smoke[i].y,mt4_smoke[i].z};
        mt_smoke_world(self,local,p);
        void *cloud=post_private_cloud(self,p,0);
        if (cloud) {
            FIELD(uint32_t,cloud,0xfec)=
                (FIELD(uint32_t,rec,REC_YAW)+mt4_smoke[i].yaw)&0xffff;
        }
    }
}

/* Only our private contact cloud reaches this path. GU still owns the cloud's
 * attack, contact processing, expiry and disposal. 4U d38704 initializes speed
 * (0,0,8), acceleration zero; c86024 copies previous position before moving. */
int mt_cloud_move_c(uint32_t *r)
{
    void *cloud=(void *)r[R0];
    void *req=cloud ? FIELD(void *,cloud,0x136c) : 0;
    if (!req || FIELD(uint32_t,req,4)!=0xbc || FIELD(uint32_t,req,8)!=0) return 0;
    void *owner=FIELD(void *,req,0xc);
    if (!owner || FIELD(uint16_t,owner,EN_ID)!=MOLTEN_TIGREX_EM_ID) return 0;
    if (FIELD(uint8_t,cloud,4)==0xfe) return 0;
    float angle=(float)(FIELD(uint32_t,cloud,0xfec)&0xffff)*0x1.921fb6p-14f;
    float dt=FIELD(float,cloud,0x1c);
    for (unsigned j=0;j<3;++j)
        FIELD(float,cloud,0x1000+4*j)=FIELD(float,cloud,0x40+4*j);
    FIELD(float,cloud,0x40)+=sinf_gu(angle)*8.0f*dt;
    FIELD(float,cloud,0x48)+=cosf_gu(angle)*8.0f*dt;
    /* 4U C860B0 refreshes attack active-time to 100 on every live update.
     * GU's static donor only loads HDS duration 99 at spawn, shorter than
     * our 240-tick cloud. Use GU's existing refresh (attack slot 0): retain
     * its hit identity/history, blast handling and native expiry cleanup. */
    FN(void (*)(void *,uint32_t),0x4a2a34)(cloud,0);
    return 0;
}

/* Original slot125 at main+E37570. Observe edges; execute native code exactly
 * once by returning zero. The two removed rock paths above are filled before
 * native execution. No setAction, phase writes or per-frame IO.
 */
int mt_native_act_c(uint32_t *r)
{
    void *self = (void *)r[R0];
    if (!self || FIELD(uint16_t, self, EN_ID) != MOLTEN_TIGREX_EM_ID) return 0;
    Molten *b = find(self);
    void *rec = FIELD(void *, self, EN_RECORD);
    if (!b || !rec) return 0;
    uint32_t cat = FIELD(uint8_t, self, 0x73e0), num = FIELD(uint8_t, self, 0x73e1);
    uint32_t phase = FIELD(uint8_t, rec, 0x1a1);
    uint32_t key=(cat<<16)|(num<<8)|phase;
    if (key!=b->last_action) {
        if (b->lines<6 && phase==0)
            mt_note(4,FIELD(uint8_t,self,0x1053),FIELD(uint8_t,self,0x1054),
                    FIELD(uint8_t,self,0x72fc),FIELD(uint8_t,self,0x72fd));
        if (b->lines<6 && phase==0)
            mt_note(6,FIELD(void *,self,0x73d8)!=0,FIELD(uint8_t,self,0x73d1),
                    FIELD(uint8_t,self,0x73d3),FIELD(uint8_t,rec,0x2c0));
        b->last_action=key;
        if (b->lines++<80 || (cat==7 && (num==58 || num==59) && b->shots<12))
            mt_note(1,cat,num,phase,curMotion(self));
    }
    restore_rocks(self, rec, b, cat, num);
    restore_red_smoke(self, rec, b, cat, num, phase);
    return 0;
}

static int smoke_index(uint32_t id)
{
    for (unsigned i=0; i<MT_SMOKE_ROWS; ++i)
        if (mt_smoke_rows[i].id==id) return (int)i;
    return -1;
}

/* Native roar shockwaves remain intact; clouds use recovered handler events. */
static int roar_smoke_event(void *self, uint32_t id)
{
    return (id == 2001 || id == 2002) && curMotion(self) == 0x20c;
}

static void *post_private_cloud(void *self, const float *p, uint32_t kind)
{
    void *mgr=*(void **)MAIN(0x1892550);
    if (!mgr) return 0;
    /* GU's actual uShellEm027_sp_21::cSetParam, not a lookalike request. */
    void *dti=(void *)MAIN(0x1893828);
    void *(*make)(void *)=(void *(*)(void *))(*(void ***)dti)[2];
    void *req=make(dti);
    if (!req) return 0;
    FIELD(uint32_t,req,4)=0xbc; FIELD(uint32_t,req,8)=kind;
    FIELD(void *,req,0xc)=self;
    FIELD(uint16_t,req,0x10)=0xffff;
    /* Disable Teostra's action-7/45-46 detonation observer. Molten's existing
     * explosion shells remain separate; no Teostra AI condition is imported. */
    FIELD(uint8_t,req,0x12)=0; FIELD(uint16_t,req,0x14)=0xffff;
    /* BC is not preloaded by E234AC. Bind the private definition only for
     * our own synchronous request. GU retains the instance before returning. */
    void **slot=(void **)((uint8_t *)mgr+0x1c+4*0xbc);
    void *previous=*slot;
    void *def=private_def(req);
    if (def) *slot=def;
    void *shell=FN(void *(*)(void *,void *,uint32_t,uint32_t),0x48c4f0)(mgr,req,0,0);
    if (def) *slot=previous;
    if (shell) for(unsigned j=0;j<4;++j) {
        FIELD(float,shell,0x40+4*j)=p[j];
        FIELD(float,shell,0x1000+4*j)=p[j];
    }
    return shell;
}

int mt_psl_gate(void *self, uint32_t id)
{
    if (!self || FIELD(uint16_t,self,EN_ID)!=MOLTEN_TIGREX_EM_ID) return 0;
    if (roar_smoke_event(self,id)) {
        return 0; /* 4U clouds now come from the handler's frame-130 event. */
    }
    if (smoke_index(id)>=0 || smoke_index(id+1200)>=0) {
        /* b0 is a bit number, not a rage value. Source slot77 unconditionally
         * enables bit 2 for Molten. Keep original PSL timings and PEL masks. */
        return 0;
    }
    const uint32_t ids=(1u<<2)|(1u<<3)|(0x3fu<<10)|(1u<<17)|(1u<<18)|(1u<<27)|(1u<<28);
    if (id>=32 || !(ids&(1u<<id))) return 0;
    void *rec=FIELD(void *,self,EN_RECORD);
    uint32_t rage=rec ? FIELD(uint8_t,rec,0x518) : 0;
    if (rage==1 || rage==2) return 0;
    return 1;
}

/* MT013's GU shells are created by GU, including their hit objects and PEL.
 * Never interpret these as an SDK WorldShellAttack or a custom particle. */
static void *private_def(void *req)
{
    if (!req) return 0;
    uint32_t id=FIELD(uint32_t,req,4);
    if (id<0xbc || id>0xbe) return 0;
    return family_def(FIELD(void *,req,12),id);
}
static void *family_def(void *owner, uint32_t id)
{
    if (!owner || !find(owner)) return 0;
    void *mgr=*(void **)MAIN(0x1851fe0);
    unsigned k=0;
    for (;mgr && k<10;k++)
        if (FN(void *(*)(void *,uint32_t),0x5ceb4)(mgr,k)==owner) break;
    if (!mgr || k==10 || FIELD(uint16_t,owner,EN_ID)!=MOLTEN_TIGREX_EM_ID) return 0;
    /* The three standalone files are outside the species FILES row.
     * Resolve the loaded ARC path and type via GU as in Shen Test-008. */
    static const uint32_t hashes[]={0x2ab1d738,0xa4e3035f,0x0e72ea4c};
    uint32_t cache=*(uint32_t *)MAIN(0x2126a64);
    if (!cache) return 0;
    uint32_t lookup=FIELD(uint32_t,*(uint32_t*)cache,0x38);
    return ((void *(*)(uint32_t,uint32_t,uint32_t,uint32_t))lookup)
        (cache,lookup,hashes[id-0xbc],0x4aa69872);
}

void molten_boundary_dispatch(uint32_t *r, uint32_t site)
{
    void *self=(void *)r[0];
    uint32_t original=mt_originals[site];
    if (site==5) {
        /* One owner for 70C88 -> 69C258. Only area_act borrows the
         * retail templates. Resolve dynamic rows after registration, never
         * use plugin load order as a species identifier. */
        uint32_t row=r[R1];
        if (row>=137 && row<255) {
            uint32_t (*index)(uint32_t)=FN(uint32_t (*)(uint32_t),0x50b64);
            uint32_t donor=0;
            if (row==index(MOLTEN_TIGREX_EM_ID)) donor=27;
            else if (row==index(0x225)) donor=31;
            if (donor) {
                uint32_t count=FIELD(uint32_t,self,0x68);
                r[R1]=donor;
                molten_boundary_call(r,original);
                mt_note(donor==27 ? 5 : 7,row,count,r[R0]!=0,
                        r[R0] ? FIELD(uint8_t,r[R0],0x15) : 0);
                return;
            }
        }
    } else if (site==2) {
        /* 3F97EC / 3FB104 / 40AF84 -> 43B4BC -> 4A24F8. Both arguments
         * are live, and GU has not consumed the instance definition yet.
         * The native setter retains this copy and releases the old one.
         * Call the native 4A1C84 setter directly. */
        void *def=private_def((void *)r[1]);
        if (def && FIELD(void *,self,0x1384)!=def)
            FN(void (*)(void *,void *),0x4a1c84)(self,def);
        if (def) {
            void *req=(void *)r[1];
            Molten *b=find(FIELD(void *,req,12));
            uint32_t id=FIELD(uint32_t,req,4),kind=FIELD(uint32_t,req,8);
            uint32_t report=b && b->shells++<18;
            molten_boundary_call(r,original);
            if (report) mt_note(3,id,kind,r[0],0);
            return;
        }
    } else if (site==4) {
        mt_cloud_move_c(r);
    } else if (self && FIELD(uint16_t,self,EN_ID)==MOLTEN_TIGREX_EM_ID) {
        if (site==0) mt_native_act_c(r);
        /* 6F634 applies the last parts mask. 6F638 loads self, 6F63C calls 723D4. */
        if (site==1) { uint32_t frame[6]={[R4]=r[0]}; mt_parts_post(frame); }
        /* Site 3 arrives only through the private +0x12C slot. */
        if (site==3 && r[2] && r[3]<32 &&
            FIELD(uint32_t,r[2],0x44+4*r[3])==4 &&
            mt_psl_gate(self,FIELD(uint16_t,r[2],4+2*r[3]))) {
            /* Preserve the original 70040 output before the no-post return. */
            void *out=*(void **)r[13];
            if (out) FIELD(uint32_t,out,8)=1;
            r[0]=0;
            return;
        }
    }
    molten_boundary_call(r,original);
}
