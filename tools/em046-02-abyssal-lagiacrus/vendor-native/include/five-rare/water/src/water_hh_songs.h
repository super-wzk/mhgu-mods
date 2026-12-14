#ifndef WATER_HH_SONGS_H
#define WATER_HH_SONGS_H
#include "water_hh_song_rules.h"
enum {WATER_HH_SONG_MARKER=0x200,WATER_HH_SONG_SCRATCH=1536};

/* GU29E0C4 owns countdown/expiry; GU2A3FDC owns effective flags, including
 * self improvement. Source frames are30Hz and native countdown is60Hz. */
#ifdef WATER_HH_PRODUCER_CHECKS
static bool water_hh_song_produce(uint32_t actor,const WaterHhSongProducer *p,
                                  unsigned maestro,unsigned heal,uint32_t *result) {
    uint32_t record=scratch+WATER_HH_SONG_SCRATCH;
    if(p->kind==4) {
        *(uint8_t*)(GB+record+16)=(uint8_t)heal;
        return invoke(0x2afcbc,actor,maestro,p->effect,record+16,result);
    }
    for(unsigned i=0;i<4;i++)
        *(uint16_t*)(GB+record+8+i*2)=(uint16_t)(water_hh_durations[p->duration][i]*2);
    uint32_t args[]={actor,record,maestro,p->effect,p->mask,p->slot,p->strength};
    uint32_t rva=p->kind==1?0x2af954:p->kind==2?0x2afac8:0x2afd80;
    float cap=f32(actor+0x2a70+p->slot*4);
    bool ok=call(MAIN+rva,args,p->kind==2?7:6,NULL,0,result);
    /* JP96 health producer leaves its cap untouched on first application.
     * Native GU writes a cap there. Retain the source result without adding
     * a second timer, HP multiplier, or private stat consumer. */
    if(ok && p->kind==3 && !*result)putf(actor+0x2a70+p->slot*4,cap);
    return ok;
}

/* Encoded recipes preserve the source high/low heal result on reception.
 * 0x200 distinguishes source semantics from a GU land performance; the native
 * transport masks recipes with0x7f and preserves the entire uint16 payload. */
static bool water_hh_song_apply(uint32_t actor,unsigned encoded) {
    unsigned recipe=encoded&127;if(recipe>=75)return false;
    unsigned effect=water_hh_effects[recipe],maestro=(encoded>>8)&1;
    uint32_t result=0;
    if(effect==41) {
        /* Native sonic producer enqueues the actual sonic engine action. */
        return invoke(0x2aff84,actor,encoded&~WATER_HH_SONG_MARKER,0,0,&result);
    }
    if(effect==3 || effect==4) {
        /* Native2B0264/2B02EC: defense-down is actor state, not
         * weapon-specific storage (3325..332C are horn notes). */
        if(f32(actor+0x28c8)>0 || f32(actor+0x28cc)>0)
            return invoke(0x2f54e0,actor,0,0,0,&result);
    }
    for(unsigned i=0;i<2;i++) {
        const WaterHhSongProducer *p=&water_hh_producers[effect][i];
        if(!p->kind)continue;
        if(!water_hh_song_produce(actor,p,maestro,(encoded&128)?1:2,&result))return false;
    }
    return invoke(0x2a3fdc,actor,0,0,0,&result);
}

#endif
/* Preserve GU recipient-specific dispatch, HUD, instant effects and native
 * rebuild ownership. Only marked JP96 performances borrow source durations. */
static unsigned hh_song_scope;
static void water_hh_song_duration_hook(Cpu *c) {
    unsigned index=c->r[1];original(c,MAIN+0x13f2b0);
    if(!hh_song_scope || index>=52 || !c->r[0])return;
    uint32_t record=scratch+WATER_HH_SONG_SCRATCH;
    memcpy((void*)(GB+record),(void*)(GB+c->r[0]),8);
    for(unsigned i=0;i<4;i++)
        *(uint16_t*)(GB+record+8+i*2)=(uint16_t)(water_hh_durations[index][i]*2);
    c->r[0]=record;
}
static void water_hh_song_health_hook(Cpu *c) {
    bool source=hh_song_scope!=0;
    uint32_t actor=c->r[0],slot=u32(c->r[13]+4);
    float cap=source?f32(actor+0x2a70+slot*4):0;
    original(c,MAIN+0x2afd80);
    if(source && !c->r[0])putf(actor+0x2a70+slot*4,cap);
}
static void water_hh_song_dispatch(Cpu *c,uint32_t rva) {
    unsigned recipe=c->r[1]&127;
    bool source=(c->r[1]&WATER_HH_SONG_MARKER) && recipe<75;
#ifdef WATER_HH_SONG_PRESENT
    /* JP28D8264..82B8 presents the recipient before its effect switch.
     * Sonic41 has its separate native engine action. */
    if(source && rva==0x2aff84)WATER_HH_SONG_PRESENT(c,c->r[0],water_hh_effects[recipe]);
#endif
    if(source)hh_song_scope++;
    original(c,MAIN+rva);
    if(source)hh_song_scope--;
}
static void water_hh_song_receive_hook(Cpu *c){water_hh_song_dispatch(c,0x2aff84);}
static void water_hh_song_npc_hook(Cpu *c){water_hh_song_dispatch(c,0x112a030);}

static bool water_hh_song_commit(unsigned recipe) {
    if(recipe>=75)return false;
    uint32_t record=scratch+1556,r=0;
    *(uint16_t*)(GB+record)=(uint16_t)(WATER_HH_SONG_MARKER|recipe);
    /* Native horn submission owns skill/RNG once, recipient selection,
     * local companions and channel17. Receivers consume the encoded result;
     * animation replication must never replay this commit. */
    return invoke(0x11c9ab8,s.actor,record,0xffff,1,&r);
}
#endif
