/* WR04: Dire Miralis (0x050D) CommonLarge binding + private EMC VM.
 * The SDK allocates a cloned uFestaEnemy (CommonLarge, 0x1734D44) vtable for 050D.
 * 12 private CL slots (0, 1, 6, 49, 118, 119, 125, 129, 132, 161, 247, 264);
 * slots 5 and 133 remain SDK-owned; slots 79 (0xCA22C) and 130 (0x6BF20 bx lr)
 * use CL native implementations directly. Shell vtable (0x17CBB6C) stays separate. */
extern int32_t water_content_register_shared(uint32_t role, uint32_t layer, GuestFn fn);
extern GuestFn water_content_shared_next_tramp(uint32_t role, uint32_t layer);
enum {
    DIRE_CL_VT    = 0x1734d44u,
    DIRE_HOST_VT  = 0x17acaf4u,
    DIRE_CL_DTOR0 = 0x00c9d98u,
    DIRE_CL_DTOR1 = 0x00c9e80u,
    DIRE_CL_CARVE = 0x00ac6c4u,
};
static unsigned dire_saved_dtor[2];
static unsigned dire_destroying_actor;
static bool dire_quest(void) {
    unsigned live=read32(MAIN+0x188ad90),desc=live?read32(live+164):0;
    unsigned stage=read32(MAIN+0x188ca48);
    return desc && read32(desc+8)==10011584 && u8(desc+16)==55 && stage && u8(stage+0x48)==16;
}
bool dire_music_active(void){return dire_quest();}
static void resume_at(Cpu *c,unsigned pc){memcpy(c->pad,&pc,4);}
static void dire_frame_call(Cpu *c) {
    unsigned a=c->r[4];c->r[0]=a;c->r[14]=MAIN+0xad98c;
    /* A non-owner tail-enters the SDK with the real BL return address. */
    if(!managed(a)){resume_at(c,MAIN+0xadb3c);return;}
    frame_hook(c);
}
/* 9A828's SDK prologue has consumed its pending topple before this point.
 * Its original trampoline has pushed six words and reserved another eight. */
__attribute__((naked)) static void incoming_return(void) {
    __asm__ volatile("add sp,sp,#8\npop {r4-r7,r11,pc}\n");
}
static void dire_incoming_site(Cpu *c) {
    if(runtime_incoming_active && c->r[0]==engine.native.actor) {
        runtime_incoming_event=read16(engine.native.record+0x3ae);
        runtime_incoming_part=u8(engine.native.record+0x3b2);
        runtime_incoming_captured=true;c->r[0]=0;
        resume_at(c,(uintptr_t)incoming_return);
    } else {
        c->r[4]=c->r[0];c->r[0]=0x1428;resume_at(c,MAIN+0x9a838);
    }
}
void dire_camera(unsigned camera,unsigned reset) {
    if(!dm.actor || !bootstrap.complete || !runtime_intro_active())return;
    Cpu frame={0};unsigned stack[544];
    frame.r[0]=camera;frame.r[13]=(uintptr_t)&stack[512];
    if(reset)runtime_intro_reset_hook(&frame);else runtime_intro_camera_hook(&frame);
}
bool dire_script_request(unsigned actor,unsigned group,unsigned slot) {
    if(!runtime_script_scope(actor) || !engine.interpreting || runtime_death_native ||
       !bootstrap.complete || !u8(actor+0x7420) || !dire_emc_action(group,slot))return false;
    if(engine.actor->update.flow.category==11 || engine.actor->update.flow.category==14)return true;
    /* Block GU 0x76154 only when the source admission actually accepted the request. */
    unsigned disposition=DIRE_ADMISSION_REJECTED;
    if(!dire_combat_owner_request(engine.actor,group,slot,0,&disposition) ||
       !dire_engine_owner_publish(&engine,true)) {
        runtime_execution.callback_failed=true;
        return false;
    }
    return disposition==DIRE_ADMISSION_ACCEPTED;
}
/* ABA9C binds the real Parts[index] and rank hagi group, including the
 * native skill increment. Keep all three independent of the generic
 * record+5D38, which A1A00 can retire immediately. */
static struct { int handle; unsigned object; } carved[3];
static unsigned carve_manager(void){return read32(MAIN+0x1889ec0);}
static unsigned carve_object(int h) {
    unsigned m=carve_manager();
    return m && h!=-1 ? ((unsigned(*)(unsigned,int))(MAIN+0x31b16c))(m,h):0;
}
static void release_carves(void) {
    for(unsigned i=0;i<3;i++){
        if(carved[i].object && carve_object(carved[i].handle)==carved[i].object)
            ((void(*)(unsigned,unsigned))(MAIN+0xac824))(dm.actor,carved[i].object);
        carved[i].object=0;carved[i].handle=-1;
    }
}
extern int dire_carve_surface(const float *,float *);
static void carve_points(unsigned a) {
    if(!runtime_death_native || !dm.actor || a!=dm.actor || !dire_quest())return;
    unsigned parts=read32(a+0x75f0);
    if(!parts || u8(parts+0x8e)<3)return;
    for(unsigned i=0;i<3;i++) {
        if(carved[i].handle!=-1)continue;
        unsigned row=read32(parts+0x6c)+12*i;
        if(u8(row)!=0 || u8(row+1)!=3)continue;
        /* C1708 takes the logical Parts bone, just as ABB7C/ABBB0 do.
         * Select the native placement flag before it registers the object. */
        float point[4],floor=0;
        ((void(*)(unsigned,unsigned,float*))(MAIN+0xc1708))(a,u8(row+9),point);
        int surface=dire_carve_surface(point,&floor);
        bool water=surface<0 ? resident.actor.update.flow.battle.phase.mode==2 : surface==0;
        int handle=((int(*)(unsigned,unsigned,unsigned,unsigned))(MAIN+0xaba9c))(a,i,water?0:1,0);
        if(handle==-1)continue;
        carved[i].handle=handle;
        carved[i].object=carve_object(handle);
        /* Unknown terrain retains ABA9C's native position, including
         * record+5B4 on land. Never substitute the actor origin. */
        if(surface==1 && carved[i].object) {
            memcpy(point,(void*)(carved[i].object+4),12);
            point[1]=floor;
            ((void(*)(unsigned,int,float*))(MAIN+0xac7d0))(a,handle,point);
        }
        init_log("[Dire] carve index=%u handle=%d object=%x water=%u\n",i,handle,carved[i].object,water);
    }
}
static void carve_callback(unsigned a){carve_points(a);}
static void destroy_bound(Cpu *c){
    unsigned actor=c->r[0],slot=c->pc==dire_free_stub?1u:0u;
    unsigned dtor=dire_saved_dtor[slot];
    if(!dtor)dtor=MAIN+(slot?DIRE_CL_DTOR1:DIRE_CL_DTOR0);
    if(dire_destroying_actor==actor){
        forward_original(c,dtor);
        return;
    }
    unsigned prev=dire_destroying_actor;
    dire_destroying_actor=actor;
    if(actor==bound_actor){
        release_carves();
        bound_actor=0;
        destroy_hook(c);
        dire_drop_bank();
    }
    forward_original(c,dtor);
    dire_destroying_actor=prev;
}
static void shell_delete(Cpu *c){
    unsigned a=c->r[0],addr=c->pc==shell_drop_stub?0x3fb0a4:0xeadf98;
    runtime_shell001_delete_hook(c);
    put32(a,MAIN+0x17cbb6c);
    forward_original(c,MAIN+addr);
}
static void shell_binding(Cpu *c){
    unsigned a=c->r[0];
    bool own=c->r[14]==MAIN+0x48c630 && runtime_shell001_factory.pending &&
        c->r[6]==runtime_shell001_factory.pending && c->r[1]==runtime_shell001_resource &&
        read32(a)==MAIN+0x17cbb6c;
    forward_original(c,MAIN+0x4a1c84);
    if(own)put32(a,(uintptr_t)(shell_methods+2));
}
unsigned dire_shell_root(unsigned actor,unsigned request){
    return actor && actor==dm.actor && request==runtime_shell001_factory.pending ?
        runtime_shell001_resource:0;
}
typedef struct {
    unsigned status;
    unsigned root;
} DireShellResult;
void dire_shell_provider(unsigned actor, unsigned family, unsigned request, DireShellResult *out) {
    out->status = 0u;
    out->root = 0u;
    if (!actor || family != 231u) return;
    unsigned root = dire_shell_root(actor, request);
    if (root) {
        out->status = 2u;
        out->root = root;
    }
}
static void forward_original(Cpu *c,unsigned pc){
    for(unsigned i=0;i<sizeof shared_sites/sizeof *shared_sites;i++)
        if(pc==MAIN+shared_sites[i].rva){shared_sites[i].previous(c);return;}
    original(c,pc);
}
extern bool dire_ballista_loading(void);
static void gun_lookup(Cpu *c,unsigned file,unsigned ret){
    if(!c->r[1] && dire_ballista_loading())c->r[1]=file;
    c->r[0]=c->r[5];c->r[14]=MAIN+ret;
    resume_at(c,MAIN+0x152960);
}
static void gun_base(Cpu *c){gun_lookup(c,0xd41f,0x494190);}
static void gun_child(Cpu *c){gun_lookup(c,0xd420,0x494298);}
#include "dire_sites.inc"
static bool dire_cl_vtable_preflight(void) {
    if(read32(MAIN+DIRE_CL_VT)!=MAIN+DIRE_CL_DTOR0 ||
       read32(MAIN+DIRE_CL_VT+4u)!=MAIN+DIRE_CL_DTOR1 ||
       read32(MAIN+DIRE_CL_VT+264u*4u)!=MAIN+DIRE_CL_CARVE) {
        init_log("[Dire] CL base vtable dtor/carve mismatch\n");
        return false;
    }
    for(unsigned i=0;i<sizeof methods/sizeof *methods;i++) {
        if(read32(MAIN+DIRE_CL_VT+methods[i].offset)!=MAIN+methods[i].rva) {
            init_log("[Dire] CL base vtable slot +%x mismatch\n",methods[i].offset);
            return false;
        }
    }
    return true;
}
bool dire_bind_actor(unsigned a) {
    unsigned *table=(unsigned*)read32(a);
    if(!table || (uintptr_t)table==MAIN+DIRE_CL_VT || (uintptr_t)table==MAIN+DIRE_HOST_VT ||
       read16(a+0xb5f0)!=0x50d)return false;
    if(bound_actor && bound_actor!=a)return false;
    if(table[0]==dire_drop_stub){
        if(table[1]!=dire_free_stub || table[264]!=(uintptr_t)carve_callback)return false;
        for(unsigned i=0;i<sizeof methods/sizeof *methods;i++)
            if(!methods[i].stub || table[methods[i].offset/4]!=methods[i].stub)return false;
    } else {
        if(table[0]!=MAIN+DIRE_CL_DTOR0 || table[1]!=MAIN+DIRE_CL_DTOR1 ||
           table[264]!=MAIN+DIRE_CL_CARVE)return false;
        for(unsigned i=0;i<sizeof methods/sizeof *methods;i++)
            if(!methods[i].stub || table[methods[i].offset/4]!=MAIN+methods[i].rva)return false;
        dire_saved_dtor[0]=table[0];
        dire_saved_dtor[1]=table[1];
        for(unsigned i=0;i<sizeof methods/sizeof *methods;i++)
            table[methods[i].offset/4]=methods[i].stub;
        table[0]=dire_drop_stub;table[1]=dire_free_stub;table[264]=(uintptr_t)carve_callback;
    }
    if(!bound_actor)release_carves();
    bound_actor=a;
    return true;
}
bool dire_install(void) {
    init_log=mhgu_guest_log;original=mhgu_guest_original;lookup=mhgu_guest_lookup;
    reg_hle=mhgu_guest_register;
    if(!dire_cl_vtable_preflight())return false;
    if(!dire_runtime_register())return false;
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++){
        unsigned pc=MAIN+sites[i].rva;
        if(read32(pc)!=sites[i].first || read32(pc+4)!=sites[i].second){
            init_log("[Dire] occupied +%x\n",sites[i].rva);return false;
        }
    }
    for(unsigned i=0;i<sizeof methods/sizeof *methods;i++)
        if(!(methods[i].stub=reg_hle("dire_virtual",methods[i].fn)))return false;
    dire_drop_stub=reg_hle("dire_drop",destroy_bound);
    dire_free_stub=reg_hle("dire_free",destroy_bound);
    shell_drop_stub=reg_hle("dire_shell_drop",shell_delete);
    shell_free_stub=reg_hle("dire_shell_free",shell_delete);
    memcpy(shell_methods,(void*)(MAIN+0x17cbb6c-8),sizeof shell_methods);
    unsigned *vt=shell_methods+2;
    vt[0]=shell_drop_stub;vt[1]=shell_free_stub;
    vt[0x13c/4]=reg_hle("dire_shell_init",runtime_shell001_init_hook);
    vt[9]=reg_hle("dire_shell_move",runtime_shell001_update_hook);
    vt[11]=reg_hle("dire_shell_contact",runtime_shell_contact_hook);
    vt[0x148/4]=reg_hle("dire_shell_cancel",runtime_shell001_cancel_hook);
    if(!vt[0x148/4])return false;
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++){
        unsigned pc=MAIN+sites[i].rva,stub=reg_hle("dire",sites[i].fn);
        if(!stub)return false;
        if(sites[i].mid){
            if(forge_hook_create((void*)pc,(void*)stub,NULL).target!=pc)return false;
        }else if(!mhgu_guest_set(pc,stub))return false;
    }
    for(unsigned i=0;i<sizeof shared_sites/sizeof *shared_sites;i++){
        int role = -1;
        switch (shared_sites[i].rva) {
        case 0x0149c0u: role = 0;  break;
        case 0x022350u: role = 1;  break;
        case 0x04201cu: role = 2;  break;
        case 0x082ddcu: role = 4;  break;
        case 0x0862ccu: role = 5;  break;
        case 0x0afda4u: role = 7;  break;
        case 0x0c46c8u: role = 9;  break;
        case 0x29b8e8u: role = 10; break;
        case 0x4d74f8u: role = 12; break;
        case 0x4a1c84u: role = 13; break;
        default: break;
        }
        if (role < 0 || water_content_register_shared((uint32_t)role, 0u, shared_sites[i].fn) != 0) {
            init_log("[Dire] shared role registration failed +%x\n", shared_sites[i].rva);
            return false;
        }
        shared_sites[i].previous = water_content_shared_next_tramp((uint32_t)role, 0u);
        if (!shared_sites[i].previous) {
            init_log("[Dire] missing shared next +%x\n", shared_sites[i].rva);
            return false;
        }
    }
    return true;
}

/* The SDK owns vtable[133]. EMC 0x6f only consumes the selector and r0 result. */
int32_t dire_emc_query(uint32_t actor, uint32_t selector) {
    if (!managed(actor)) return 0;
    Cpu frame = {0};
    frame.r[0] = actor;
    frame.r[1] = selector;
    query_hook(&frame);
    return (int32_t)frame.r[0];
}
