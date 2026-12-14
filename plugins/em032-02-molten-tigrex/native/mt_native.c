#include "ActionState.h"
extern void *part_rock(void*,uint32_t,uint32_t,uint32_t);
#include <stdint.h>
#include "game.h"
#include "Steam.inc"
#include "mt4_events.h"

#define MOLTEN_TIGREX_EM_ID 0x220
uint32_t g_main_base, mt_originals[6];
extern void mt_note(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern void molten_boundary_call(uint32_t *frame, uint32_t target);

enum { R0, R1, R2, R3, R4, R5, R12, LR };
typedef struct {
    void *self;
    ClState *state;
    uint32_t generation, cut, material_state, last_action, lines, shots, shells;
} Molten;
enum { MT_SLOTS = 10 };
static Molten instances[MT_SLOTS];
static uint32_t generation;

static Molten *find(void *self)
{
    for (unsigned i = 0; i < MT_SLOTS; ++i)
        if (instances[i].self == self) return &instances[i];
    return 0;
}

void mt_created(uint32_t actor)
{
    void *self=(void *)actor;
    Molten *b=find(self);
    if (!b) {
        for (unsigned i = 0; i < MT_SLOTS; ++i)
            if (!instances[i].self) { b = &instances[i]; break; }
    }
    if (!b) {
        /* Only compare addresses. Missing actors may have retired, so don't
         * dereference their records. Never evict a current roster member. */
        void *mgr = *(void **)MAIN(0x1851fe0);
        if (!mgr) return;
        uint32_t live = 0;
        for (unsigned k=0;k<MT_SLOTS;k++) {
            void *owner=FN(void *(*)(void *,uint32_t),0x5ceb4)(mgr,k);
            if (!owner) continue;
            for (unsigned j=0;j<MT_SLOTS;j++)
                if (instances[j].self==owner) live |= 1u<<j;
        }
        for (unsigned j=0;j<MT_SLOTS;j++)
            if (!(live & (1u<<j)) && (!b || instances[j].generation<b->generation))
                b=&instances[j];
        if (!b) return;
    }
    b->self = self; b->state=cl_lookup(actor); b->generation = ++generation;
    b->cut=0; b->material_state=b->last_action=~0u;
    b->lines=b->shots=b->shells=0;
}

__attribute__((noinline)) void mt_parts_post(void *self)
{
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
    void *work = b->state->motion;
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
void *mt_shell(void *,void *,uint32_t,uint32_t);
static void *post_private_cloud(void *self, const float *p, uint32_t kind);

/* MT-002: ActionPlan dispatches 7:58 -> E2D8E8(param=4), 7:59 ->
 * E3196C(param=2). Both retained special branches calculate aim but skip
 * every rock post, unlike their common branches. Restore ONLY those two
 * omissions, using recovered 4U special event times and local part_rock.
 * No action/phase/timer writes: original GU still runs the entire handler.
 * 4U 709C18 / 70D944 post one aimed rock, not the ordinary three-shot fan.
 */
static void restore_rocks(void *self, void *rec, Molten *b, uint32_t cat, uint32_t num)
{
    if (cat != 7 || (num != 58 && num != 59) ||
        FIELD(uint8_t, self, 0xb5f5) != 2 || FIELD(uint8_t, rec, 0x1a1) != 1)
        return;
    void *work = b->state->motion;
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
    /* The same private constructor handles ordinary and special rock posts. */
    void *shot=part_rock(self,1,0,reverse);
    if (b->shots++<12) mt_note(2,m,FIELD(uint8_t,work,0x29),b->state->rock_id==0xbd,shot!=0);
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
    void *work=b->state->motion;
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

/* Only retain identities. GU owns both pointers. 48C6C8 uses 144 stable
 * manager entries; never chase the previous shell unless it still occupies
 * that entry. A new birth at the same address must not inherit the old cloud. */
typedef struct {
    void *shell,*request;
    U owner, generation;
} ContactCloud;
static ContactCloud contacts[144];

__attribute__((noinline)) static void *track_cloud(void *mgr,void *shell,void *req,void *owner)
{
    if (!shell || FIELD(U,req,4)!=0xbc || FIELD(U,req,8)!=0) return shell;
    ClState *s=cl_lookup((U)owner);
    if (!s) return shell;
    for (U i=0;i<144;i++) {
        if (FIELD(void*,mgr,0x6d8c+4*i)!=shell) continue;
        contacts[i]=(ContactCloud){shell,req,s->actor,s->generation};
        break;
    }
    return shell;
}

/* Run from SDK actor simulation, after producing this frame's BC requests.
 * C07640 computes the shell group's delta, not the shooter's action delta.
 * Reuse its two inputs and scheduler gates; +1c on a new shell is still
 * the constructor default until GU dispatches that group. Never invoke the
 * shell update here: GU runs 40B428 -> E1E90C exactly once, including expiry. */
__attribute__((noinline)) void mt_clouds(ClState *s)
{
    void *mgr=*(void**)MAIN(0x1892550);
    void *scene=**(void***)MAIN(0x1838d2c);
    void *clock=**(void***)MAIN(0x1838d84);
    if (!mgr || !scene || !clock || (!FIELD(U,clock,0x60) && FIELD(B,clock,0x64))) return;
    for (U i=0;i<144;i++) {
        ContactCloud *c=contacts+i;
        if (c->owner!=s->actor || c->generation!=s->generation) continue;
        void *shell=FIELD(void*,mgr,0x6d8c+4*i);
        if (shell!=c->shell || ((FIELD(U,shell,12)&7)-1u)>=2 ||
            FIELD(void*,shell,0x136c)!=c->request || FIELD(B,shell,4)!=1) {
            c->owner=0;
            continue;
        }
        void *req=c->request;
        if (FIELD(U,req,12)!=s->actor || FIELD(U,req,4)!=0xbc || FIELD(U,req,8)!=0) {
            c->owner=0;
            continue;
        }
        U flags=FIELD(U,shell,12);
        U group=(flags>>3)&127;
        U row=24*group;
        if ((flags&0x400) || (FIELD(B,scene,row+0x24)&2) ||
            (FIELD(U,shell,0x20)&~FIELD(U,scene,0xd28)) ||
            (FIELD(U,shell,0x24)&~FIELD(U,scene,0xd2c))) continue;
        float dt=FIELD(float,clock,0x68)*FIELD(float,scene,row+0x30);
        float angle=(float)(FIELD(U,shell,0xfec)&0xffff)*0x1.921fb6p-14f;
        // 4U D38704 / C86024: speed 8, zero acceleration, one prior position.
        for (U j=0;j<3;j++) FIELD(float,shell,0x1000+4*j)=FIELD(float,shell,0x40+4*j);
        FIELD(float,shell,0x40)+=sinf_gu(angle)*8.0f*dt;
        FIELD(float,shell,0x48)+=cosf_gu(angle)*8.0f*dt;
        // 4U C860B0. Refresh slot 0 without discarding hit history.
        FN(void (*)(void *,U),0x4a2a34)(shell,0);
    }
}

/* Original slot125 at main+E37570. Observe edges; execute native code exactly
 * once by returning zero. The two removed rock paths above are filled before
 * native execution. No setAction, phase writes or per-frame IO.
 */
void mt_events(uint32_t actor)
{
    void *self=(void *)actor;
    Molten *b = find(self);
    void *rec = FIELD(void *, self, EN_RECORD);
    if (!b || !rec) return;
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
    /* Only the owner creates contact clouds and rocks. No events on guests, in hit-stop or during death. */
    if (!FIELD(uint8_t,self,0x7420) || FIELD(int32_t,rec,0x370)<=0 ||
        !(FIELD(float,self,0x1c)>0)) return;
    restore_rocks(self, rec, b, cat, num);
    restore_red_smoke(self, rec, b, cat, num, phase);
    return;
}

/* GU 53B7E0 constructs the request, including area, argument five and
 * node context. Keep GU 70028 -> slot 78 selecting bank +B624, list 1.
 * Only seven non-claw events remain here. GU owns all claw events. */
__attribute__((noinline)) void mt_steam(void *a)
{
    void *rec=FIELD(void *,a,EN_RECORD);
    if (!rec || !(FIELD(float,a,0x1c)>0)) return;
    uint8_t rage=FIELD(uint8_t,rec,0x518);
    if (rage!=1 && rage!=2) return;
    U motion=curMotion(a);
    unsigned lo=0,hi=sizeof steam/sizeof *steam;
    while (lo<hi) {
        unsigned mid=(lo+hi)/2;
        if (steam[mid].motion<motion) lo=mid+1; else hi=mid;
    }
    for (unsigned i=lo;i<sizeof steam/sizeof *steam && steam[i].motion==motion;i++) {
        const struct SteamEdge *e=&steam[i];
        if (FN(int (*)(void *,float),0xb0a30)(a,(float)e->frame)==1)
            FN(U (*)(U,void *,U,const U*,U,U),0x53b7e0)(0,a,1,steam_headers[e->table],e->bit,0);
    }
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
    void *shell=mt_shell(mgr,req,0,0);
    if (shell) for(unsigned j=0;j<4;++j) {
        FIELD(float,shell,0x40+4*j)=p[j];
        FIELD(float,shell,0x1000+4*j)=p[j];
    }
    return shell;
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

/* GU 48C4F0's allocation contract, scoped to the 13 local action call sites
 * and the explicit cloud request. The only changed input is the definition:
 * retain it directly instead of publishing a replacement to the manager.
 * GU retains the initialized shell, its contacts, particles and destruction. */
static U virtual_at(void *p,U off) { return FIELD(U,*(void**)p,off); }
__attribute__((noinline)) void *mt_shell(void *mgr,void *req,U flags,U extra)
{
    if (!req) return 0;
    U id=FIELD(U,req,4);
    void *owner=FIELD(void*,req,12);
    if (!owner || id<0xbc || id>0xbe || !find(owner))
        return FN(void*(*)(void*,void*,U,U),0x48c4f0)(mgr,req,flags,extra);
    if (((FIELD(U,owner,12)&7)-1u)>=2) goto reject;
    void *definition=family_def(owner,id);
    if (!definition) {
        void *fallback=FN(void*(*)(void*,void*,U,U),0x48c4f0)(mgr,req,flags,extra);
        return track_cloud(mgr,fallback,req,owner);
    }
    U occupied=0;
    for (U i=0;i<144;i++) {
        void *it=FIELD(void*,mgr,0x6d8c+4*i);
        if (it && ((FIELD(U,it,12)&7)-1u)<2) occupied++;
    }
    if (occupied==144) goto reject;
    void **row=*(void ***)MAIN(0x183d854)+3*id;
    void *(*type)(void*)=(void*(*)(void*))virtual_at(req,0x14);
    type(req); /* GU 48C5A8 and 48C5B8 both dispatch. */
    {
        void *desc=((void*(*)(void*))virtual_at(req,0x14))(req);
        if (FIELD(U,desc,0x1c)!=FIELD(U,row[1],0x1c)) goto reject;
    }
    FN(void(*)(void*),0x887648)(definition);
    void *dti=row[0];
    void *shell=((void*(*)(void*))virtual_at(dti,8))(dti);
    if (shell) FN(void(*)(void*,void*),0x4a1c84)(shell,definition);
    FN(void(*)(void*),0x887660)(definition);
    if (!shell) return 0;
    int ok=((int(*)(void*,void*))virtual_at(shell,0x13c))(shell,req);
    if (ok!=1) return 0;
    void *scene=**(void ***)MAIN(0x1838d2c);
    FN(void(*)(void*,U,void*,U,U,U),0xc067ec)(scene,18|(flags&1),shell,0,0,0);
    FN(void(*)(void*,void*),0x48c6c8)(mgr,shell);
    return track_cloud(mgr,shell,req,owner);
reject:
    ((void(*)(void*))virtual_at(req,4))(req);
    return 0;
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
    }
    molten_boundary_call(r,original);
}
