/* JP96 type7 water controller. GU owns animation, equipment and collision. */
#include "../build/weapon-longsword/motion-development/water_ls_data.h"
#include "../build/weapon-longsword/motion-development/water_ls_roots.h"
static bool water_ls_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==7;
}
static bool water_ls_scope(uint32_t actor) {
    return owned(actor) && water_ls_type(actor) && !forced(actor) && u8(actor+0x1054)==s.area;
}
#include "water_ls_public.h"
static void water_ls_read_stick(void) {
    uint32_t manager=read32(MAIN+0x2126888);
    uint32_t controller=manager?manager+u32(manager+0x6b60)*0xb50:0;
    bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
    ls.stick=controller && !restricted?water_ls_stick((int32_t)u32(controller+0x208),(int32_t)u32(controller+0x20c)):(WaterLsStick){0};
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;ls.camera_yaw=0;
    if(camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dz=f32(camera+104)-f32(camera+72);
        ls.camera_yaw=(uint16_t)(int)(.5f+atan2f(dx,dz)*65536/(2*PI));
    }
    ls.direction_angle=(uint16_t)(ls.stick.angle-(u8(s.actor+0x2540)==0?(uint16_t)(s.target_yaw-ls.camera_yaw):0));
}
static void water_ls_clear_contact(void) {
    unsigned offset=ls.contact_slot*0xb8;
    if(ls.contact_owned && u16(s.actor+0x3054+offset)==ls.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    ls.contact_owned=false;
}
static void water_ls_cancel(void) {
    water_ls_fx_stop(s.actor);
    if(water_ls_active())ls.interrupts++;
    if(ls.mode==LS_EVADE || ls.mode==LS_EVADE_RECOVERY)water_evade_window_cancel();
    water_ls_clear_contact();ls.mode=LS_OFF;ls.logical=0;ls.table=0;ls.row_override=false;
    ls.chord=(WaterAttackChord){0};ls.previous_tokens=0;
    memset(ls.common,0,sizeof ls.common);memset(ls.previous_common,0,sizeof ls.previous_common);
    ls.drawn=(u8(s.actor+0x2749)&1)!=0;
    ls.b_input=(WaterLsBInput){0};ls.b_tokens=0;
}
static bool water_ls_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    ls.drawn=draw;return true;
}
static bool water_ls_geometry_bind(void) {
    if(ls_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1120,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    ls_geometry=r;return true;
}
static bool water_ls_bind(void) {
    uint32_t r=0,a=s.actor;
    if(ls_resource && ls_resource==ls_validated_resource && ls.bank>=8 && ls.bank<16 &&
       u32(a+0xf04+ls.bank*4)==ls_resource)return true;
    if(!ls_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1088,1};
        if(!fn || !call(fn,args,4,NULL,0,&ls_resource) || !ls_resource)return false;
        if(!(read32(ls_resource+0x50)&1)) {
            invoke(0x887660,ls_resource,0,0,0,&r);ls_resource=0;return false;
        }
    }
    if(ls_resource!=ls_validated_resource) {
        for(unsigned clip=0;clip<39;clip++)
            if(!invoke(0xb49e54,ls_resource,clip,0,0,&r) || !r)return false;
        ls_validated_resource=ls_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==ls_resource){ls.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,ls_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=ls_resource)return false;
    ls.bank=available;return true;
}
static void water_ls_prewarm(void) {
    if(s.actor_valid && scratch && water_ls_type(s.actor)) {
        (void)water_ls_bind();(void)water_ls_geometry_bind();
        water_ls_audio_prewarm(s.actor);water_ls_fx_prewarm();
    }
}
static bool water_ls_play(unsigned logical,float blend,float start) {
    unsigned clip=water_ls_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,ls.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=ls.bank*256+clip)return false;
    ls.logical=logical;ls.clip=clip;ls.previous=start;s.plays++;return true;
}
static const WaterLsRecipe *water_ls_recipe(unsigned request) {
    return request>=32 && request<=60?&water_ls_recipes[request-32]:NULL;
}
static void water_ls_gauge_add(int amount) {
    /* JP28A41CC: Focus/Distraction affect positive gain only. The host
     * skill resolver includes composite GU skills, but no GU style bonus. */
    uint32_t r=0;
    if(amount>0) {
        static const unsigned focus[]={0x98,0x10a,0x11c,0x125};bool found=false;
        for(unsigned i=0;i<4;i++)if(invoke(0x2864c4,s.actor,focus[i],0,0,&r) && r){found=true;break;}
        if(found)amount=(int)(amount*1.2f);
        else if(invoke(0x2864c4,s.actor,0x99,0,0,&r) && r)amount=(int)(amount*.8f);
    }
    int gauge=(int)u32(s.actor+0x2780)+amount;
    if(gauge>=100){gauge=100;putf(s.actor+0x3334,900);}
    if(gauge<0)gauge=0;
    put32(s.actor+0x2780,(uint32_t)gauge);
}
static void water_ls_gauge_hook(Cpu *c) {
    if(!water_ls_scope(c->r[0])){original(c,MAIN+0x2a309c);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    water_ls_gauge_add((int)c->r[1]);c->r[0]=0;
    active_cpu=old;in_call=nested;
}
static void water_ls_level_add(int delta) {
    static const float durations[]={0,9000,5400,1800};
    int level=(int)u32(s.actor+0x3330)+delta;
    if(level<0)level=0;
    if(level>3)level=3;
    put32(s.actor+0x3330,(unsigned)level);putf(s.actor+0x332c,durations[level]);
}
static void water_ls_level_hook(Cpu *c) {
    if(!water_ls_scope(c->r[0])){original(c,MAIN+0x119ed98);return;}
    water_ls_level_add((int)c->r[1]);c->r[0]=0;
}
static void water_ls_clock_hook(Cpu *c) {
    if(!owned(c->r[0]) || !water_ls_type(c->r[0])){original(c,MAIN+0x119eef0);return;}
    uint32_t a=c->r[0];float dt=f32(a+0x1c)*.5f;
    if(!(dt>0)){c->r[0]=0;return;}
    /* JP2892588 updates the hold before2892FE0, including its zero crossing.
     * JP205F214 tests the global actor clock's quotient, once per update;
     * it does not start a fresh ten-tick clock when the hold expires.
     * GU29CEC4 increments2534 before calling this virtual4E8 consumer. */
    float hold=f32(a+0x3334),clock=f32(a+0x2534)*.5f;
    putf(a+0x3338,0);
    if(hold>0){hold-=dt;putf(a+0x3334,hold);}
    if(hold<=0 && u32(a+0x2780)>0 &&
       (uint32_t)(clock/10)!=(uint32_t)((clock-dt)/10))
        put32(a+0x2780,u32(a+0x2780)-1);
    if(u32(a+0x3330)>0 && f32(a+0x332c)>0) {
        putf(a+0x332c,f32(a+0x332c)-dt);
        if(f32(a+0x332c)<=0)water_ls_level_add(-1);
    }
    putf(a+0x3340,fmaxf(0,f32(a+0x3340)-dt));
    if(f32(a+0x3340)==0)*(uint8_t*)(GB+a+0x3344)=0;
    c->r[0]=0;
}
static void water_ls_hit_hook(Cpu *c) {
    if(water_ls_net_hit(c))return;
    /* Native1720D4 is called by actual resolved melee contacts, after hit
     * quality. Its fifth argument is the attacker, sixth is hit quality. */
    uint32_t attacker=read32(c->r[13]),contact=c->r[1],victim=c->r[2];
    if(!water_ls_scope(attacker) || !ls.contact_owned ||
       contact!=attacker+0x3020+ls.contact_slot*0xb8 ||
       u16(contact+0x34)!=ls.contact_serial) {original(c,MAIN+0x1720d4);return;}
    if(u32(victim+0x15e8)&0x400){c->r[0]=0;return;}
    static const float quality[]={.5f,.5f,.75f,1.f,1.1f};
    unsigned grade=read32(c->r[13]+4);int gauge=(int8_t)u8(contact+0x57),gain=0;
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(gauge>0 && grade<5){gain=(int)(gauge*quality[grade]);water_ls_gauge_add(gain);}
    /* JP2861380 flags100 becomes collision8000. Consume that source
     * finisher flag on the first actual hit, including a hard hit. */
    if(ls.source_row==31 && !ls.level_consumed){water_ls_level_add(1);ls.level_consumed=true;}
    active_cpu=old;in_call=nested;c->r[0]=(uint32_t)gain;
}
static bool water_ls_submit(int source_index,unsigned variant) {
    unsigned index=(unsigned)abs(source_index);const WaterLsAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_ls_attacks/sizeof water_ls_attacks[0];i++)
        if(water_ls_attacks[i].source==index)row=&water_ls_attacks[i];
    uint32_t native=0,r=0;
    if(!row || !water_ls_geometry_bind() || !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
    water_ls_clear_contact();
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_ls_attack_mask[i]?row->mapped[i]:base[i];
    ls.row_template=row->host;ls.row_override=true;
    unsigned draw_flag=u8(s.actor+0x2749)&8;
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
    /* JP28DF3C8: unpaid spirit variant1 uses flags4 (affinity only),
     * whereas paid variant0 uses7 (level/element/affinity). GU162891C
     * has those same first two entries. Source finisher107 is handled
     * by our true-hit consumer; GU variant2 is the unrelated flags24. */
    uint32_t previous_geometry=u32(s.actor+0x319c);
    put32(s.actor+0x319c,ls_geometry);
    bool ok=invoke(0x2b7240,s.actor,0,row->host,variant==1?1:0,&r);
    put32(s.actor+0x319c,previous_geometry);
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=(uint8_t)((u8(s.actor+0x2749)&~8u)|draw_flag);
    ls.row_override=false;
    if(ok) {
        ls.source_row=index;ls.contact_slot=0;ls.contact_owned=true;
        ls.contact_serial=u16(s.actor+0x3054);ls.feedback_consumed=false;ls.level_consumed=false;
        *(uint8_t*)(GB+s.actor+0x3026)=255;ls.attacks++;
    }
    return ok;
}
static bool water_ls_idle_blend(float blend) {
    water_ls_clear_contact();ls.mode=LS_IDLE;ls.table=0x102c1d4c;ls.returns++;
    ls.b_input.state=0;ls.swim_remaining=0;
    return water_ls_play(1050,blend,0);
}
static bool water_ls_idle(void){return water_ls_idle_blend(4);}
static bool water_ls_swim(void) {
    if(ls.logical==1053)return true;
    water_ls_clear_contact();ls.mode=LS_IDLE;ls.table=0x102c1d4c;ls.swim_remaining=20;
    if(!water_ls_play(1053,4,0))return false;
    uint32_t args[]={s.actor},r=0;float rate[]={water_swim_rate(9)};
    return call(MAIN+0x53a0f8,args,1,rate,1,&r);
}
static bool water_ls_strikes(void) {
    const WaterLsRecipe *r=water_ls_recipe(ls.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(ls.strike<r->strikes) {
        const WaterLsStrike *e=&r->strike[ls.strike];
        if(e->segment!=ls.segment || frame<e->frame)break;
        if(!water_ls_submit(e->row,e->variant))return false;
        ls.strike++;
    }
    return true;
}
static bool water_ls_segment(void) {
    const WaterLsRecipe *r=water_ls_recipe(ls.request);
    const WaterLsSegment *p=&r->segment[ls.segment];ls.table=p->table;
    return water_ls_play(p->motion,(float)p->blend,(float)p->start) && water_ls_strikes();
}
static bool water_ls_request(unsigned request) {
    water_ls_clear_contact();ls.starts++;ls.request=request;ls.segment=0;ls.strike=0;
    ls.table=0;ls.command_table=0;
    if(request==2) {ls.mode=LS_DRAW;return water_ls_equipment(true) && water_ls_play(1051,4,0);}
    if(request==1046 || request==1083) {
        ls.mode=LS_SHEATHE;
        return water_ls_equipment(false) && water_ls_play(request==1046?1052:1057,4,0);
    }
    const WaterLsRecipe *r=water_ls_recipe(request);
    if(!r)return false;
    if((request==44 || request==51 || request==52) && !water_ls_equipment(true))return false;
    if(request==60 && !water_ls_equipment(false))return false;
    ls.mode=LS_ACTION;
    if(r->cost)water_ls_gauge_add(r->cost);
    return water_ls_segment();
}
static bool water_ls_evade(unsigned request) {
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 25:motion=1061;break;case 26:motion=1060;break;
        case 27:motion=1062;break;case 100:motion=1068;break;
        case 101:motion=1069;break;default:return false;
    }
    water_ls_clear_contact();ls.mode=LS_EVADE;ls.request=request;ls.table=0;
    ls.chord=(WaterAttackChord){0};ls.starts++;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    return water_ls_play(motion,request>=100?2:4,0) && water_evade_window_begin();
}
static uint32_t water_ls_tokens(unsigned latch,uint16_t fresh,bool moving,uint16_t angle) {
    uint32_t tokens=0;
    if(fresh&0x80)tokens|=(1u<<6)|(1u<<9)|(1u<<13);
    if(latch&11)tokens|=1u<<7;
    if(latch&8) {
        tokens|=(1u<<1)|(1u<<4);
        if(moving && angle>=0x6000 && angle<=0xa000)tokens|=1u<<18;
        else if(moving && (angle>=0xe000 || angle<=0x2000))tokens|=1u<<17;
    }
    if(latch&1)tokens|=(1u<<0)|(1u<<3)|(1u<<8)|(1u<<12);
    if(latch&2)tokens|=(1u<<2)|(1u<<14)|(1u<<5)|(1u<<12);
    return tokens;
}
static bool water_ls_common_has(unsigned token) {
    return token<96 && ((ls.common[token/32]|ls.previous_common[token/32])&(1u<<(token%32)));
}
static void water_ls_common_produce(uint16_t fresh,uint16_t source_held,unsigned latch,bool moving,uint16_t angle) {
    memset(ls.common,0,sizeof ls.common);
    if(fresh&0x10)ls.common[0]|=(1u<<13)|(1u<<14);
    if(latch&1)ls.common[0]|=(1u<<10)|(1u<<11);
    if(source_held&0x80) {
        if(latch&8)ls.common[0]|=(1u<<18)|(1u<<19)|(1u<<15)|(1u<<16);
        else if(latch&1)ls.common[0]|=(1u<<15)|(1u<<16);
    }
    if(fresh&0x80) {
        ls.common[0]|=1u<<4;
        if(moving || ls.stick.magnitude>=50) {
            unsigned request=water_gs_evade_choice(true,true,angle);
            unsigned token=request==25?68:request==26?69:request==100?64:65;
            /* JP28699D8: side sectors use28698F0's raw-axis gate;
             * forward/back sectors use2869734's >=12000 gate. */
            if(token>=68 || ls.stick.magnitude>=12000)
                ls.common[token/32]|=1u<<(token%32);
        }
    }
    if(ls.b_tokens&1)ls.common[1]|=1u;
    if(ls.b_tokens&2)ls.common[1]|=2u;
    if(ls.b_tokens&4)ls.common[2]|=1u<<(79-64);
}
static bool water_ls_extra(unsigned extra) {
    switch(extra) {
        case 0:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        case 32:return u32(s.actor+0x2780)>=15;
        case 33:return u32(s.actor+0x2780)>=20;
        case 34:return u32(s.actor+0x2780)>=25;
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t r=0,q=read32(MAIN+0x188ad90);
            return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
        }
        case 0x401c:return ls.mode==LS_IDLE && ls.swim_remaining<=0;
        default:return false;
    }
}
static bool water_ls_commands_step(uint32_t tokens,bool moving,bool *taken) {
    *taken=false;float frame=f32(s.actor+0x500);
    if(ls.command_table!=ls.table){ls.command_table=ls.table;memset(ls.buffered,0,sizeof ls.buffered);}
    for(unsigned i=0;i<sizeof water_ls_commands/sizeof water_ls_commands[0];i++) {
        const WaterLsCommand *c=&water_ls_commands[i];
        if(c->table!=ls.table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        unsigned condition=c->condition&0x3fff;bool match=false;
        if(condition==0)match=true;
        else if(condition==25 || condition==29)match=c->token<32 &&
            ((tokens|ls.previous_tokens)&(1u<<c->token)) && (condition!=29 || moving);
        else if(condition==22 || condition==23)match=water_ls_common_has(c->token) && (condition!=23 || moving);
        else if(condition==9)match=ls.stick.magnitude>=25000;
        if(match)ls.buffered[i]=1;
        if(frame<c->lo)continue;
        match=match || (c->buffer>0 && ls.buffered[i]);
        if(!match || ((c->condition&0x8000) && !water_ls_extra(c->extra)))continue;
        if(c->group==137 || c->group==139 || (c->group==0 && c->request==158)) {
            bool accepted=false;
            if(!water_ls_public_request(c->request,&accepted))return false;
            if(accepted){*taken=true;return true;}
            continue;
        }
        if(c->group==1 && c->request==6){*taken=true;return water_ls_swim();}
        if(c->group==4) {
            if((c->flags&0x1000) && ls.stick.magnitude>=50) {
                if(ls.direction_angle>=0x6000 && ls.direction_angle<=0xa000)s.target_yaw+=0x1000;
                else if(ls.direction_angle>=0xe000 || ls.direction_angle<=0x2000)s.target_yaw-=0x1000;
            }
            *taken=true;return water_ls_request(c->request);
        }
        if(c->group==0 && (c->request==46 || c->request==83)) {
            *taken=true;return water_ls_request(1000+c->request);
        }
        if(c->group==0 && (c->request==23 || c->request==24 || c->request==25 || c->request==26 || c->request==27 || c->request==100 || c->request==101)) {
            *taken=true;return water_ls_evade(c->request);
        }
        if(c->group==6 && c->request==35) {
            uint32_t r=0;*taken=true;water_ls_cancel();s.reaction_pending=true;
            return invoke(0x2ab670,s.actor,64,26,0,&r);
        }
    }
    return true;
}
static bool water_ls_move(float tick,float current,bool moving) {
    WaterLsRoot root=water_ls_root(ls.clip);float before[3]={0},after[3]={0};
    if(!root.count)return false;
    float frames[]={ls.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)(k?after:before)[c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    float local[3];
    for(unsigned i=0;i<3;i++){local[i]=after[i]-before[i];if(current<ls.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];}
    /* JP28E1DD4: the two fading slashes add lateral motion and body turn
     * during [38,68), on top of their original animation root. */
    if(ls.mode==LS_ACTION && (ls.request==42 || ls.request==43) && current>=38 && current<68) {
        float dt=tick*.5f;int direction=ls.request==42?1:-1;
        int turn=(int)(dt*30.f*65536.f/360.f+.5f)/15;
        uint16_t yaw=(uint16_t)(u16(s.actor+0xfec)-direction*turn);
        *(uint16_t*)(GB+s.actor+0xfec)=yaw;s.target_yaw=yaw;orientation(s.actor,s.pitch);
        local[0]+=direction*10*dt;
    }
    /* JP28C7500..75EC: type7 motion1053 has no additive local speed.
     * Its authored root provides the entire drawn-swim displacement. */
    (void)moving;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    stop_water_velocity();putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    ls.previous=current;uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static bool water_ls_feedback(bool *taken) {
    *taken=false;
    if(!ls.contact_owned || ls.feedback_consumed || u16(s.actor+0x3054)!=ls.contact_serial ||
       u8(s.actor+0x3026)==255)return true;
    uint32_t grade=255;
    if(!invoke(0x2a87a8,s.actor,0,0,0,&grade))return false;
    if(grade>5)return true;
    ls.feedback_consumed=true;
    bool spirit=(ls.request==47 || ls.request==49 || ls.request==51 || ls.request>=54);
    if(grade<=1 && !spirit) {*taken=true;return water_ls_request(45);}
    return true;
}
static bool water_ls_tick(float tick) {
    if(!water_ls_type(s.actor)){if(water_ls_active())water_ls_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()){if(water_ls_active()){stop_water_velocity();return true;}return false;}
#endif
    uint32_t a=s.actor,r=0;uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r),sh=water_attack_from_gu(held,(uint16_t)r);
    water_ls_read_stick();bool moving=ls.stick.magnitude>=12000;
    uint16_t angle=ls.direction_angle;
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    ls.b_tokens=water_ls_b_step(&ls.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,ls.stick);
    uint8_t latch=water_attack_chord(&ls.chord,sf,sh,tick*.5f);
    uint32_t tokens=water_ls_tokens(latch,sf,ls.stick.magnitude>=50,angle);
    water_ls_common_produce(fresh,sh,latch,moving,angle);
    if(!water_ls_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        bool travelling=s.clip==1 || s.clip==9 || s.clip==19 || s.clip==94;
        /* JP102B8290 rows9/10, sprint102B8FB0: common18
         * accepts R+X+A while moving; common15 accepts R+X only when
         * extra37 says NOT moving. Holding sprint must not change X into
         * a spirit draw. The former branch skipped both movement gates. */
        bool draw_spirit=(sh&0x80) && (latch&(travelling?8:9));
        if(!drawn && !(latch&1) && !draw_spirit){ls.previous_tokens=tokens;memcpy(ls.previous_common,ls.common,sizeof ls.common);return false;}
        if(!release_running() || !water_ls_bind()){s.fault=true;return true;}
        ls.drawn=drawn;
        s.clip=~0u;
        bool ok=drawn?water_ls_idle():draw_spirit?water_ls_request(u32(a+0x2780)>=15?51:52):water_ls_request(travelling?44:2);
        /* Entering the drawn owner must not consume the input which caused
         * the handoff. JP idle's102C1D4C chooser accepts it in this update. */
        if(ok && drawn) {
            bool taken=false;
            ok=water_ls_commands_step(tokens,moving,&taken);
        }
        ls.previous_tokens=tokens;memcpy(ls.previous_common,ls.common,sizeof ls.common);
        if(!ok)s.fault=true;
        stop_water_velocity();return true;
    }
    float current=f32(a+0x500);bool done=complete(),ok=true,taken=false;
    if(ls.swim_remaining>0)ls.swim_remaining-=tick*.5f;
#ifdef MHGU_GUEST_NRO
    bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
    bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
    bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0,down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
    if(ls.mode==LS_IDLE) {
        bool swim_moving=ls.stick.magnitude>=25000;
        if(ls.logical==1053 && swim_moving)water_swim_target(true,true,up,down);
        water_turn(0x444,0x16c,tick);
        ok=water_ls_move(tick,current,false);
        if(ok)ok=water_ls_commands_step(tokens,moving,&taken);
        if(ls.public_active)return true;
        if(ok && !taken) {
            if(ls.logical==1053 && !swim_moving && ls.swim_remaining<=0) {
                ok=water_ls_idle_blend(10);
            }
        }
    } else {
        if(ls.mode!=LS_EVADE || ls.request==27)water_turn(0x444,0x16c,tick);
        ok=water_ls_move(tick,current,false);
        if(ok && ls.mode==LS_ACTION)ok=water_ls_strikes() && water_ls_feedback(&taken);
        if(ok && !taken && ls.table)ok=water_ls_commands_step(tokens,moving,&taken);
        if(ok && !taken) {
            if(ls.mode==LS_ACTION) {
                const WaterLsRecipe *recipe=water_ls_recipe(ls.request);
                if(ls.request==59 && current>=128)ok=water_ls_request(60);
                else if(done && ls.segment+1<recipe->count){ls.segment++;ok=water_ls_segment();}
                else if(done && ls.request==60) {
                    water_ls_cancel();s.clip=~0u;ok=play(moving?9:0,4);
                } else if(done)ok=water_ls_idle();
            } else if(ls.mode==LS_DRAW && done)ok=water_ls_idle();
            else if(ls.mode==LS_SHEATHE && done) {
                water_ls_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
            } else if(ls.mode==LS_EVADE) {
                water_evade_window_tick(tick);if(ls.request==27)water_turn(0x71c,0x71c,tick);
                if(done) {
                    s.evade_timer_owned=false;
                    if(ls.request==23 || ls.request==24){ls.mode=LS_EVADE_RECOVERY;ok=water_ls_play(ls.request==23?1065:1067,8,0);}
                    else ok=water_ls_idle();
                }
            } else if(ls.mode==LS_EVADE_RECOVERY && done)ok=water_ls_idle();
        }
    }
    ls.previous_tokens=tokens;memcpy(ls.previous_common,ls.common,sizeof ls.common);
    if(!ok){water_ls_cancel();s.fault=true;event("water longsword native operation failed");}
    return true;
}
