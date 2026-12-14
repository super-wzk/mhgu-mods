/* JP96 type12. Source recipes own notes/performance; native GU owns combat and buffs. */
#include "../build/weapon-huntinghorn/motion-development/water_hh_data.h"
#include "../build/weapon-huntinghorn/motion-development/water_hh_roots.h"
static bool water_hh_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==12;
}
#include "water_hh_public.h"
static void water_hh_read_stick(void) {
    uint32_t manager=read32(MAIN+0x2126888);
    uint32_t controller=manager?manager+u32(manager+0x6b60)*0xb50:0;
    bool restricted=f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)!=0;
    hh.stick=controller && !restricted?water_ls_stick((int32_t)u32(controller+0x208),(int32_t)u32(controller+0x20c)):(WaterLsStick){0};
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;hh.camera_yaw=0;
    if(camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dz=f32(camera+104)-f32(camera+72);
        hh.camera_yaw=(uint16_t)(int)(.5f+atan2f(dx,dz)*65536/(2*PI));
    }
    /* JP28698F0 explicitly uses REC120/current body for type11; other
     * weapons use REC180/target. During a turn these are different sectors. */
    hh.direction_angle=(uint16_t)(hh.stick.angle-(u32(s.actor+0x2540)==0?(uint16_t)(s.target_yaw-hh.camera_yaw):0));
}
static void water_hh_clear_contact(void) {
    for(unsigned slot=0;slot<2;slot++) {
        unsigned offset=slot*0xb8;
        if(hh.contact_owned[slot] && u16(s.actor+0x3054+offset)==hh.serial[slot])
            *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
        hh.contact_owned[slot]=false;
    }
}
static void water_hh_cancel(void) {
    water_hh_fx_action_stop(s.actor);
    if(water_hh_active())hh.interrupts++;
    if(hh.mode==HH_EVADE || hh.mode==HH_EVADE_RECOVERY)water_evade_window_cancel();
    water_hh_clear_contact();hh.mode=HH_OFF;hh.logical=0;hh.table=0;hh.row_override=false;
    hh.chord=(WaterAttackChord){0};hh.previous_tokens=0;
    memset(hh.common,0,sizeof hh.common);memset(hh.previous_common,0,sizeof hh.previous_common);
    hh.drawn=(u8(s.actor+0x2749)&1)!=0;hh.b_input=(WaterLsBInput){0};hh.b_tokens=0;
}
static bool water_hh_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    hh.drawn=draw;
    return true;
}
static bool water_hh_geometry_bind(void) {
    if(hh_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1600,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    hh_geometry=r;return true;
}
static bool water_hh_bind(void) {
    uint32_t r=0,a=s.actor;
    if(hh_resource && hh_resource==hh_validated_resource && hh.bank>=8 && hh.bank<16 &&
       u32(a+0xf04+hh.bank*4)==hh_resource)return true;
    if(!hh_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1568,1};
        if(!fn || !call(fn,args,4,NULL,0,&hh_resource) || !hh_resource)return false;
        if(!(read32(hh_resource+0x50)&1)) {
            invoke(0x887660,hh_resource,0,0,0,&r);hh_resource=0;return false;
        }
    }
    if(hh_resource!=hh_validated_resource) {
        for(unsigned clip=0;clip<sizeof water_hh_motions/sizeof water_hh_motions[0];clip++)
            if(!invoke(0xb49e54,hh_resource,clip,0,0,&r) || !r)return false;
        hh_validated_resource=hh_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==hh_resource){hh.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,hh_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=hh_resource)return false;
    hh.bank=available;return true;
}
static void water_hh_prewarm(void) {
    if(s.actor_valid && scratch && water_hh_type(s.actor)) {
        (void)water_hh_bind();(void)water_hh_geometry_bind();
        water_hh_audio_prewarm(s.actor);
    }
}
static bool water_hh_play_flags(unsigned logical,float blend,float start,unsigned source_flags) {
    unsigned clip=water_hh_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,hh.bank*1000+clip,2|(source_flags&1)};float fp[]={blend,start,1};
    /* JP2864D14 ->227873C uses the actor playback layer: positive blend+2
     * and a fresh blend-freeze policy on every install. GU53A1DC is its
     * counterpart (HH vtable+C4 ->2A1D8C). Calling53A06C directly leaves
     * 10F8 from the previous action, while2B72D4 uses it to time contact.
     * Source D10 bit0 maps to GU flag1: advance during blend when set.
     * Flag2 keeps281EF8 from integrating native root motion a second time;
     * water_hh_move already owns the source root displacement and pitch. */
    if(!call(MAIN+0x53a1dc,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=hh.bank*256+clip)return false;
    hh.logical=logical;hh.clip=clip;hh.previous=start;s.plays++;return true;
}
static bool water_hh_play(unsigned logical,float blend,float start) {
    return water_hh_play_flags(logical,blend,start,0);
}
static const WaterHhRecipe *water_hh_recipe(unsigned request) {
    for(unsigned i=0;i<54;i++)
        if(water_hh_recipes_runtime[hh.silent?1:0][i].request==request)return &water_hh_recipes_runtime[hh.silent?1:0][i];
    return NULL;
}
static bool water_hh_submit(unsigned index,unsigned slot,unsigned flags) {
    const WaterHhAttack *row=NULL;uint32_t native=0,r=0;
    for(unsigned i=0;i<sizeof water_hh_attacks/sizeof water_hh_attacks[0];i++)
        if(water_hh_attacks[i].source==index)row=&water_hh_attacks[i];
    if(!row || slot>=2 || !water_hh_geometry_bind() || !invoke(0x2a8a88,s.actor,0,0,0,&native) || !span(native,56))return false;
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_hh_attack_mask[i]?row->mapped[i]:base[i];
    hh.row_override=true;hh.contact_slot=slot;
    uint32_t previous_geometry=u32(s.actor+0x319c);put32(s.actor+0x319c,hh_geometry);
    uint32_t contact=s.actor+0x3020+slot*0xb8;
    uint32_t args[]={s.actor,s.actor,s.actor,0,contact,1,0,flags};
    bool ok=call(MAIN+0x2b72d4,args,8,NULL,0,&r);
    put32(s.actor+0x319c,previous_geometry);hh.row_override=false;
    if(ok) {
        hh.source_row[slot]=index;hh.contact_owned[slot]=true;
        hh.serial[slot]=u16(contact+0x34);hh.feedback_consumed[slot]=false;
        *(uint8_t*)(GB+contact+6)=255;hh.attacks++;
    }
    return ok;
}
static bool water_hh_idle_blend(float blend) {
    water_hh_clear_contact();hh.mode=HH_IDLE;hh.table=0x102bef14;hh.returns++;
    hh.b_input.state=0;hh.swim_remaining=0;
    return water_hh_play(1050,blend,0);
}
static bool water_hh_idle(void){return water_hh_idle_blend(4);}
static bool water_hh_swim(void) {
    if(hh.logical==1053)return true;
    water_hh_clear_contact();hh.mode=HH_IDLE;hh.table=0x102bef14;hh.swim_remaining=20;
    if(!water_hh_play(1053,4,0))return false;
    uint32_t args[]={s.actor},r=0;float rate[]={water_swim_rate(9)};
    return call(MAIN+0x53a0f8,args,1,rate,1,&r);
}

#include "water_hh_songs.h"
static bool water_hh_notes_clear(void){
 memset(hh.notes,0,sizeof hh.notes);hh.note_count=0;hh.encore_recipe=0;
 memset((void*)(GB+s.actor+0x3325),0,8);
 /* JP28D96A4 notifies the GUI as well. GU11C51E0..51F4 uses the
  * native clear animation queue after clearing actor notes. */
 uint32_t result=0;
 return !(u32(s.actor+0x13cc)&1) || invoke(0x666e58,0,0,0,0,&result);
}
static void water_hh_notes_import(void) {
    /* Land/native and water use the same four colour bytes. Import the actual
     * queue when taking ownership; GU double-note markers have no JP96 owner. */
    hh.note_count=0;
    for(unsigned i=0;i<4;i++) {
        hh.notes[i]=u8(s.actor+0x3325+i);
        if(hh.notes[i])hh.note_count++;
        *(uint8_t*)(GB+s.actor+0x3329+i)=0;
    }
}
/* GU13F2B8 recipes/effects and hue groups are byte-identical to JP96; the
 * equipment record loader below selects the actual equipped horn's group. */
static bool water_hh_note_add(unsigned index) {
    if(index>=3)return false;
    uint32_t fn=read32(u32(s.actor)+0x15c),colour[3]={0};
    for(unsigned i=0;i<3;i++) {
        uint32_t args[]={s.actor,27+i};
        if(!fn || !call(fn,args,2,NULL,0,&colour[i]))return false;
    }
    unsigned group=50;
    for(unsigned g=0;g<50;g++)if(colour[0]==water_hh_notes[g][0] && colour[1]==water_hh_notes[g][1] && colour[2]==water_hh_notes[g][2]){group=g;break;}
    if(group>=50)return false;
    water_hh_note(hh.notes,group,index);hh.note_count++;
    water_hh_fx_note(s.actor,colour[index]);
    water_hh_audio_note(s.actor,index);
    for(unsigned i=0;i<4;i++){*(uint8_t*)(GB+s.actor+0x3325+i)=hh.notes[i];*(uint8_t*)(GB+s.actor+0x3329+i)=0;}
    /* GU11C93F0 also publishes the note: the HUD owns a separate queue,
     * advanced by666D70 ->64A7A4 ->649DD4 ->64AA54, not actor3325.
     * JP28D66C8..6720 likewise notifies only the locally controlled actor.
     * Keep source recognition; do not run GU's double-note producer. */
    put32(s.actor+0x2514,u32(s.actor+0x2514)|0x20);putf(s.actor+0x333c,10);
    if(u32(s.actor+0x13cc)&1) {
        unsigned recipe=0,mask=0;uint32_t result=0;
        if(!water_hh_recognize(hh.notes,&recipe,&mask))mask=0;
        if(!invoke(0x666d70,colour[index],mask,0,0,&result))return false;
    }
    return true;
}
static bool water_hh_shell(unsigned subtype) {
 /* JP28DB290 ->2187F98 ->27DADC0: subtype6, lifetime100,
  * source row6/group2 sphere200, position +yaw*[0,0,200]. */
 return subtype==6 && water_hh_geometry_bind() &&
     water_hm_wave_spawn(hh_geometry,water_hh_wave_attack,100,true,true);
}
static bool water_hh_events_step(void) {
 const WaterHhRecipe *r=water_hh_recipe(hh.request);if(!r)return true;
 const WaterHhSegment *seg=&r->segment[hh.segment];
 float frame=seg->clock?hh.performance_clock:f32(s.actor+0x500);
 while(hh.event<r->events) {
  const WaterHhEvent *e=&water_hh_events[r->offset+hh.event];
  if(e->segment!=hh.segment || e->frame>frame)break;
  hh.event++;
  if(e->kind==1)hh.table=e->a;
  else if(e->kind==2){if(!water_hh_submit(e->a,0,e->b))return false;}
  else if(e->kind==3){if(!water_hh_note_add(e->a))return false;}
  else if(e->kind==6){if(!water_hh_shell(e->a))return false;}
  else if(e->kind==4){unsigned keep=hh.encore_recipe;if(!water_hh_notes_clear())return false;if(!hh.encore && seg->clock)hh.encore_recipe=keep;}
  else if(e->kind==5) {
   unsigned recipe=hh.encore?hh.encore_recipe:hh.recipe;
   if(!water_hh_song_commit(recipe))return false;
   if(!hh.encore)hh.encore_recipe=recipe;
  }
 }
 return true;
}
static bool water_hh_segment(void) {
 const WaterHhRecipe *r=water_hh_recipe(hh.request);const WaterHhSegment *p=&r->segment[hh.segment];
 if(p->clock)hh.performance_clock=0;
 return water_hh_play_flags(p->motion,(float)p->blend,(float)p->start,p->flags) && water_hh_events_step();
}
static bool water_hh_request(unsigned request) {
 water_hh_clear_contact();hh.starts++;hh.request=request;hh.segment=0;hh.strike=0;hh.event=0;
 hh.table=0;hh.command_table=0;memset(hh.buffered,0,sizeof hh.buffered);hh.contact_seen=false;
 if(request==2){hh.mode=HH_DRAW;return water_hh_equipment(true) && water_hh_play(1051,4,0);}
 if(request==1046 || request==1083){hh.mode=HH_SHEATHE;return water_hh_equipment(false) && water_hh_play(request==1046?1052:1057,4,0);}
 hh.encore=request==85 || request==86;
 unsigned mask=0;hh.silent=!hh.encore && !water_hh_recognize(hh.notes,&hh.recipe,&mask);
 if(!water_hh_recipe(request))return false;
 if(!(u8(s.actor+0x2749)&1) && !water_hh_equipment(true))return false;
 hh.mode=HH_ACTION;return water_hh_segment();
}
static bool water_hh_evade(unsigned request) {
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 25:motion=1061;break;case 26:motion=1060;break;
        case 27:motion=1062;break;case 100:motion=1068;break;
        case 101:motion=1069;break;
        default:return false;
    }
    water_hh_clear_contact();hh.mode=HH_EVADE;hh.request=request;hh.table=0;
    /* JP2894B48..B68 resets chooser state on every action install, including
     * another evade with the same table. A queued B belongs to that action. */
    hh.command_table=0;
    hh.chord=(WaterAttackChord){0};hh.starts++;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    if(!water_hh_play(motion,request>=100?2:4,0) || !water_evade_window_begin())return false;
    return true;
}

static uint32_t water_hh_tokens(unsigned latch,uint16_t fresh,uint16_t held,unsigned magnitude) {
 uint32_t t=0;if(fresh&0x80)t|=(1u<<6)|(1u<<8);
 if(latch&11)t|=1u<<7;
 if(latch&8)t|=(1u<<(magnitude>=12000?4:5))|(1u<<13)|(1u<<14);
 if(latch&1)t|=(1u<<(magnitude>=12000?0:1))|(1u<<9)|(1u<<10);
 else if(latch&2)t|=(1u<<3)|(1u<<11);
 if(held&0x8000)t|=(1u<<2)|(1u<<12);
 return t;
}
static bool water_hh_common_has(unsigned token) {
    return token<96 && ((hh.common[token/32]|hh.previous_common[token/32])&(1u<<(token%32)));
}
static void water_hh_common_produce(uint16_t fresh,uint16_t source_held,unsigned latch,bool moving,uint16_t angle) {
    memset(hh.common,0,sizeof hh.common);
    if(fresh&0x10)hh.common[0]|=(1u<<13)|(1u<<14);
    if(latch&1)hh.common[0]|=(1u<<10)|(1u<<11);
    if(source_held&0x80) {
        if(latch&8)hh.common[0]|=(1u<<18)|(1u<<19)|(1u<<15)|(1u<<16);
        else if(latch&1)hh.common[0]|=(1u<<15)|(1u<<16);
    }
    if(fresh&0x80) {
        hh.common[0]|=(1u<<4)|(1u<<25);
        if(moving || hh.stick.magnitude>=50) {
            /* JP28699D8 produces the vertical and lateral sectors separately.
             * Diagonal endpoints may carry both; the source table resolves
             * priority. Unprojected vertical sectors require12000, projected
             * ones use28698F0's50 gate, just like the lateral sectors. */
            if(u32(s.actor+0x2540)==0 || hh.stick.magnitude>=12000) {
                if(angle>=0xa38e && angle<=0xdc72)hh.common[2]|=1u<<1;
                else if(angle>=0x238e && angle<=0x5c72)hh.common[2]|=1u;
            }
            if(angle>=0xdc72 || angle<=0x238e)hh.common[2]|=1u<<4;
            else if(angle>=0x5c72 && angle<=0xa38e)hh.common[2]|=1u<<5;
        }
    }
    if(hh.b_tokens&1)hh.common[1]|=1u;
    if(hh.b_tokens&2)hh.common[1]|=2u;
    if(hh.b_tokens&4)hh.common[2]|=1u<<(79-64);
}
static bool water_hh_extra(unsigned extra) {
    switch(extra) {
        case 0:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        case 57: {
            unsigned grade=255;
            return !hh.contact_seen && water_gl_contact_grade(&grade) && (grade<=1 || grade==5);
        }
        case 64:{unsigned length=0;for(unsigned i=0;i<4;i++)length+=water_hh_recipes[hh.recipe][i]!=0;return length>=3;}
        case 75:return true; /* JP chooser timing adjustment is HUD-key dependent; ordinary pad uses raw windows. */
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t r=0,q=read32(MAIN+0x188ad90);
            return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
        }
        case 0x401c:return hh.mode==HH_IDLE && hh.swim_remaining<=0;
        default:return false;
    }
}
static bool water_hh_commands_step(uint32_t tokens,bool moving,bool *taken) {
    *taken=false;float frame=f32(s.actor+0x500);
    if(hh.command_table!=hh.table){hh.command_table=hh.table;memset(hh.buffered,0,sizeof hh.buffered);}
    for(unsigned i=0;i<sizeof water_hh_commands/sizeof water_hh_commands[0];i++) {
        const WaterHhCommand *c=&water_hh_commands[i];
        if(c->table!=hh.table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        unsigned condition=c->condition&0x3fff;bool match=false;
        if(condition==0)match=true;
        else if(condition==25 || condition==26 || condition==29)match=c->token<32 &&
            ((tokens|hh.previous_tokens)&(1u<<c->token)) && (condition!=29 || moving);
        else if(condition==22 || condition==23)match=water_hh_common_has(c->token) && (condition!=23 || moving);
        else if(condition==9)match=hh.stick.magnitude>=25000;
        if(match && condition==26) {
            uint16_t angle=hh.direction_angle;
            match=hh.stick.magnitude>=50 && (c->direction==0x08000000u?(angle>=0x6000 && angle<=0xa000):c->direction==0x04000000u?(angle>=0xe000 || angle<=0x2000):false);
        }
        if(match)hh.buffered[i]=1;
        if(frame<c->lo)continue;
        match=match || (c->buffer>0 && hh.buffered[i]);
        if(!match || ((c->condition&0x8000) && !water_hh_extra(c->extra)))continue;
        if(c->group==137 || c->group==139 || (c->group==0 && c->request==158)) {
            bool accepted=false;
            if(!water_hh_public_request(c->request,&accepted))return false;
            if(accepted){*taken=true;return true;}
            continue;
        }
        /* Shared JP289F150/286C0E4 command orientation precedes the
         * weapon handler. Preserve pitch only for source flag80. */
        WaterGlRequestAngles angles=water_gl_request_angles(c->flags,(c->condition&0x4000)!=0,
            hh.stick.magnitude,hh.stick.angle,u32(s.actor+0x2540)==0,
            hh.camera_yaw,s.target_yaw,s.target_pitch);
        s.target_yaw=angles.yaw;s.target_pitch=angles.pitch;
        if(c->group==1 && c->request==6){*taken=true;return water_hh_swim();}
        if(c->group==4){*taken=true;return water_hh_request(c->request);}
        if(c->group==0 && (c->request==46 || c->request==83)) {
            *taken=true;return water_hh_request(1000+c->request);
        }
        if(c->group==0 && (c->request==23 || c->request==24 || c->request==25 || c->request==26 || c->request==27 || c->request==100 || c->request==101)) {
            *taken=true;return water_hh_evade(c->request);
        }
        if(c->group==6 && c->request==35) {
            uint32_t r=0;*taken=true;water_hh_cancel();s.reaction_pending=true;
            return invoke(0x2ab670,s.actor,64,26,0,&r);
        }
    }
    return true;
}
static bool water_hh_move(float tick,float current,bool moving) {
    WaterHhRoot root=water_hh_root(hh.clip);float before[3]={0},after[3]={0};
    if(!root.count)return false;
    float frames[]={hh.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)(k?after:before)[c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    float local[3];
    for(unsigned i=0;i<3;i++){local[i]=after[i]-before[i];if(current<hh.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];}
    (void)moving;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    /* JP28C77AC ->28DCEE8, drawn swim only: rotate [0,0,8] by body
     * yaw, then add delta30*.5. This is horizontal displacement, not an
     * animation-rate multiplier, and applies to both self-improvement tiers. */
    float self=hh.mode==HH_IDLE && hh.logical==1053 &&
        (u32(s.actor+0x2858)&1) && u8(s.actor+0x29dc)?4*dt:0;
    stop_water_velocity();putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    if(self){putf(s.actor+0x1010,f32(s.actor+0x1010)+self*sinf(yaw)/dt);putf(s.actor+0x1018,f32(s.actor+0x1018)+self*cosf(yaw)/dt);}
    hh.previous=current;uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static bool water_hh_tick(float tick) {
    if(!water_hh_type(s.actor)){if(water_hh_active())water_hh_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()){if(water_hh_active()){stop_water_velocity();return true;}return false;}
#endif
    uint32_t a=s.actor,r=0;uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r),sh=water_attack_from_gu(held,(uint16_t)r);
    if(held&0x1000)sh|=0x8000;
    water_hh_read_stick();bool moving=hh.stick.magnitude>=12000;
    uint16_t angle=hh.direction_angle;
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    hh.b_tokens=water_ls_b_step(&hh.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:0,tick*.5f,hh.stick);
    uint8_t latch=water_attack_chord(&hh.chord,sf,sh,tick*.5f);
    uint32_t tokens=water_hh_tokens(latch,sf,sh,hh.stick.magnitude);
    water_hh_common_produce(fresh,sh,latch,moving,angle);
    if(!water_hh_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        bool travelling=s.clip==1 || s.clip==9 || s.clip==19 || s.clip==94;
        /* Original common chooser102B8290/102B8FB0,24 executed HH cases:
         * stationary R+X/R+X+A ->72; swimming X/R+X ->64;
         * swimming R+X+A ->72. */
        bool draw_spirit=(sh&0x80) && (latch&(travelling?8:9));
        if(!drawn && !(latch&1) && !draw_spirit){hh.previous_tokens=tokens;memcpy(hh.previous_common,hh.common,sizeof hh.common);return false;}
        if(!release_running() || !water_hh_bind()){s.fault=true;return true;}
        water_hh_notes_import();
        hh.drawn=drawn;
        s.clip=~0u;
        bool ok=drawn?water_hh_idle():draw_spirit?water_hh_request(72):water_hh_request(travelling?64:2);
        /* Entering the drawn owner must not consume the input which caused
         * the handoff. JP idle's102BEF14 chooser accepts it in this update. */
        if(ok && drawn) {
            bool taken=false;
            ok=water_hh_commands_step(tokens,moving,&taken);
        }
        hh.previous_tokens=tokens;memcpy(hh.previous_common,hh.common,sizeof hh.common);
        if(!ok)s.fault=true;
        stop_water_velocity();return true;
    }
    float current=f32(a+0x500);bool done=complete(),ok=true,taken=false;
    if(hh.swim_remaining>0)hh.swim_remaining-=tick*.5f;
#ifdef MHGU_GUEST_NRO
    bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
    bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
    bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0,down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
    if(hh.mode==HH_IDLE) {
        bool swim_moving=hh.stick.magnitude>=25000;
        if(hh.logical==1053 && swim_moving)water_swim_target(true,true,up,down);
        water_turn(0x444,0x16c,tick);
        ok=water_hh_move(tick,current,false);
        if(ok)ok=water_hh_commands_step(tokens,moving,&taken);
        if(hh.public_active)return true;
        if(ok && !taken) {
            if(hh.logical==1053 && !swim_moving && hh.swim_remaining<=0) {
                ok=water_hh_idle_blend(10);
            }
        }
    } else {
        if(hh.mode!=HH_EVADE || hh.request==27)water_turn(0x444,0x16c,tick);
        ok=water_hh_move(tick,current,false);
        if(ok && hh.mode==HH_ACTION) {
            const WaterHhRecipe *r=water_hh_recipe(hh.request);
            if(r->segment[hh.segment].clock)hh.performance_clock+=tick*.5f;
            ok=water_hh_events_step();

        }
        if(ok && !taken && hh.table)ok=water_hh_commands_step(tokens,moving,&taken);
        if(ok && !taken && hh.mode==HH_ACTION && !hh.contact_seen) {
            unsigned grade=255;
            if(!water_gl_contact_grade(&grade))ok=false;
            else if(grade<=5)hh.contact_seen=true;
        }
        if(ok && !taken) {
            if(hh.mode==HH_ACTION) {
                const WaterHhRecipe *recipe=water_hh_recipe(hh.request);
                if(hh.segment+1<recipe->count && (recipe->segment[hh.segment].clock?hh.performance_clock>=recipe->segment[hh.segment].end:recipe->segment[hh.segment].end>=0?current>=recipe->segment[hh.segment].end:done)){hh.segment++;ok=water_hh_segment();}
                else if(recipe->segment[hh.segment].clock?hh.performance_clock>=recipe->segment[hh.segment].end:recipe->segment[hh.segment].end>=0?current>=recipe->segment[hh.segment].end:done)ok=recipe->follow?water_hh_request(recipe->follow):water_hh_idle();
            } else if(hh.mode==HH_DRAW && done)ok=water_hh_idle();
            else if(hh.mode==HH_SHEATHE && done) {
                water_hh_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
            } else if(hh.mode==HH_EVADE) {
                water_evade_window_tick(tick);if(hh.request==27)water_turn(0x71c,0x71c,tick);
                if(done) {
                    s.evade_timer_owned=false;
                    if(hh.request==23 || hh.request==24){hh.mode=HH_EVADE_RECOVERY;ok=water_hh_play(hh.request==23?1065:1067,8,0);}
                    else ok=water_hh_idle();
                }
            } else if(hh.mode==HH_EVADE_RECOVERY && done)ok=water_hh_idle();
        }
    }
    hh.previous_tokens=tokens;memcpy(hh.previous_common,hh.common,sizeof hh.common);
    if(!ok){water_hh_cancel();s.fault=true;event("water hunting horn native operation failed");}
    return true;
}
