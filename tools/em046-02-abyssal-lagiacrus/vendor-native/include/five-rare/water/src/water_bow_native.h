/* Real GU uShellPlArrow constructor/factory and lifecycle. Submission remains
 * an internal interface until source equipment/contact/presentation producers
 * supply their verified data; no native/land arrow is claimed by owner alone. */
#include "water_bow_native_state.h"
#include "water_bow_launch.h"
#include "water_bow_distance.h"
#include "../build/weapon-bow/native-resources/water_bow_native_resources.h"
static bool water_bow_native_submit(const WaterBowNativeLaunch *launch,uint32_t *created);
static bool water_bow_native_arc_transition(WaterBowNativeArrow *w);
static uint32_t bow_native_roots[2];
static bool water_bow_native_root_ready(unsigned index) {
    if(index>=2)return false;
    if(bow_native_roots[index])return true;
    uint32_t manager=read32(MAIN+0x1892550),loader=read32(MAIN+0x2126a64);
    uint32_t load_fn=loader?read32(read32(loader)+0x30):0,type=0;
    /* rShell's real DTI getter (its native vtable14 is48B684). A private
     * resource must not depend on the land Bow root already occupying the
     * shell-manager slot. The real factory still attaches/refcounts our root. */
    if(!manager || !active_cpu || in_call || !load_fn ||
       !invoke(0x48b684,0,0,0,0,&type) || !type)return false;
    uint32_t sp=active_cpu->r[13],out=(sp-64)&~15u;
    if(!span(out,64))return false;
    uint8_t saved[64];memcpy(saved,(void*)(GB+out),64);
    const char *path=index?"shell\\water\\bow_root_1":"shell\\water\\bow_root_0";
    memcpy((void*)(GB+out),path,strlen(path)+1);active_cpu->r[13]=out;
    uint32_t args[]={loader,type,out,1},r=0;
    bool ok=call(load_fn,args,4,NULL,0,&r);
    memcpy((void*)(GB+out),saved,64);active_cpu->r[13]=sp;
    if(!ok || !r)return false;
    if((read32(r+0x50)&0x51)!=1){uint32_t ignored=0;invoke(0x887660,r,0,0,0,&ignored);return false;}
    bow_native_roots[index]=r;return true;
}
/* C1660 resolves bone ID8 through the current model's mapping. Keep its
 * 64-byte output on the scoped guest stack, outside persistent scratch. The
 * source body producer supplies pitch/yaw/aim; camera fields are not used. */
static inline bool water_bow_native_origin(uint32_t owner,uint16_t pitch,uint16_t yaw,
        int8_t aim,WaterBowOrigin *origin) {
    if(!active_cpu || in_call)return false;
    uint32_t saved_sp=active_cpu->r[13];
    if(saved_sp<80)return false;
    uint32_t out=(saved_sp-64)&~15u,r=0;
    if(!span(out,64))return false;
    uint8_t saved[64];memcpy(saved,(void*)(GB+out),64);
    active_cpu->r[13]=out;
    bool ok=invoke(0xc1660,owner,8,out,0,&r);
    if(ok) {
        memcpy(origin->matrix,(void*)(GB+out),64);
        origin->pitch=pitch;origin->yaw=yaw;origin->aim=aim;origin->underwater=true;
    }
    memcpy((void*)(GB+out),saved,64);active_cpu->r[13]=saved_sp;
    return ok;
}
static WaterBowNativeArrow *water_bow_native_arrow(uint32_t object) {
    for(WaterBowNativeArrow *w=bow_native_arrows;w;w=w->next)
        if(w->object==object)return w;
    return NULL;
}
static void water_bow_native_forget_object(uint32_t object) {
    WaterBowNativeArrow **link=&bow_native_arrows;
    while(*link) {
        WaterBowNativeArrow *w=*link;
        if(w->object==object){*link=w->next;free(w);return;}
        link=&w->next;
    }
}
static void water_bow_native_endpoints(uint32_t object) {
    WaterBowNativeArrow *w=water_bow_native_arrow(object);if(!w)return;
    memcpy((void*)(GB+object+0x40),w->kind==WATER_BOW_ARC_CHILD?w->child.position:w->flight.position,12);
    memcpy((void*)(GB+object+0x1000),w->kind==WATER_BOW_ARC_CHILD?w->child.previous_position:w->flight.previous_position,12);
}
static uint32_t water_bow_native_geometry(uint32_t object) {
    WaterBowNativeArrow *w=water_bow_native_arrow(object);return w?w->geometry:0;
}
static bool water_bow_native_contact(Cpu *c) {
    if(c->r[1]!=2)return false;
    uint32_t geometry=water_bow_native_geometry(c->r[2]);if(!geometry)return false;
    /* Source025 has group0, one swept shape, radius30. The retained native
     * HDS row may name a different GU shape; scope both arguments to this
     * construction only, preserving the shared resource and other weapons. */
    uint32_t sp=c->r[13],before=u32(sp),before_group=u32(sp+4),row=c->r[3];uint8_t saved[56];
    memcpy(saved,(void*)(GB+scratch+448),56);
    memcpy((void*)(GB+scratch+448),(void*)(GB+row),56);
    WaterBowNativeArrow *w=water_bow_native_arrow(c->r[2]);
    *(uint8_t*)(GB+scratch+448+25)=(uint8_t)w->geometry_group;
    /*4A2828 has already copied HDS25 into its outgoing stack argument.
     *168E98 reads SP+4, not the copied row's byte25 (169060/1690BC).
     * Replace the resource and its actual group together, also on rearm. */
    put32(sp,geometry);put32(sp+4,w->geometry_group);
    c->r[3]=scratch+448;original(c,MAIN+0x168e98);
    put32(sp,before);put32(sp+4,before_group);
    c->r[3]=row;memcpy((void*)(GB+scratch+448),saved,56);return true;
}
static void water_bow_native_vectors(WaterBowNativeArrow *w) {
    uint32_t object=w->object;
    water_bow_native_endpoints(object);
    if(w->kind==WATER_BOW_ARC_CHILD) {
        /* Source1003 uses its impact direction; source1001 already owns two
         * world endpoints. Roll is zero in27FA238's direction producer. */
        put32(object+0xfe8,w->child.selector==8?w->child.pitch:0);
        put32(object+0xfec,w->child.selector==8?w->child.yaw:0);
        put32(object+0xff0,0);
        putf(object+0x1378,w->child.elapsed*2.f);
        putf(object+0x137c,w->child.previous_elapsed*2.f);return;
    }
    memcpy((void*)(GB+object+0x1010),w->flight.velocity,12);
    memcpy((void*)(GB+object+0x1020),w->flight.acceleration,12);
    put32(object+0xfe8,w->flight.pitch);put32(object+0xfec,w->flight.yaw);
    /* Native effects use GU's full tick clock; source decisions use half. */
    putf(object+0x1378,w->flight.elapsed*2.f);
    putf(object+0x137c,w->flight.previous_elapsed*2.f);
}
static void water_bow_native_distance(WaterBowNativeArrow *w) {
    if(w->kind!=WATER_BOW_ORDINARY)return;
    /* GU4793CC's own table162B5E4 names its native distance hit kinds.
     * Do not copy JP kinds39..54. The time band comes from the JP mover;
     * this replaces GU's different clock and its1.75/new-skill modifiers.
     * The base is the source contact's float, retaining precision until the
     * final native signed16 write. Never multiply last frame's integer. */
    static const uint8_t native_kinds[5]={13,12,13,14,18};
    unsigned band=w->flight.band;if(band>=5 || w->base_power<=0)return;
    unsigned kind=u16(w->object+0x13fa)&255;
    if(kind!=12 && kind!=13 && kind!=14 && kind!=18)return;
    *(uint16_t*)(GB+w->object+0x13fa)=native_kinds[band];
    *(int16_t*)(GB+w->object+0x13e0)=(int16_t)water_bow_distance_power(w->base_power,band,w->flight.flags);
    put32(w->object+0x15f8,band);
}
static void water_bow_native_damage(WaterBowNativeArrow *w) {
    uint32_t contact=w->object+0x13a8;
    const WaterBowDamageContact *source=&w->source_contact;
    /* Native11B8258 uses the same paint bit100 at contact40. Exhaust has a
     * different element bit and byte location (11B8204). Preserve unrelated
     * native attack flags, serial, ownership, geometry and hit bookkeeping. */
    put32(contact+0x40,(u32(contact+0x40)&~0x100u)|(source->attack_flags&0x100));
    uint32_t element=source->element_flags;
    element=(element&~0x1000000u)|((element&0x1000000u)?0x800000u:0);
    put32(contact+0x48,element);put32(contact+0x4c,0);
    *(uint16_t*)(GB+contact+0x50)=(uint16_t)source->element;
    *(uint8_t*)(GB+contact+0x56)=source->status;
    *(uint8_t*)(GB+contact+0x59)=source->exhaust;
    /* Source7278 has already applied affinity. Native16915C enables a later
     * roll at171838/172EEC/178868; clear that enable on our own object only.
     * The result byte retains native impact presentation without another roll. */
    put32(contact+0x30,u32(contact+0x30)&~0x20000u);
    *(uint8_t*)(GB+contact+0x54)=(source->kind&0x200)?2:(source->kind&0x100)?1:0;
    *(uint16_t*)(GB+contact+0x52)=13;
    *(int16_t*)(GB+contact+0x38)=(int16_t)source->power;
    w->base_power=source->power;
    water_bow_native_distance(w);
}
static void water_bow_native_finish(uint32_t object) {
    WaterBowNativeArrow *w=water_bow_native_arrow(object);if(!w)return;
    if(w->ending)return;
    w->ending=true;
    uint32_t fn=read32(read32(object)+0x40),r=0;
    invoke(0x4a2a50,object,0,0,0,&r);
    if(fn)call(fn,&object,1,NULL,0,&r);
    /* Native end may synchronously call our shared destructor hook. */
    water_bow_native_forget_object(object);
}
static void water_bow_native_forget_owner(uint32_t actor) {
    for(;;) {
        uint32_t object=0;
        for(WaterBowNativeArrow *w=bow_native_arrows;w;w=w->next)
            if(w->owner==actor && !w->ending){object=w->object;break;}
        if(!object)return;
        water_bow_native_finish(object);
    }
}
static void water_bow_native_init_hook(Cpu *c) {
    uint32_t object=c->r[0],request=c->r[1];
    if(!bow_native_pending || request!=bow_native_request) {
        original(c,MAIN+0x4784b8);return;
    }
    WaterBowNativeArrow *w=calloc(1,sizeof *w);
    if(!w){c->r[0]=0;return;}
    /* Preserve native object construction, DTI, resources, contact ownership,
     * serial generation and request lifetime. Never hand-build the object. */
    w->object=object;w->owner=bow_native_pending->owner;
    w->geometry=bow_native_pending->geometry;w->flight=bow_native_pending->flight;
    w->kind=bow_native_pending->kind;w->geometry_group=bow_native_pending->geometry_group;
    w->request11=bow_native_pending->request11;w->request18=bow_native_pending->request18;
    w->request1c=bow_native_pending->request1c;
    w->damage=bow_native_pending->damage;
    w->live_equipment=bow_native_pending->live_equipment;
    if(w->kind==WATER_BOW_ORDINARY &&
       !water_bow_contact_ordinary(w->flight.type,&w->damage,&w->source_contact)) {
        free(w);c->r[0]=0;return;
    }
    w->next=bow_native_arrows;bow_native_arrows=w;
    original(c,MAIN+0x4784b8);
    if(c->r[0]!=1){water_bow_native_forget_object(object);return;}
    w->area=u8(object+0x1054);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    uint32_t row=0;
    bool ok=invoke(0x4a3060,object,0,0,0,&row);
    active_cpu=old;in_call=nested;
    if(!ok){water_bow_native_forget_object(object);c->r[0]=0;return;}
    w->contact_row=(int32_t)row;
    if(w->kind==WATER_BOW_ARC_PARENT) {
        old=active_cpu;nested=in_call;active_cpu=c;in_call=false;
        invoke(0x4a24b8,object,0,0,0,&row);active_cpu=old;in_call=nested;
    } else water_bow_native_damage(w);
    water_bow_native_vectors(w);
}
static bool water_bow_native_rearm(WaterBowNativeArrow *w) {
    uint32_t fn=read32(read32(w->object)+0x140),r=0;
    uint32_t args[]={w->object,0,(uint32_t)w->contact_row,0xffffffff,15,1,65535};float fp[]={1};
    if(w->contact_row<0 || !fn || !call(fn,args,7,fp,1,&r))return false;
    /* Source rebuild queries live element/food/affinity again, but retains
     * this shot's raw scalar and effect flags. Explicit offline callers can
     * supply fixed endpoints; live equipment captures opt into the producer. */
    if(w->live_equipment && !water_bow_equipment_refresh(w->owner,&w->damage))return false;
    if(w->kind==WATER_BOW_ARC_CHILD) {
        w->source_contact=water_bow_contact_decode(water_bow_arc_source_rows[w->child.selector]);
        water_bow_damage(&w->source_contact,&w->damage);
    } else if(!water_bow_contact_ordinary(w->flight.type,&w->damage,&w->source_contact))return false;
    water_bow_native_damage(w);return true;
}
/* One source arrow per request. Caller supplies source launch position,
 * direction, serial and equipment-derived native request inputs explicitly.
 * A volley expands here only after the source producer has resolved it. */
static bool water_bow_native_submit(const WaterBowNativeLaunch *launch,uint32_t *created) {
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0;
    *created=0;
    WaterBowDamageContact checked;
    if(launch->kind==WATER_BOW_ORDINARY &&
       !water_bow_contact_ordinary(launch->flight.type,&launch->damage,&checked))return false;
    bool child=launch->kind==WATER_BOW_ARC_CHILD;
    if(!manager || !water_bow_native_root_ready(child?1:0) ||
       !invoke(child?0x47bae0:0x478340,0,0,0,0,&request) ||
       !span(request,child?0x40:0x24))return false;
    put32(request+8,launch->variant);put32(request+12,launch->owner);
    if(child) {
        memcpy((void*)(GB+request+0x10),launch->child.anchor,12);
        *(uint8_t*)(GB+request+0x20)=0;
        put32(request+0x24,launch->child.yaw);putf(request+0x28,launch->request18);
        put32(request+0x2c,launch->request1c);
        *(uint8_t*)(GB+request+0x30)=launch->request11;
        *(uint8_t*)(GB+request+0x31)=2;
        *(uint8_t*)(GB+request+0x32)=(uint8_t)launch->damage.shot_index;
        put32(request+0x34,launch->matrix_owner+0x1060);put32(request+0x38,0);
    } else {
    *(uint8_t*)(GB+request+0x10)=0; /* ordinary mode */
    /*11B73D8 writes virtual7E8 here; coating is request1C (47934C ->
     *11B7AF4 r2 ->11B7D10's coating dispatcher). Keep these distinct. */
    *(uint8_t*)(GB+request+0x11)=launch->request11;
    *(uint8_t*)(GB+request+0x12)=launch->flags;
    *(uint16_t*)(GB+request+0x14)=launch->flight.slot;
    *(uint16_t*)(GB+request+0x16)=launch->flight.yaw;
    putf(request+0x18,launch->request18);put32(request+0x1c,launch->request1c);
    *(uint8_t*)(GB+request+0x20)=launch->charge;
    *(uint8_t*)(GB+request+0x21)=0; /* disable GU's extra-arrow expansion */
    *(uint8_t*)(GB+request+0x22)=launch->shot;
    }
    const WaterBowNativeLaunch *previous=bow_native_pending;
    uint32_t previous_request=bow_native_request;
    bow_native_pending=launch;bow_native_request=request;
    /* Native48C5E4 ->48C62C selects and retains this resource on the actual
     * object. Scope only this request; land arrows and other factory clients
     * continue to see their original roots. No global w10.arc replacement. */
    uint32_t root_at=manager+0x1c+(child?53:52)*4,native_root=u32(root_at);
    put32(root_at,bow_native_roots[child?1:0]);
    bool ok=invoke(0x48c4f0,manager,request,0,0,&object) && water_bow_native_arrow(object);
    put32(root_at,native_root);
    bow_native_pending=previous;bow_native_request=previous_request;
    if(ok)*created=object;
    return ok;
}
/* The source volley producer supplies per-arrow type/slot/spread and serial.
 * Reuse the verified JP96 birth directly before the native queue submission. */
static inline bool water_bow_native_submit_ordinary(const WaterBowNativeLaunch *resolved,
        const WaterBowOrigin *origin,unsigned type,unsigned level,unsigned slot,
        uint16_t spread,uint16_t serial,uint32_t source_flags,uint32_t *created) {
    WaterBowNativeLaunch launch=*resolved;
    water_bow_launch_ordinary(&launch.flight,origin,type,level,slot,spread,serial,source_flags);
    return water_bow_native_submit(&launch,created);
}
static void water_bow_native_update_hook(Cpu *c) {
    uint32_t object=c->r[0];WaterBowNativeArrow *w=water_bow_native_arrow(object);
    if(!w){original(c,MAIN+0x47957c);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(!quest_active() || !span(w->owner,0x1055) || u8(w->owner+0x1054)!=w->area) {
        water_bow_native_finish(object);goto done;
    }
    if(w->flight.phase==2) {
        if(w->kind==WATER_BOW_ARC_PARENT)(void)water_bow_native_arc_transition(w);
        water_bow_native_finish(object);goto done;
    }
    /* Common update retains native owner loss handling. It may
     * end the object; re-find metadata before using it after the guest call. */
    uint32_t r=0;
    if(!invoke(0x4a2304,object,0,0,0,&r))goto done;
    w=water_bow_native_arrow(object);if(!w)goto done;
    /* Both native ordinary movers (47A2C4/47A934) refresh contact0 every
     * update. 4A2304 does not do this. Without it 16929C counts down the
     * donor HDS duration and 1692E4 disables the attack independently of our
     * source flight lifetime. Keep native maintenance, not native movement. */
    if(w->kind==WATER_BOW_ORDINARY && w->flight.phase!=2 &&
       !invoke(0x4a2a34,object,0,0,0,&r))goto done;
    float tick=f32(object+0x1c);
    if(w->kind==WATER_BOW_ARC_PARENT) {
        if(water_bow_arc_parent_clock(&w->flight,tick)) {
            water_bow_arc_parent_move(&w->flight,tick);water_bow_native_vectors(w);
            /* Source449 is sampled after movement, before terrain snaps
             * position to the hit. It suppresses children outside water. */
            w->arc_suppressed=!water_bow_arc_water(w->area>=1 && w->area<=3,w->flight.position[1]);
            uint32_t sp=c->r[13],out=(sp-32)&~15u;uint8_t saved[32];
            memcpy(saved,(void*)(GB+out),32);c->r[13]=out;
            bool queried=invoke(0x4a2af0,object,out,object+0x1060,0x30,&r);
            float hit[3];memcpy(hit,(void*)(GB+out),12);
            memcpy((void*)(GB+out),saved,32);c->r[13]=sp;
            if(queried && r) {
                /* Native1838FC returns triangle attributes. Source SBC low16
                 * is retained by the installed geometry conversion. */
                w->terrain_flags=(uint16_t)r;water_bow_flight_wall(&w->flight,hit);
            }
        }
        water_bow_native_vectors(w);goto done;
    }
    WaterBowSchedule next=water_bow_flight_schedule(&w->flight,tick,u8(object+0x13ae),false);
    if(next.disable_contact)invoke(0x4a24b8,object,0,0,0,&r);
    if(next.step==WATER_BOW_DEFLECT_PRESENT) {
        /* JP27F87F8: the only ordinary-arrow branch that explicitly emits
         * a new impact EFL. Ordinary flesh hits belong to the native contact
         * receiver, not the flight mover. Do not duplicate those requests. */
        static const float rotation[3]={0,0,0},scale[3]={1,1,1};
        water_bow_fx_world(object,w->damage.special_mode?21:20,0,w->flight.position,rotation,scale);
    }
    if(next.step==WATER_BOW_FALL) {
        memcpy(w->flight.previous_position,w->flight.position,12);
        water_bow_integrate(&w->flight,tick,true);w->flight.pitch-=0x400;
        water_bow_native_vectors(w);
    } else if(next.step==WATER_BOW_MOVE) {
        WaterBowFlightEvents moved=water_bow_flight_move(&w->flight,tick);
        if(moved.rearm_contact && !water_bow_native_rearm(w))goto done;
        water_bow_native_vectors(w);
        /* GU query reads current40/previous1000. Intersection is returned to
         * our own scoped guest stack; never overwrite another weapon scratch. */
        uint32_t saved_sp=c->r[13],out=(saved_sp-32)&~15u;
        uint8_t saved[32];memcpy(saved,(void*)(GB+out),sizeof saved);
        c->r[13]=out;
        bool queried=invoke(0x4a2af0,object,out,object+0x1060,0x30,&r);
        float intersection[3];memcpy(intersection,(void*)(GB+out),12);
        memcpy((void*)(GB+out),saved,sizeof saved);c->r[13]=saved_sp;
        if(queried && r)water_bow_flight_wall(&w->flight,intersection);
        else if(queried) {
            WaterBowFlightEvents band=water_bow_flight_band(&w->flight);
            if(band.disable_contact)invoke(0x4a24b8,object,0,0,0,&r);
            water_bow_native_distance(w);
        }
        water_bow_native_vectors(w);
    }
done:
    active_cpu=old;in_call=nested;
}

/* Source2189320 builds shell026 from the live parent, not an ordinary arrow.
 * GU4796B8 proves native kind53's request fields and47BBD0 consumer. */
static bool water_bow_native_arc_child(WaterBowNativeArrow *parent,unsigned selector,
        const float anchor[3],uint16_t pitch,uint16_t yaw) {
    unsigned index=0;
    while(index<7 && water_bow_native_arc_selectors[index]!=selector)++index;
    if(index==7)return false;
    WaterBowNativeLaunch launch={.kind=WATER_BOW_ARC_CHILD,.owner=parent->owner,
        .geometry=parent->geometry,.geometry_group=index,.matrix_owner=parent->object,
        .variant=water_bow_native_arc_children[index],.damage=parent->damage,
        .live_equipment=parent->live_equipment,.request11=parent->request11,
        .request18=parent->request18,.request1c=parent->request1c};
    water_bow_arc_child_start(&launch.child,selector,anchor,pitch,yaw);
    uint32_t object=0;bool ok=water_bow_native_submit(&launch,&object);
    WaterBowNativeArrow *child=ok?water_bow_native_arrow(object):NULL;
    if(child)child->terrain_flags=parent->terrain_flags;
    return ok;
}
static bool water_bow_native_arc_transition(WaterBowNativeArrow *w) {
    if(w->arc_suppressed)return false;
    water_bow_audio_world(w->owner,0x43,true,w->flight.position);
    unsigned arc=water_bow_current_arc(w->owner);
    if(arc>=3)return false;
    static const unsigned selectors[]={7,8,11};float delta[3];
    for(unsigned i=0;i<3;i++)delta[i]=w->flight.position[i]-w->flight.previous_position[i];
    uint16_t pitch,yaw;water_bow_arc_direction(delta,&pitch,&yaw);
    bool created=water_bow_native_arc_child(w,selectors[arc],w->flight.position,pitch,yaw);
    /* WATER phase2 JP27FA6A8, not the separate land mover27F8A40. The
     * three bursts use selectors24/23/22, after submitting child7/8/11. */
    float rotation[3]={arc?pitch*(360.f/65536.f):0,arc?yaw*(360.f/65536.f):0,0};
    static const float scale[3]={1,1,1};
    water_bow_fx_world(w->object,24-arc,0,w->flight.position,rotation,scale);
    water_bow_audio_world(w->owner,arc?0x13c:0x9c,false,w->flight.position);
    return created;
}
static void water_bow_native_arc_init_hook(Cpu *c) {
    uint32_t object=c->r[0];
    if(!bow_native_pending || c->r[1]!=bow_native_request ||
       bow_native_pending->kind!=WATER_BOW_ARC_CHILD) {
        original(c,MAIN+0x47bbd0);return;
    }
    const WaterBowNativeLaunch *launch=bow_native_pending;
    WaterBowNativeArrow *w=calloc(1,sizeof *w);if(!w){c->r[0]=0;return;}
    w->kind=WATER_BOW_ARC_CHILD;w->object=object;w->owner=launch->owner;
    w->geometry=launch->geometry;w->geometry_group=launch->geometry_group;
    w->child=launch->child;w->damage=launch->damage;w->live_equipment=launch->live_equipment;
    w->request11=launch->request11;w->request18=launch->request18;w->request1c=launch->request1c;
    w->next=bow_native_arrows;bow_native_arrows=w;
    original(c,MAIN+0x47bbd0);
    if(c->r[0]!=1){water_bow_native_forget_object(object);return;}
    w->area=u8(object+0x1054);Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    uint32_t row=0;bool ok=invoke(0x4a3060,object,0,0,0,&row);
    /* JP27FBE3C ->27F7278 queries the child's live natural element, food
     * and affinity at birth, retaining parent raw/charge/coating/flags. */
    if(ok && w->live_equipment)ok=water_bow_equipment_refresh(w->owner,&w->damage);
    active_cpu=old;in_call=nested;
    if(!ok){water_bow_native_forget_object(object);c->r[0]=0;return;}
    w->source_contact=water_bow_contact_decode(water_bow_arc_source_rows[w->child.selector]);
    water_bow_damage(&w->source_contact,&w->damage);
    w->contact_row=(int32_t)row;water_bow_native_damage(w);water_bow_native_vectors(w);
}
static void water_bow_native_arc_update_hook(Cpu *c) {
    uint32_t object=c->r[0];WaterBowNativeArrow *w=water_bow_native_arrow(object);
    if(!w || w->kind!=WATER_BOW_ARC_CHILD){original(c,MAIN+0x47bf88);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;uint32_t r=0;
    if(!quest_active() || !span(w->owner,0x1055) || u8(w->owner+0x1054)!=w->area) {
        water_bow_native_finish(object);goto done;
    }
    if(w->child.phase==2) {
        unsigned next=water_bow_arc_child_next(w->child.selector);
        if(next) {
            (void)water_bow_native_arc_child(w,next,w->child.anchor,w->child.pitch,w->child.yaw);
            water_bow_audio_world(w->owner,0x13c,false,w->child.anchor);
        }
        water_bow_native_finish(object);goto done;
    }
    if(!invoke(0x4a2304,object,0,0,0,&r))goto done;
    w=water_bow_native_arrow(object);if(!w)goto done;
    /* JP27FBFEC emits material sound at the initial zero-time crossing,
     * before advancing elapsed. REC3=26 is shell identity, not bank mode. */
    if(!w->child_material_presented && w->child.selector>=2) {
        w->child_material_presented=true;
        if(w->terrain_flags&0x1220)
            water_bow_audio_world(w->owner,0x10a,false,w->child.position);
        else if(w->terrain_flags&0x2486)
            water_bow_audio_world(w->owner,0x10b,false,w->child.position);
    }
    WaterBowArcEvents events=water_bow_arc_child_step(&w->child,f32(object+0x1c),u8(object+0x13ae));
    if(events.disable_contact)invoke(0x4a24b8,object,0,0,0,&r);
    if(events.rearm_contact)(void)water_bow_native_rearm(w);
    water_bow_native_vectors(w);
done:
    active_cpu=old;in_call=nested;
}
