/* JP96 type2 water adapter; shared GU execution path, source Hammer graph. */
#include "../build/weapon-hammer/motion-development/water_hm_data.h"
#include "../build/weapon-hammer/motion-development/water_hm_roots.h"
static bool water_hm_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==2;
}

static bool water_hm_scope(uint32_t actor) {
    return owned(actor) && water_hm_type(actor) && !forced(actor) && u8(actor+0x1054)==s.area;
}

static void water_hm_read_stick(void) {
    uint32_t manager=read32(MAIN+0x2126888);
    uint32_t controller=manager?manager+u32(manager+0x6b60)*0xb50:0;
    bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
    hm.stick=controller && !restricted?water_ls_stick((int32_t)u32(controller+0x208),(int32_t)u32(controller+0x20c)):(WaterLsStick){0};
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;hm.camera_yaw=0;
    if(camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dz=f32(camera+104)-f32(camera+72);
        hm.camera_yaw=(uint16_t)(int)(.5f+atan2f(dx,dz)*65536/(2*PI));
    }
    /* Reuse GL's verified option semantics: GU2540 stores the raw option;
     * JP286B640 stores its inverse inREC279. Hammer uses targetREC180. */
    hm.direction_angle=water_hm_relative_angle(hm.stick.angle,u32(s.actor+0x2540)==0,s.target_yaw,hm.camera_yaw);
}

static void water_hm_clear_contact(void) {
    unsigned offset=hm.contact_slot*0xb8;
    if(hm.contact_owned && u16(s.actor+0x3054+offset)==hm.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    hm.contact_owned=false;
}

static void water_hm_cancel(void) {
    water_hm_fx_stop(s.actor);
    if(water_hm_active())hm.interrupts++;
    if(hm.mode==HM_EVADE || hm.mode==HM_EVADE_RECOVERY)water_evade_window_cancel();
    water_hm_clear_contact();hm.mode=HM_OFF;hm.logical=0;hm.table=0;hm.row_override=false;
    hm.charge=(WaterHmCharge){0};hm.spin_remaining=hm.spin_passes=0;hm.charge_release_pending=false;
    hm.chord=(WaterAttackChord){0};hm.previous_tokens=0;
    memset(hm.common,0,sizeof hm.common);memset(hm.previous_common,0,sizeof hm.previous_common);
    hm.drawn=(u8(s.actor+0x2749)&1)!=0;
    hm.b_input=(WaterLsBInput){0};hm.b_tokens=0;
}

static bool water_hm_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    hm.drawn=draw;return true;
}

static bool water_hm_geometry_bind(void) {
    if(hm_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1376,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    hm_geometry=r;return true;
}

static bool water_hm_bind(void) {
    uint32_t r=0,a=s.actor;
    if(hm_resource && hm_resource==hm_validated_resource && hm.bank>=8 && hm.bank<16 &&
       u32(a+0xf04+hm.bank*4)==hm_resource)return true;
    if(!hm_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1344,1};
        if(!fn || !call(fn,args,4,NULL,0,&hm_resource) || !hm_resource)return false;
        if(!(read32(hm_resource+0x50)&1)) {
            invoke(0x887660,hm_resource,0,0,0,&r);hm_resource=0;return false;
        }
    }
    if(hm_resource!=hm_validated_resource) {
        for(unsigned clip=0;clip<39;clip++)
            if(!invoke(0xb49e54,hm_resource,clip,0,0,&r) || !r)return false;
        hm_validated_resource=hm_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==hm_resource){hm.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,hm_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=hm_resource)return false;
    hm.bank=available;return true;
}

static void water_hm_prewarm(void) {
    if(s.actor_valid && scratch && water_hm_type(s.actor)) {
        (void)water_hm_bind();(void)water_hm_geometry_bind();
        water_hm_audio_prewarm(s.actor);water_hm_fx_prewarm();
    }
}

static bool water_hm_play(unsigned logical,float blend,float start) {
    unsigned clip=water_hm_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,hm.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=hm.bank*256+clip)return false;
    hm.logical=logical;hm.clip=clip;hm.previous=start;hm.event_previous=start;s.plays++;return true;
}

static const WaterHmRecipe *water_hm_recipe(unsigned request) {
    return request>=30 && request<=57?&water_hm_recipes[request-30]:NULL;
}

static bool water_hm_submit(int source_index,unsigned variant) {
    unsigned index=(unsigned)abs(source_index);const WaterHmAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_hm_attacks/sizeof water_hm_attacks[0];i++)
        if(water_hm_attacks[i].source==index)row=&water_hm_attacks[i];
    uint32_t native=0,r=0;
    if(!row || !water_hm_geometry_bind() || !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
    water_hm_clear_contact();
    uint8_t *copy=(void*)(GB+scratch+448);
    for(unsigned i=0;i<56;i++)copy[i]=row->mapped[i];
    hm.row_template=row->host;hm.row_override=true;
    unsigned draw_flag=u8(s.actor+0x2749)&8;
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
    /* JP287D754: variant0 flags7; other variants flags4. */
    uint32_t previous_geometry=u32(s.actor+0x319c);
    put32(s.actor+0x319c,hm_geometry);
    bool ok=invoke(0x2b7240,s.actor,0,row->host,variant?1:0,&r);
    put32(s.actor+0x319c,previous_geometry);
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=(uint8_t)((u8(s.actor+0x2749)&~8u)|draw_flag);
    hm.row_override=false;
    if(ok) {
        hm.source_row=index;hm.contact_slot=0;hm.contact_owned=true;
        hm.contact_serial=u16(s.actor+0x3054);hm.feedback_consumed=false;
        *(uint8_t*)(GB+s.actor+0x3026)=255;hm.attacks++;
    }
    return ok;
}

static bool water_hm_public_request(unsigned request,bool *accepted) {
    *accepted=false;uint32_t a=s.actor,r=0,q=read32(MAIN+0x188ad90);unsigned group=1,slot=18;
    if(request==248) {
        if(!invoke(0x2b98dc,a,0,0,0,&r))return false;group=2048;slot=r;
    } else if(request==246) {
        unsigned phase=u8(q+0x50);if(phase!=4 && phase!=5 && phase!=6 && phase!=7 && phase!=9)return true;
        uint32_t special=0,alternate=0,entry=read32(u32(a)+0x270);
        if(!entry || !call(entry,&a,1,NULL,0,&special))return false;
        if(special==1){group=1;slot=186;}
        else {
            entry=read32(u32(a)+0x310);
            if(!entry || !call(entry,&a,1,NULL,0,&alternate))return false;
            group=512;
            if(phase==4 || phase==9)slot=alternate==1?3:2;
            else if(phase==7)slot=alternate==1?10:9;
            else if(alternate==1){group=4;slot=19;}
            else slot=phase==5?4:5;
        }
    }
    if(!release_running())return false;
    water_hm_cancel();stop_water_velocity();s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
    put32(a+0xfe8,0);orientation(a,0);*(uint8_t*)(GB+a+0x2505)=0;
    if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
    hm.public_active=true;*accepted=true;return true;
}

static bool water_hm_idle_blend(float blend) {
    hm.charge_release_pending=false;
    water_hm_clear_contact();hm.mode=HM_IDLE;hm.table=0x102af784;hm.returns++;
    hm.b_input.state=0;hm.swim_remaining=0;
    return water_hm_play(1050,blend,0);
}

static bool water_hm_idle(void){return water_hm_idle_blend(4);}

static bool water_hm_swim(void) {
    if(hm.logical==1053)return true;
    water_hm_clear_contact();hm.mode=HM_IDLE;hm.table=0x102af784;hm.swim_remaining=20;
    if(!water_hm_play(1053,4,0))return false;
    uint32_t args[]={s.actor},r=0;float rate[]={water_swim_rate(9)};
    return call(MAIN+0x53a0f8,args,1,rate,1,&r);
}

static bool water_hm_strikes(void) {
    const WaterHmRecipe *r=water_hm_recipe(hm.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(hm.strike<r->strikes) {
        const WaterHmStrike *e=&r->strike[hm.strike];
        if(e->segment!=hm.segment || frame<e->frame)break;
        if(!water_hm_submit(e->row,e->variant))return false;
        hm.strike++;
    }
    if(hm.request==53 && frame>=74 && !water_hm_wave_fire())return false;
    return true;
}

static bool water_hm_segment(void) {
    const WaterHmRecipe *r=water_hm_recipe(hm.request);
    const WaterHmSegment *p=&r->segment[hm.segment];hm.table=p->table;
    return water_hm_play(p->motion,(float)p->blend,(float)p->start) && water_hm_strikes();
}

static bool water_hm_evade(unsigned request) {
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 25:motion=1061;break;case 26:motion=1060;break;
        case 27:motion=1062;break;case 100:motion=1068;break;
        case 101:motion=1069;break;default:return false;
    }
    water_hm_clear_contact();hm.mode=HM_EVADE;hm.request=request;hm.table=0;
    hm.chord=(WaterAttackChord){0};hm.starts++;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    return water_hm_play(motion,request>=100?2:4,0) && water_evade_window_begin();
}

static bool water_hm_common_has(unsigned token) {
    return token<96 && ((hm.common[token/32]|hm.previous_common[token/32])&(1u<<(token%32)));
}

static void water_hm_common_produce(uint16_t fresh,uint16_t source_held,unsigned latch,bool moving,uint16_t angle) {
    memset(hm.common,0,sizeof hm.common);
    if(fresh&0x10)hm.common[0]|=(1u<<13)|(1u<<14);
    if(latch&9)hm.common[0]|=(1u<<10)|(1u<<11);
    if(source_held&0x80) {
        if(latch&8)hm.common[0]|=(1u<<18)|(1u<<19)|(1u<<15)|(1u<<16);
        else if(latch&9)hm.common[0]|=(1u<<15)|(1u<<16);
    }
    if(source_held&0x80)hm.common[0]|=(1u<<17)|(1u<<28);
    if(fresh&0x80)hm.common[0]|=1u<<25;
    if(fresh&0x80) {
        hm.common[0]|=1u<<4;
        if(moving || hm.stick.magnitude>=50) {
            unsigned request=water_gs_evade_choice(true,true,angle);
            unsigned token=request==25?68:request==26?69:request==100?64:65;
            /* JP28699D8: side sectors use28698F0's raw-axis gate;
             * forward/back sectors use2869734's >=12000 gate. */
            if(token>=68 || hm.stick.magnitude>=12000)
                hm.common[token/32]|=1u<<(token%32);
        }
    }
    if(hm.b_tokens&1)hm.common[1]|=1u;
    if(hm.b_tokens&2)hm.common[1]|=2u;
    if(hm.b_tokens&4)hm.common[2]|=1u<<(79-64);
}

static bool water_hm_move(float tick,float current,bool moving) {
    WaterHmRoot root=water_hm_root(hm.clip);float before[3]={0},after[3]={0};
    if(!root.count)return false;
    float frames[]={hm.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)(k?after:before)[c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    float local[3];
    for(unsigned i=0;i<3;i++) {
        local[i]=after[i]-before[i];
        if(current<hm.previous) {
            int loop=water_hm_loops[hm.clip];unsigned index=loop>0?(unsigned)loop*2:0;
            local[i]+=root.xyz[root.count-1][i]-root.xyz[index][i];
        }
    }
    /* JP2880998/2880BF4: only moving release variants52/54's
     * stationary counterpart53 uses its separate variant0 (no additive kick).
     * Request52 is handler288087C variant1, from source frame30. */
    if(hm.request==52 && current>=30) local[2]+=18*sinf(current/24*90*6.2831854820251465f/360);
    (void)moving;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    stop_water_velocity();putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    hm.previous=current;uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}

static bool water_hm_charge_init(void) {
    static const unsigned skills[]={0x98,0x10a,0x11c,0x125};
    uint32_t result=0;bool focus=false,slow=false;
    for(unsigned i=0;i<4 && !focus;i++) {
        if(!invoke(0x2864c4,s.actor,skills[i],0,0,&result))return false;
        focus=result!=0;
    }
    if(!focus) {
        if(!invoke(0x2864c4,s.actor,0x99,0,0,&result))return false;
        slow=result!=0;
    }
    hm.charge=(WaterHmCharge){.threshold=water_hm_threshold(focus,slow)};
    return true;
}
static bool water_hm_request(unsigned request) {
    hm.charge_release_pending=false;
    water_hm_clear_contact();hm.starts++;hm.request=request;hm.segment=hm.strike=0;hm.wave_fired=false;
    hm.table=hm.command_table=0;
    if(request==2){hm.mode=HM_DRAW;return water_hm_equipment(true) && water_hm_play(1051,4,0);}
    if(request==1046 || request==1083) {
        hm.charge=(WaterHmCharge){0};hm.mode=HM_SHEATHE;
        return water_hm_equipment(false) && water_hm_play(request==1046?1052:1057,4,0);
    }
    const WaterHmRecipe *r=water_hm_recipe(request);if(!r)return false;
    if(request==41 || (request>=42 && request<=47)) {
        if(!water_hm_equipment(true))return false;
    }
    if(request>=42 && request<=47 && request!=44 && !water_hm_charge_init())return false;
    hm.mode=HM_ACTION;
    if(!water_hm_segment())return false;
    if(request==54) {
        hm.spin_remaining=water_hm_spin_cycles(hm.charge.level);hm.spin_passes=0;
        hm.table=0x102ad508;hm.strike=1;return water_hm_submit(34,0);
    }
    return true;
}
static bool water_hm_extra(unsigned extra) {
    switch(extra) {
        case 0:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 2:return hm.request!=55;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t r=0,q=read32(MAIN+0x188ad90);
            return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
        }
        case 0x401c:return hm.mode==HM_IDLE && hm.swim_remaining<=0;
        default:return false;
    }
}
static bool water_hm_commands_step(uint32_t tokens,bool moving,bool *taken) {
    *taken=false;float frame=f32(s.actor+0x500);
    if(hm.command_table!=hm.table){hm.command_table=hm.table;memset(hm.buffered,0,sizeof hm.buffered);}
    for(unsigned i=0;i<sizeof water_hm_commands/sizeof water_hm_commands[0];i++) {
        const WaterHmCommand *c=&water_hm_commands[i];
        if(c->table!=hm.table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        unsigned condition=c->condition&0x3fff;bool match=false;
        if(condition==0)match=true;
        else if(condition==25 || condition==29)match=c->token<32 &&
            ((tokens|hm.previous_tokens)&(1u<<c->token)) && (condition!=29 || moving);
        else if(condition==22 || condition==23)match=water_hm_common_has(c->token) && (condition!=23 || moving);
        else if(condition==8)match=hm.stick.magnitude>=12000;
        else if(condition==9)match=hm.stick.magnitude>=25000;
        if(match)hm.buffered[i]=1;
        if(frame<c->lo)continue;
        match=match || (c->buffer>0 && hm.buffered[i]);
        if(!match || ((c->condition&0x8000) && !water_hm_extra(c->extra)))continue;
        if(c->group==137 || c->group==139 || (c->group==0 && c->request==158)) {
            bool accepted=false;if(!water_hm_public_request(c->request,&accepted))return false;
            if(accepted){*taken=true;return true;}continue;
        }
        if(c->group==1 && c->request==6){*taken=true;return water_hm_swim();}
        if(c->group==4 || (c->group==132 && c->request==4)) {
            *taken=true;
            /* JP289E8C8,1017CCD8[type2]: special4 ->4:42 flags80. */
            return water_hm_request(c->group==132?42:c->request);
        }
        if(c->group==0 && (c->request==46 || c->request==83)) {
            *taken=true;return water_hm_request(1000+c->request);
        }
        if(c->group==0 && (c->request==23 || c->request==24 || c->request==25 || c->request==26 || c->request==27 || c->request==100 || c->request==101)) {
            *taken=true;return water_hm_evade(c->request);
        }
        if(c->group==6 && c->request==35) {
            uint32_t r=0;*taken=true;water_hm_cancel();s.reaction_pending=true;
            return invoke(0x2ab670,s.actor,64,26,0,&r);
        }
    }
    return true;
}
static bool water_hm_crossed(float before,float now,float threshold) {
    if(now>=before)return before<threshold && now>=threshold;
    return threshold>before || (water_hm_loops[hm.clip]<=threshold && now>=threshold);
}
static bool water_hm_feedback(bool *taken) {
    *taken=false;
    if(!hm.contact_owned || hm.feedback_consumed || u16(s.actor+0x3054)!=hm.contact_serial || u8(s.actor+0x3026)==255)return true;
    uint32_t grade=255;if(!invoke(0x2a87a8,s.actor,0,0,0,&grade))return false;
    if(grade>5)return true;
    hm.feedback_consumed=true;
    /* JP287D940:34..37,40..50,55 skip recoil. Other source requests can
     * recoil only at the resolved grade; native Mind's Eye still applies. */
    bool bounce=hm.request<=33 || hm.request==51 || hm.request==52 || hm.request==53 || hm.request==54 || hm.request>=56;
    if(grade<=1 && bounce){*taken=true;return water_hm_request(39);}
    return true;
}
static bool water_hm_charge_step(float dt,uint32_t tokens,bool moving,bool last_dispatch,bool *taken) {
    *taken=false;uint32_t a=s.actor,r=0;
    if(hm.logical!=1155 && hm.logical!=1156)return true;
    water_hm_charge_advance(&hm.charge,dt);
    /* Same continuous stamina/equipment interface as the baseline's source
     * swim drain. Source286648C uses half the native actor clock. */
    uint32_t args[]={a,0};float cost[]={-.5f};
    if(!call(MAIN+0x2a5ce4,args,2,cost,1,&r))return false;
    putf(a+10092,fmaxf(f32(a+10092),dt*2+1));
    if(hm.request==55 && !moving){*taken=true;return water_hm_request(44);}
    if((tokens|hm.previous_tokens)&(1u<<5) || f32(a+0x13e0)<=0) {
        unsigned request=water_hm_release(hm.charge.level,hm.request==55);*taken=true;
        if(last_dispatch) {
            /* JP28A30EC/3108 allow two handlers only. A request issued by
             * the second handler resets its table now, enters next update. */
            hm.request=request;hm.table=hm.command_table=0;hm.charge_release_pending=true;
            return true;
        }
        return water_hm_request(request);
    }
    return true;
}
static bool water_hm_charge_dispatch(float dt,uint32_t tokens,bool moving,bool *taken) {
    bool ok=water_hm_charge_step(dt,tokens,moving,false,taken);
    if(ok && *taken && hm.request==44) {
        /* JP28813CC ->2894FF4:55->44 requests a second handler with the
         * same REC580 clock. A phase2 windup handoff never enters here. */
        ok=water_hm_charge_step(dt,tokens,moving,true,taken);*taken=true;
    }
    return ok;
}
static bool water_hm_spin_step(float current,float dt,bool *taken) {
    *taken=false;if(hm.segment)return true;
    float before=hm.event_previous;bool ok=true;
    if(water_hm_crossed(before,current,26)){hm.strike++;ok=water_hm_submit(31,0);}
    if(ok && water_hm_crossed(before,current,52)){hm.strike++;ok=water_hm_submit(32,0);}
    if(ok && water_hm_crossed(before,current,44)) {
        hm.spin_passes+=dt;
        if(hm.spin_remaining && --hm.spin_remaining==0) {
            *taken=true;hm.segment=1;hm.table=0;hm.strike++;
            ok=water_hm_play(1163,0,0) && water_hm_submit(33,0);
        } else if(hm.spin_passes>=2)hm.table=0x102ad548;
    }
    return ok;
}
static bool water_hm_tick(float tick) {
    if(!water_hm_type(s.actor)){if(water_hm_active())water_hm_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()){if(water_hm_active()){stop_water_velocity();return true;}return false;}
#endif
    uint32_t a=s.actor,r=0;uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r),sh=water_attack_from_gu(held,(uint16_t)r);
    water_hm_read_stick();bool moving=hm.stick.magnitude>=12000;uint16_t angle=hm.direction_angle;
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    hm.b_tokens=water_ls_b_step(&hm.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,hm.stick);
    uint8_t latch=water_attack_chord(&hm.chord,sf,sh,tick*.5f);
    uint32_t tokens=water_hm_tokens(latch,sh);water_hm_common_produce(fresh,sh,latch,moving,angle);
    bool ok=true,taken=false,commands_checked=false;
    if(hm.charge_release_pending) {
        ok=water_hm_request(hm.request);stop_water_velocity();goto finish;
    }
    if(!water_hm_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        /*102B8290/102B8FB0 special9 ->1017CE7C[type2] ->43.
         * common18 accepts the three-key chord while moving; common15
         * accepts R+X only while stationary. Hammer has no guard branch. */
        bool draw_charge=(sh&0x80) && ((latch&8) || ((latch&1) && !moving));
        if(!drawn && !(latch&9) && !draw_charge)goto history;
        if(!release_running() || !water_hm_bind()){s.fault=true;return true;}
        hm.drawn=drawn;s.clip=~0u;
        ok=drawn?water_hm_idle():water_hm_request(draw_charge?43:moving?41:2);
        if(ok && drawn)ok=water_hm_commands_step(tokens,moving,&taken);
        if(ok && taken && hm.mode==HM_ACTION && (hm.request==44 || hm.request==55))
            ok=water_hm_charge_dispatch(tick*.5f,tokens,moving,&taken);
        stop_water_velocity();goto finish;
    }
    if(hm.mode==HM_ACTION && (hm.logical==1155 || hm.logical==1156)) {
        /* JP28A3090 runs the chooser before either typed handler. Starting
         * to move and releasing R together must use the moving selector. */
        commands_checked=true;ok=water_hm_commands_step(tokens,moving,&taken);
        if(!ok || hm.public_active)goto finish;
        if(taken && hm.request!=44 && hm.request!=55){stop_water_velocity();goto finish;}
        taken=false;
    }
    float current=f32(a+0x500);bool done=complete();
    if(hm.swim_remaining>0)hm.swim_remaining-=tick*.5f;
#ifdef MHGU_GUEST_NRO
    bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
    bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
    bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0,down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
    if(hm.mode==HM_IDLE || hm.request==55) {
        if(hm.stick.magnitude>=25000)water_swim_target(true,true,up,down);
    }
    if(hm.mode==HM_ACTION && hm.request==54 && !hm.segment) {
        /* JP2880F04/FD4 ->286A564->28698F0: raw-axis gate50,
         * inclusive left6000..A000, rightE000..2000. */
        int direction=water_hm_spin_direction(angle,hm.stick.magnitude);
        unsigned yaw=(uint16_t)(u16(a+0xfec)+direction*(int)(tick*.5f*192));
        s.target_yaw=(uint16_t)yaw;put32(a+0xfec,yaw);put32(a+0x14a0,yaw);orientation(a,(int16_t)s.pitch);
    } else if(hm.mode!=HM_EVADE || hm.request==27)water_turn(0x444,0x16c,tick);
    ok=water_hm_move(tick,current,moving);
    if(ok && hm.mode==HM_ACTION) {
        if(hm.request==54)ok=water_hm_spin_step(current,tick*.5f,&taken);
        else ok=water_hm_strikes() && water_hm_feedback(&taken);
        if(ok && !taken && ((hm.request>=42 && hm.request<=47) || hm.request==55))
            ok=water_hm_charge_dispatch(tick*.5f,tokens,moving,&taken);
    }
    if(ok && !taken && !commands_checked && hm.table) {
        ok=water_hm_commands_step(tokens,moving,&taken);
        if(ok && taken && hm.mode==HM_ACTION && (hm.request==44 || hm.request==55))
            ok=water_hm_charge_dispatch(tick*.5f,tokens,moving,&taken);
    }
    if(hm.public_active)goto finish;
    if(ok && !taken) {
        if(hm.mode==HM_IDLE) {
            if(hm.logical==1053 && hm.stick.magnitude<25000 && hm.swim_remaining<=0)ok=water_hm_idle_blend(10);
        } else if(hm.mode==HM_ACTION) {
            const WaterHmRecipe *recipe=water_hm_recipe(hm.request);
            if(done && hm.request!=55 && hm.segment+1<recipe->count){hm.segment++;ok=water_hm_segment();}
            else if(done && !((hm.request>=42 && hm.request<=47) || hm.request==55))ok=water_hm_idle();
        } else if(hm.mode==HM_DRAW && done)ok=water_hm_idle();
        else if(hm.mode==HM_SHEATHE && done) {
            water_hm_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
        } else if(hm.mode==HM_EVADE) {
            water_evade_window_tick(tick);if(hm.request==27)water_turn(0x71c,0x71c,tick);
            if(done) {
                s.evade_timer_owned=false;
                if(hm.request==23 || hm.request==24){hm.mode=HM_EVADE_RECOVERY;ok=water_hm_play(hm.request==23?1065:1067,8,0);}
                else ok=water_hm_idle();
            }
        } else if(hm.mode==HM_EVADE_RECOVERY && done)ok=water_hm_idle();
    }
    if(hm.logical==water_hm_motions[hm.clip])hm.event_previous=f32(a+0x500);
finish:
    if(!ok){water_hm_cancel();s.fault=true;event("water hammer native operation failed");}
history:
    hm.previous_tokens=tokens;memcpy(hm.previous_common,hm.common,sizeof hm.common);
    return water_hm_active() || !ok || taken;
}

