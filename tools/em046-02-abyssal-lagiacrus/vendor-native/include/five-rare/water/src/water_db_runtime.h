/* JP96 type11 water controller. GU owns animation, equipment and collision. */
#include "../build/weapon-dualblades/motion-development/water_db_data.h"
#include "../build/weapon-dualblades/motion-development/water_db_roots.h"
static bool water_db_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==11;
}
static bool water_db_scope(uint32_t actor) {
    return owned(actor) && water_db_type(actor) && !forced(actor) && u8(actor+0x1054)==s.area;
}
#include "water_db_public.h"
static void water_db_read_stick(void) {
    uint32_t manager=read32(MAIN+0x2126888);
    uint32_t controller=manager?manager+u32(manager+0x6b60)*0xb50:0;
    bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
    db.stick=controller && !restricted?water_ls_stick((int32_t)u32(controller+0x208),(int32_t)u32(controller+0x20c)):(WaterLsStick){0};
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;db.camera_yaw=0;
    if(camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dz=f32(camera+104)-f32(camera+72);
        db.camera_yaw=(uint16_t)(int)(.5f+atan2f(dx,dz)*65536/(2*PI));
    }
    /* JP28698F0 explicitly uses REC120/current body for type11; other
     * weapons use REC180/target. During a turn these are different sectors. */
    db.direction_angle=(uint16_t)(db.stick.angle-(u32(s.actor+0x2540)==0?(uint16_t)(u16(s.actor+0xfec)-db.camera_yaw):0));
}
static void water_db_clear_contact(void) {
    for(unsigned slot=0;slot<2;slot++) {
        unsigned offset=slot*0xb8;
        if(db.contact_owned[slot] && u16(s.actor+0x3054+offset)==db.serial[slot])
            *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
        db.contact_owned[slot]=false;
    }
}
static void water_db_cancel(void) {
    water_db_fx_stop(s.actor);
    if(water_db_active())db.interrupts++;
    if(db.mode==DB_EVADE || db.mode==DB_EVADE_RECOVERY)water_evade_window_cancel();
    water_db_clear_contact();db.mode=DB_OFF;db.logical=0;db.table=0;db.row_override=false;
    db.chord=(WaterAttackChord){0};db.previous_tokens=0;
    memset(db.common,0,sizeof db.common);memset(db.previous_common,0,sizeof db.previous_common);
    db.drawn=(u8(s.actor+0x2749)&1)!=0;db.b_input=(WaterLsBInput){0};db.b_tokens=0;
}
static bool water_db_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    db.drawn=draw;
    /* JP28A3130..3154: sheathing clears demon mode, retaining archdemon. */
    if(!draw)water_db_modes_set(s.actor,water_db_modes(s.actor)&~1u);
    return true;
}
static bool water_db_geometry_bind(void) {
    if(db_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1248,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    db_geometry=r;return true;
}
static bool water_db_bind(void) {
    uint32_t r=0,a=s.actor;
    if(db_resource && db_resource==db_validated_resource && db.bank>=8 && db.bank<16 &&
       u32(a+0xf04+db.bank*4)==db_resource)return true;
    if(!db_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1216,1};
        if(!fn || !call(fn,args,4,NULL,0,&db_resource) || !db_resource)return false;
        if(!(read32(db_resource+0x50)&1)) {
            invoke(0x887660,db_resource,0,0,0,&r);db_resource=0;return false;
        }
    }
    if(db_resource!=db_validated_resource) {
        for(unsigned clip=0;clip<sizeof water_db_motions/sizeof water_db_motions[0];clip++)
            if(!invoke(0xb49e54,db_resource,clip,0,0,&r) || !r)return false;
        db_validated_resource=db_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==db_resource){db.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,db_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=db_resource)return false;
    db.bank=available;return true;
}
static void water_db_prewarm(void) {
    if(s.actor_valid && scratch && water_db_type(s.actor)) {
        (void)water_db_bind();(void)water_db_geometry_bind();
        water_db_audio_prewarm(s.actor);
    }
}
static bool water_db_play(unsigned logical,float blend,float start) {
    unsigned clip=water_db_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,db.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=db.bank*256+clip)return false;
    db.logical=logical;db.clip=clip;db.previous=start;s.plays++;return true;
}
static const WaterDbRecipe *water_db_recipe(unsigned request) {
    return request>=31 && request<=61?&water_db_recipes[request-31]:NULL;
}
static unsigned water_db_modes(uint32_t a){return u8(a+0x3370)&3;}
static void water_db_modes_set(uint32_t a,unsigned modes) {
    *(uint8_t*)(GB+a+0x3370)=(uint8_t)((u8(a+0x3370)&~3u)|(modes&3));
}
static void water_db_gauge_add(int amount) {
    unsigned modes=water_db_modes(s.actor);uint32_t r=0;
    if(amount>0) {
        if(!(modes&1))return;
        static const unsigned focus[]={0x98,0x10a,0x11c,0x125};bool found=false;
        for(unsigned i=0;i<4;i++)if(invoke(0x2864c4,s.actor,focus[i],0,0,&r) && r){found=true;break;}
        if(found)amount=(int)(amount*1.2f);
        else if(invoke(0x2864c4,s.actor,0x99,0,0,&r) && r)amount=(int)(amount*.8f);
    }
    int gauge=(int)u32(s.actor+0x2780)+amount;
    if(gauge>=100){gauge=100;if(u8(s.actor+0x2749)&1)modes|=2;}
    if(gauge<=0){gauge=0;modes&=~2u;}
    put32(s.actor+0x2780,(unsigned)gauge);water_db_modes_set(s.actor,modes);
}
static void water_db_clock_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!water_db_scope(a)){original(c,MAIN+0x11c11d0);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    unsigned modes=water_db_modes(a);float dt=f32(a+0x1c)*.5f;
    if(modes&1) {
        uint32_t r=0,args[]={a,0};float cost[]={-1};
        call(MAIN+0x2a5ce4,args,2,cost,1,&r);
        if(f32(a+0x13e0)<=0 && db.mode!=DB_ACTION)water_db_modes_set(a,modes&~1u);
    } else if(u32(a+0x2780)>0) {
        float clock=f32(a+0x2534)*.5f;
        if((unsigned)(clock/60)!=(unsigned)((clock-dt)/60))water_db_gauge_add(-2);
    }
    uint32_t timer_args[]={a,a+0x3358},timer_result=0;float timer_rate[]={1};
    call(MAIN+0x53aa84,timer_args,2,timer_rate,1,&timer_result);
    active_cpu=old;in_call=nested;c->r[0]=0;
}
static void water_db_hit_hook(Cpu *c) {
    if(water_db_net_hit(c))return;
    uint32_t a=read32(c->r[13]),contact=c->r[1],victim=c->r[2];
    unsigned slot=contact==a+0x3020?0:contact==a+0x30d8?1:2;
    if(!water_db_scope(a) || slot>=2 || !db.contact_owned[slot] ||
       u16(contact+0x34)!=db.serial[slot]){original(c,MAIN+0x1720d4);return;}
    if(u32(victim+0x15e8)&0x400){c->r[0]=0;return;}
    static const float quality[]={.5f,.5f,.75f,1.f,1.1f};
    unsigned grade=read32(c->r[13]+4);int gauge=(int8_t)u8(contact+0x57),gain=0;
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(gauge>0 && grade<5 && (water_db_modes(a)&1)) {
        gain=(int)(gauge*quality[grade]);water_db_gauge_add(gain);
    }
    active_cpu=old;in_call=nested;c->r[0]=(unsigned)gain;
}
static bool water_db_submit(unsigned index,unsigned slot,unsigned flags) {
    const WaterDbAttack *row=NULL;uint32_t native=0,r=0;
    for(unsigned i=0;i<sizeof water_db_attacks/sizeof water_db_attacks[0];i++)
        if(water_db_attacks[i].source==index)row=&water_db_attacks[i];
    if(!row || slot>=2 || !water_db_geometry_bind() || !invoke(0x2a8a88,s.actor,0,0,0,&native) || !span(native,56))return false;
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_db_attack_mask[i]?row->mapped[i]:base[i];
    db.row_override=true;db.contact_slot=slot;
    uint32_t previous_geometry=u32(s.actor+0x319c);put32(s.actor+0x319c,db_geometry);
    uint32_t contact=s.actor+0x3020+slot*0xb8;
    uint32_t args[]={s.actor,s.actor,s.actor,0,contact,1,0,flags};
    bool ok=call(MAIN+0x2b72d4,args,8,NULL,0,&r);
    put32(s.actor+0x319c,previous_geometry);db.row_override=false;
    if(ok) {
        db.source_row[slot]=index;db.contact_owned[slot]=true;
        db.serial[slot]=u16(contact+0x34);db.feedback_consumed[slot]=false;
        *(uint8_t*)(GB+contact+6)=255;db.attacks++;
    }
    return ok;
}
static bool water_db_idle_blend(float blend) {
    water_db_clear_contact();db.mode=DB_IDLE;db.table=0x102c6918;db.returns++;
    db.b_input.state=0;db.swim_remaining=0;
    return water_db_play(1050,blend,0);
}
static bool water_db_idle(void){return water_db_idle_blend(4);}
static bool water_db_swim(void) {
    if(db.logical==1053)return true;
    water_db_clear_contact();db.mode=DB_IDLE;db.table=0x102c6918;db.swim_remaining=20;
    if(!water_db_play(1053,4,0))return false;
    uint32_t args[]={s.actor},r=0;float rate[]={water_swim_rate(9)};
    return call(MAIN+0x53a0f8,args,1,rate,1,&r);
}
static bool water_db_strikes(void) {
    const WaterDbRecipe *r=water_db_recipe(db.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(db.strike<r->strikes) {
        const WaterDbStrike *e=&r->strike[db.strike];
        if(e->segment!=db.segment || frame<e->frame)break;
        if(!water_db_submit(e->row,e->slot,e->flags))return false;
        db.strike++;
    }
    return true;
}
static bool water_db_segment(void) {
    const WaterDbRecipe *r=water_db_recipe(db.request);
    const WaterDbSegment *p=&r->segment[db.segment];db.table=p->table;
    if(!water_db_play(p->motion,(float)p->blend,(float)p->start))return false;
    uint32_t args[]={s.actor},result=0;float rate[]={p->rate};
    return call(MAIN+0x53a0f8,args,1,rate,1,&result) && water_db_strikes();
}
static bool water_db_request(unsigned request) {
    water_db_clear_contact();db.starts++;db.request=request;db.segment=0;db.strike=0;
    db.table=0;db.command_table=0;db.contact_seen=false;
    if(request==2) {db.mode=DB_DRAW;return water_db_equipment(true) && water_db_play(1051,4,0);}
    if(request==1046 || request==1083) {
        db.mode=DB_SHEATHE;
        return water_db_equipment(false) && water_db_play(request==1046?1052:1058,4,0);
    }
    const WaterDbRecipe *r=water_db_recipe(request);
    if(!r)return false;
    if((request==39 || request==43 || request==44 || request==45) && !water_db_equipment(true))return false;
    unsigned modes=water_db_modes(s.actor);
    if(request==44 || request==45)water_db_modes_set(s.actor,modes|1);
    if(request==46)water_db_modes_set(s.actor,modes&~1u);
    if(request==58 && (modes&2))water_db_gauge_add(-20);
    db.mode=DB_ACTION;
    if(r->cost)water_db_gauge_add(r->cost);
    return water_db_segment();
}
static bool water_db_evade(unsigned request) {
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 25:motion=1062;break;case 26:motion=1061;break;
        case 27:motion=1063;break;case 100:motion=1068;break;
        case 101:motion=1069;break;
        case 189:motion=1072;break;case 190:motion=1074;break;case 191:motion=1073;break;
        case 192:motion=1072;break;case 193:motion=1068;break;case 194:motion=1069;break;
        default:return false;
    }
    water_db_clear_contact();db.mode=DB_EVADE;db.request=request;db.table=0;
    /* JP2894B48..B68 resets chooser state on every action install, including
     * another evade with the same table. A queued B belongs to that action. */
    db.command_table=0;
    db.chord=(WaterAttackChord){0};db.starts++;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    if(request>=189) {
        db.table=0x102c64d8;
        if(!(water_db_modes(s.actor)&1))water_db_gauge_add(-8);
    }
    if(!water_db_play(motion,request>=100?2:4,0) || !water_evade_window_begin())return false;
    if(request==193 || request==194) {
        uint32_t result=0;float rate[]={1.3f};
        return call(MAIN+0x53a0f8,&s.actor,1,rate,1,&result);
    }
    return true;
}
#include "water_db_input.h"
static bool water_db_common_has(unsigned token) {
    return token<96 && ((db.common[token/32]|db.previous_common[token/32])&(1u<<(token%32)));
}
static void water_db_common_produce(uint16_t fresh,uint16_t source_held,unsigned latch,bool moving,uint16_t angle) {
    memset(db.common,0,sizeof db.common);
    if(fresh&0x10)db.common[0]|=(1u<<13)|(1u<<14);
    if(latch&1)db.common[0]|=(1u<<10)|(1u<<11);
    if(source_held&0x80) {
        if(latch&8)db.common[0]|=(1u<<18)|(1u<<19)|(1u<<15)|(1u<<16);
        else if(latch&1)db.common[0]|=(1u<<15)|(1u<<16);
    }
    if(fresh&0x80) {
        db.common[0]|=(1u<<4)|(1u<<25);
        if(moving || db.stick.magnitude>=50) {
            /* JP28699D8 produces the vertical and lateral sectors separately.
             * Diagonal endpoints may carry both; the source table resolves
             * priority. Unprojected vertical sectors require12000, projected
             * ones use28698F0's50 gate, just like the lateral sectors. */
            if(u32(s.actor+0x2540)==0 || db.stick.magnitude>=12000) {
                if(angle>=0xa38e && angle<=0xdc72)db.common[2]|=1u<<1;
                else if(angle>=0x238e && angle<=0x5c72)db.common[2]|=1u;
            }
            if(angle>=0xdc72 || angle<=0x238e)db.common[2]|=1u<<4;
            else if(angle>=0x5c72 && angle<=0xa38e)db.common[2]|=1u<<5;
        }
    }
    if(db.b_tokens&1)db.common[1]|=1u;
    if(db.b_tokens&2)db.common[1]|=2u;
    if(db.b_tokens&4)db.common[2]|=1u<<(79-64);
}
static bool water_db_extra(unsigned extra) {
    switch(extra) {
        case 0:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        case 57: {
            unsigned grade=255;
            return !db.contact_seen && water_gl_contact_grade(&grade) && (grade<=1 || grade==5);
        }
        case 61:return water_db_modes(s.actor)!=0 && f32(s.actor+0x13e0)>=150;
        case 69:return water_db_modes(s.actor)==0 && f32(s.actor+0x13e0)>=150;
        case 62:return (water_db_modes(s.actor)&1)!=0;
        case 63:return (water_db_modes(s.actor)&2)!=0;
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t r=0,q=read32(MAIN+0x188ad90);
            return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
        }
        case 0x401c:return db.mode==DB_IDLE && db.swim_remaining<=0;
        default:return false;
    }
}
static bool water_db_commands_step(uint32_t tokens,bool moving,bool *taken) {
    *taken=false;float frame=f32(s.actor+0x500);
    if(db.command_table!=db.table){db.command_table=db.table;memset(db.buffered,0,sizeof db.buffered);}
    for(unsigned i=0;i<sizeof water_db_commands/sizeof water_db_commands[0];i++) {
        const WaterDbCommand *c=&water_db_commands[i];
        if(c->table!=db.table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        unsigned condition=c->condition&0x3fff;bool match=false;
        if(condition==0)match=true;
        else if(condition==25 || condition==29)match=c->token<32 &&
            ((tokens|db.previous_tokens)&(1u<<c->token)) && (condition!=29 || moving);
        else if(condition==22 || condition==23)match=water_db_common_has(c->token) && (condition!=23 || moving);
        else if(condition==9)match=db.stick.magnitude>=25000;
        if(match)db.buffered[i]=1;
        if(frame<c->lo)continue;
        match=match || (c->buffer>0 && db.buffered[i]);
        if(!match || ((c->condition&0x8000) && !water_db_extra(c->extra)))continue;
        if(c->group==137 || c->group==139 || (c->group==0 && c->request==158)) {
            bool accepted=false;
            if(!water_db_public_request(c->request,&accepted))return false;
            if(accepted){*taken=true;return true;}
            continue;
        }
        if(c->group==1 && c->request==6){*taken=true;return water_db_swim();}
        if(c->group==4) {
            if((c->flags&0x1000) && db.stick.magnitude>=50) {
                if(db.direction_angle>=0x6000 && db.direction_angle<=0xa000)s.target_yaw+=0x1000;
                else if(db.direction_angle>=0xe000 || db.direction_angle<=0x2000)s.target_yaw-=0x1000;
            }
            *taken=true;return water_db_request(c->request);
        }
        if(c->group==0 && (c->request==46 || c->request==83)) {
            *taken=true;return water_db_request(1000+c->request);
        }
        if(c->group==0 && (c->request==23 || c->request==24 || c->request==25 || c->request==26 || c->request==27 || c->request==100 || c->request==101 || (c->request>=189 && c->request<=194))) {
            *taken=true;return water_db_evade(c->request);
        }
        if(c->group==6 && c->request==35) {
            uint32_t r=0;*taken=true;water_db_cancel();s.reaction_pending=true;
            return invoke(0x2ab670,s.actor,64,26,0,&r);
        }
    }
    return true;
}
static bool water_db_move(float tick,float current,bool moving) {
    WaterDbRoot root=water_db_root(db.clip);float before[3]={0},after[3]={0};
    if(!root.count)return false;
    float frames[]={db.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)(k?after:before)[c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    float local[3];
    for(unsigned i=0;i<3;i++){local[i]=after[i]-before[i];if(current<db.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];}
    (void)moving;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    /* JP28C5060/28B8E64/28B9820, in source motion frames. Native GU
     * resolves Evade Extender and composites, while JP supplies the speed. */
    if(db.mode==DB_EVADE) {
        bool extender=false;uint32_t result=0;
        const unsigned skills[]={0xa6,0x10b,0x11d,0x13e};
        for(unsigned i=0;i<sizeof skills/sizeof skills[0];i++) {
            if(!invoke(0x2864c4,s.actor,skills[i],0,0,&result))return false;
            if(result){extender=true;break;}
        }
        if(db.request>=189 && db.request<=194 && current>=0 && current<12) {
            float amount=8*(extender?1.8f:1.f)*dt;
            if(db.request==190)x-=amount;
            else if(db.request==191)x+=amount;
            else if(db.request==189 || db.request==192)z+=amount;
        } else if(extender && current>=0 && current<20) {
            if(db.request==25)x-=8*dt;
            else if(db.request==26)x+=8*dt;
            else if(db.request==27){y-=8*dt*sinf(pitch);z+=8*dt*cosf(pitch);}
        }
    }
    stop_water_velocity();putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    db.previous=current;uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static bool water_db_feedback(bool *taken) {
    *taken=false;
    if(db.request!=49)return true;
    /* JP28E81F0 reads REC+AFB, the equipped sharpness colour (285EF4C).
     * It is independent of whether either blade has hit a target. */
    if(f32(s.actor+0x500)>=58) {
        uint32_t fn=read32(read32(s.actor)+0x1fc),grade=255;
        if(!fn || !call(fn,&s.actor,1,NULL,0,&grade))return false;
        if(grade<=1){*taken=true;return water_db_request(50);}
    }
    return true;
}
static bool water_db_tick(float tick) {
    if(!water_db_type(s.actor)){if(water_db_active())water_db_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()){if(water_db_active()){stop_water_velocity();return true;}return false;}
#endif
    uint32_t a=s.actor,r=0;uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r),sh=water_attack_from_gu(held,(uint16_t)r);
    water_db_read_stick();bool moving=db.stick.magnitude>=12000;
    uint16_t angle=db.direction_angle;
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    db.b_tokens=water_ls_b_step(&db.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,db.stick);
    uint8_t latch=water_attack_chord(&db.chord,sf,sh,tick*.5f);
    uint32_t tokens=water_db_tokens(latch,sf,db.stick.magnitude,angle);
    water_db_common_produce(fresh,sh,latch,moving,angle);
    if(!water_db_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        bool travelling=s.clip==1 || s.clip==9 || s.clip==19 || s.clip==94;
        /* Original common chooser102B8290/102B8FB0,24 executed cases:
         * stationary R+X/R+X+A ->44; swimming X/R+X ->39;
         * swimming R+X+A ->44. Request45 is a drawn-owner shortcut. */
        bool draw_spirit=(sh&0x80) && (latch&(travelling?8:9));
        if(!drawn && !(latch&1) && !draw_spirit){db.previous_tokens=tokens;memcpy(db.previous_common,db.common,sizeof db.common);return false;}
        if(!release_running() || !water_db_bind()){s.fault=true;return true;}
        db.drawn=drawn;
        s.clip=~0u;
        bool ok=drawn?water_db_idle():draw_spirit?water_db_request(44):water_db_request(travelling?39:2);
        /* Entering the drawn owner must not consume the input which caused
         * the handoff. JP idle's102C1D4C chooser accepts it in this update. */
        if(ok && drawn) {
            bool taken=false;
            ok=water_db_commands_step(tokens,moving,&taken);
        }
        db.previous_tokens=tokens;memcpy(db.previous_common,db.common,sizeof db.common);
        if(!ok)s.fault=true;
        stop_water_velocity();return true;
    }
    float current=f32(a+0x500);bool done=complete(),ok=true,taken=false;
    if(db.swim_remaining>0)db.swim_remaining-=tick*.5f;
#ifdef MHGU_GUEST_NRO
    bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
    bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
    bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0,down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
    if(db.mode==DB_IDLE) {
        bool swim_moving=db.stick.magnitude>=25000;
        if(db.logical==1053 && swim_moving)water_swim_target(true,true,up,down);
        water_turn(0x444,0x16c,tick);
        ok=water_db_move(tick,current,false);
        if(ok)ok=water_db_commands_step(tokens,moving,&taken);
        if(db.public_active)return true;
        if(ok && !taken) {
            if(db.logical==1053 && !swim_moving && db.swim_remaining<=0) {
                ok=water_db_idle_blend(10);
            }
        }
    } else {
        if(db.mode!=DB_EVADE || db.request==27)water_turn(0x444,0x16c,tick);
        ok=water_db_move(tick,current,false);
        if(ok && db.mode==DB_ACTION)ok=water_db_strikes() && water_db_feedback(&taken);
        if(ok && !taken && db.table)ok=water_db_commands_step(tokens,moving,&taken);
        if(ok && !taken && db.mode==DB_ACTION && !db.contact_seen) {
            unsigned grade=255;
            if(!water_gl_contact_grade(&grade))ok=false;
            else if(grade<=5)db.contact_seen=true;
        }
        if(ok && !taken) {
            if(db.mode==DB_ACTION) {
                const WaterDbRecipe *recipe=water_db_recipe(db.request);
                if(db.segment+1<recipe->count && (recipe->segment[db.segment].end>=0?current>=recipe->segment[db.segment].end:done)){db.segment++;ok=water_db_segment();}
                else if(done)ok=water_db_idle();
            } else if(db.mode==DB_DRAW && done)ok=water_db_idle();
            else if(db.mode==DB_SHEATHE && done) {
                water_db_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
            } else if(db.mode==DB_EVADE) {
                water_evade_window_tick(tick);if(db.request==27)water_turn(0x71c,0x71c,tick);
                if(done) {
                    s.evade_timer_owned=false;
                    if(db.request==23 || db.request==24){db.mode=DB_EVADE_RECOVERY;ok=water_db_play(db.request==23?1065:1067,8,0);}
                    else ok=water_db_idle();
                }
            } else if(db.mode==DB_EVADE_RECOVERY && done)ok=water_db_idle();
        }
    }
    db.previous_tokens=tokens;memcpy(db.previous_common,db.common,sizeof db.common);
    if(!ok){water_db_cancel();s.fault=true;event("water dualblades native operation failed");}
    return true;
}
