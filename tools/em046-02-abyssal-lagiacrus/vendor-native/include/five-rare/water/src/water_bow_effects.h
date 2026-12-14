/* JP96 charge registry8/9 and286C6D4 selectors. Native uCoord follows the
 * actual actor Ref/joint; no fake matrix virtual or permanent scratch owner. */
#include "../build/weapon-bow/effects/water_bow_effect_data.h"
#include "../build/weapon-bow/effects/source_palette.h"
typedef struct WaterBowEffect {
    struct WaterBowEffect *next;
    uint32_t actor,unit,colour;
    unsigned selector,tag;
} WaterBowEffect;
static WaterBowEffect *bow_effects;
static uint32_t bow_fx_bank;
static bool bow_fx_failure_reported;
static bool water_bow_fx_failure(uint32_t actor,const char *stage,unsigned index) {
    if(!bow_fx_failure_reported && bow_failure_log) {
        bow_fx_failure_reported=true;
        bow_failure_log("[WaterBow-r2-fx-continuity] effect-unavailable stage=%s index=%u actor=%08x manager=%08x bank=%08x coord-manager=%08x; source charge continues, visual not confirmed\n",
            stage,index,actor,read32(MAIN+0x188a0d4),bow_fx_bank,read32(MAIN+0x2126f48));
    }
    return false;
}
static void water_bow_fx_prewarm(void) {
    if(!bow_fx_bank)bow_fx_bank=water_bow_audio_load(MAIN+0x1889fdc,"water\\bowfx\\bank");
}
static void water_bow_fx_stop(uint32_t actor,unsigned tag) {
    WaterBowEffect **link=&bow_effects;
    while(*link) {
        WaterBowEffect *e=*link;
        if((!actor || actor==e->actor) && (!tag || tag==e->tag)) {
            uint32_t unit=e->unit,r=0;*link=e->next;free(e);
            invoke(0x32a400,unit,1,0,0,&r);
        } else link=&e->next;
    }
}
static void water_bow_fx_cleanup_hook(Cpu *c) {
    WaterBowEffect **link=&bow_effects;
    while(*link) {
        WaterBowEffect *e=*link;
        if(e->unit==c->r[0]){*link=e->next;free(e);return;}
        link=&e->next;
    }
}
static void water_bow_fx_colour_hook(Cpu *c) {
    uint32_t child=c->r[0],parent=read32(child+528);
    for(WaterBowEffect *e=bow_effects;e;e=e->next)if(e->unit==parent && e->colour) {
        put32(child+724,e->colour);*(uint8_t*)(GB+child+695)=0;
        *(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;return;
    }
}
static bool water_bow_fx_spawn_coord(uint32_t actor,unsigned index,unsigned selector,unsigned tag,
        unsigned joint,float offset,float scale,uint32_t colour,
        const float *position,const float *rotation,const float *dimensions) {
    water_bow_fx_prewarm();
    uint32_t manager=read32(MAIN+0x188a0d4),parent=0,handle=0,unit=0,r=0;
    uint32_t fn=position?0:read32(read32(actor)+0x130);
    if(!manager || !bow_fx_bank || !read32(MAIN+0x2126f48))
        return water_bow_fx_failure(actor,"resource-managers",index);
    if(!position && (!fn || !call(fn,&actor,1,NULL,0,&parent) || !parent))
        return water_bow_fx_failure(actor,"parent-ref",index);
    WaterBowEffect *e=calloc(1,sizeof *e);
    if(!e)return water_bow_fx_failure(actor,"host-allocation",index);
    uint32_t proof=scratch+704;
    if(!invoke(0x40b10,proof,0,0,0,&r)){free(e);return water_bow_fx_failure(actor,"coord-constructor",index);}
    /* Existing LS parent/joint uCoord contract, with source local offset and
     * XYZ scale. GU's completed joint resolver supplies all three axes. */
    if(position) {
        put32(proof+0x14,3|0x40000000u);memcpy((void*)(GB+proof+0x20),position,12);
        if(rotation)memcpy((void*)(GB+proof+0x30),rotation,12);
    } else {
        put32(proof+0x14,5|0x40000000u);put32(proof+0x1c,2);put32(proof+0xd0,parent);
        *(uint16_t*)(GB+proof+0x50)=(uint16_t)joint;putf(proof+0x20,offset);
    }
    for(unsigned i=0;i<3;i++)putf(proof+0x40+4*i,dimensions?dimensions[i]:scale);
    if(!invoke(0x3268d8,manager,bow_fx_bank,0,0,&handle) || !handle){free(e);return water_bow_fx_failure(actor,"bank-registration",index);}
    uint32_t id=read32(handle+4);bool ok=false;
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);
        /* 3267D0 searches record+0x50 for an ID, then resolves its slot.
         * Selector slots are not IDs (the first private record has ID1). */
        uint32_t args[]={manager,unit,id,2,water_bow_effect_record_ids[index],proof+16};
        *e=(WaterBowEffect){.next=bow_effects,.actor=actor,.unit=unit,.colour=colour,.selector=selector,.tag=tag};
        bow_effects=e; /* Native creation can immediately call child colour. */
        ok=call(MAIN+0x3267d0,args,6,NULL,0,&r) && r;
        if(!ok) {
            Cpu cleanup={0};cleanup.r[0]=unit;water_bow_fx_cleanup_hook(&cleanup);e=NULL;
            uint32_t destroy=read32(read32(unit)+4);
            if(destroy)call(destroy,&unit,1,NULL,0,&r);
        }
    }
    invoke(0x326c78,manager,handle,0,0,&r);
    if(!ok && e)free(e);
    return ok || water_bow_fx_failure(actor,"unit-create",index);
}
static bool water_bow_fx_spawn_index(uint32_t actor,unsigned index,unsigned selector,unsigned tag,
        unsigned joint,float offset,float scale,uint32_t colour) {
    return water_bow_fx_spawn_coord(actor,index,selector,tag,joint,offset,scale,colour,NULL,NULL,NULL);
}
static bool water_bow_fx_world(uint32_t owner,unsigned selector,unsigned tag,
        const float position[3],const float rotation[3],const float scale[3]) {
    if(selector>=28 || water_bow_effect_indices[selector]<0)return false;
    for(WaterBowEffect *e=bow_effects;e;e=e->next)if(e->actor==owner && tag && e->tag==tag) {
        if(e->selector!=selector){water_bow_fx_stop(owner,tag);break;}
        uint32_t r=0;memcpy((void*)(GB+e->unit+144),position,12);
        memcpy((void*)(GB+scratch+944),position,12);invoke(0x32a45c,e->unit,scratch+944,0,0,&r);
        if(rotation) {
            memcpy((void*)(GB+e->unit+160),rotation,12);
            memcpy((void*)(GB+scratch+944),rotation,12);invoke(0x32a4c4,e->unit,scratch+944,0,0,&r);
        }
        return true;
    }
    /* JP236C93C/236E188: world controllers have no parent colour-dimming
     * flag. Apply the original map's class palette, not GU's land default. */
    unsigned cls=selector==7 || selector==14?1:
        selector==8 || selector==15 || (selector>=22 && selector<=24)?2:0;
    uint32_t colour=cls && s.area<4?water_bow_source_palettes[s.area][cls-1]:0;
    return water_bow_fx_spawn_coord(owner,water_bow_effect_indices[selector],selector,tag,0,0,1,colour,
        position,rotation,scale);
}
static bool water_bow_fx_spawn(uint32_t actor,unsigned selector,unsigned tag,
        float offset,float scale,uint32_t colour) {
    if(selector>=28 || water_bow_effect_indices[selector]<0)return false;
    return water_bow_fx_spawn_index(actor,(unsigned)water_bow_effect_indices[selector],
        selector,tag,12,offset,scale,colour);
}
static bool water_bow_fx_release(uint32_t actor) {
    /*2855E2C /group24 resource165(hex): one bubble burst at joint8,
     * only deeper than50 source world units. Reuse the actual water plane. */
    float surface;
    if(!water_ls_surface(actor,&surface) || !(f32(actor+0x44)<surface-50.f))return true;
    return water_bow_fx_spawn_index(actor,WATER_BOW_RELEASE_FX_INDEX,357,0,8,50.f,.6f,0);
}
static bool water_bow_fx_charge(uint32_t actor) {
    for(WaterBowEffect *e=bow_effects;e;e=e->next)if(e->actor==actor && e->tag==8)return true;
    /* JP2853430..346C registers even creation=-1, then returns normally.
     * An absent tag8 is retried next update; it never disables swimming. */
    (void)water_bow_fx_spawn(actor,0,8,0,1,0);
    return true;
}
static bool water_bow_fx_level(uint32_t actor,unsigned previous,unsigned level,bool special) {
    if(level<=previous)return true;
    /*285147C: source palette is copied as a packed colour; GU's vertex
     * consumer uses the same integer after Cafe rgba byte reversal. */
    static const uint32_t colours[]={0x40206080,0x60206080,0x80206080};
    if(previous>=3)return false;
    water_bow_fx_stop(actor,9);
    float offset=special?-20.f:-110.f;
    /*285147C does not branch on either effect-creation result. Keep both
     * requests, the sound, and stop8 in their original order on failure too. */
    (void)water_bow_fx_spawn(actor,level<3?(special?18:1):(special?19:3),9,
            offset,1,colours[previous]);
    (void)water_bow_fx_spawn(actor,level<3?2:4,0,offset,level==1?.6f:1.f,0);
    water_bow_audio_charge_level(actor,level);
    if(level>=3)water_bow_fx_stop(actor,8);
    return true;
}
