/* Native services reused from the pinned W3 baseline. */
#include "../build/weapon-lance/water_lance_data.h"
#include "../build/weapon-lance/water_lance_roots.h"
static bool water_lance_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==3;
}
static bool water_lance_scope(uint32_t actor) {
    return owned(actor) && water_lance_type(actor) && !forced(actor) && u8(actor+0x1054)==s.area;
}
static void water_lance_clear_contact(void) {
    unsigned offset=lance.contact_slot*0xb8;
    if(lance.contact_owned && u16(s.actor+0x3054+offset)==lance.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    lance.contact_owned=false;
}
static bool water_lance_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    lance.drawn=draw;return true;
}
static bool water_lance_geometry_bind(void) {
    if(lance_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1312,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    lance_geometry=r;return true;
}
static bool water_lance_bind(void) {
    uint32_t r=0,a=s.actor;
    if(lance_resource && lance_resource==lance_validated_resource && lance.bank>=8 && lance.bank<16 &&
       u32(a+0xf04+lance.bank*4)==lance_resource)return true;
    if(!lance_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1280,1};
        if(!fn || !call(fn,args,4,NULL,0,&lance_resource) || !lance_resource)return false;
        if(!(read32(lance_resource+0x50)&1)) {
            invoke(0x887660,lance_resource,0,0,0,&r);lance_resource=0;return false;
        }
    }
    if(lance_resource!=lance_validated_resource) {
        for(unsigned clip=0;clip<43;clip++)
            if(!invoke(0xb49e54,lance_resource,clip,0,0,&r) || !r)return false;
        lance_validated_resource=lance_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==lance_resource){lance.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,lance_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=lance_resource)return false;
    lance.bank=available;return true;
}
static bool water_lance_play(unsigned logical,float blend,float start) {
    unsigned clip=water_lance_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,lance.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=lance.bank*256+clip)return false;
    lance.logical=logical;lance.clip=clip;lance.previous=start;s.plays++;return true;
}
static const WaterLanceRecipe *water_lance_recipe(unsigned request) {
    return request>=35 && request<=71?&water_lance_recipes[request-35]:NULL;
}
static bool water_lance_submit(int source_index,unsigned variant) {
    unsigned index=(unsigned)abs(source_index);const WaterLanceAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_lance_attacks/sizeof water_lance_attacks[0];i++)
        if(water_lance_attacks[i].source==index)row=&water_lance_attacks[i];
    uint32_t native=0,r=0;
    if(!row || !water_lance_geometry_bind() || !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
    water_lance_clear_contact();
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_lance_attack_mask[i]?row->mapped[i]:base[i];
    lance.row_template=row->host;lance.row_override=true;
    unsigned draw_flag=u8(s.actor+0x2749)&8;
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
    /* Type3 variants0/1 share GU native flags7/5; rush flags are adapted below. */
    uint32_t previous_geometry=u32(s.actor+0x319c);
    put32(s.actor+0x319c,lance_geometry);
    bool ok;
    if(variant==2) {
        /* JP28612C0/2860558: 887 uses normal7 plus contact flag80.
         * Source800 has no consumer in those functions. GU variant2 is24,
         * and GU800 selects a different collision bit, so neither applies.
         * Use the exact native2B7240 constructor and virtual7C8 ABI. */
        unsigned flags=0x87|(source_index<0?0x10:0);
        uint32_t args[]={s.actor,s.actor,s.actor,0,s.actor+0x3020,1,row->host,flags};
        ok=call(MAIN+0x2b72d4,args,8,NULL,0,&r);
        uint32_t fn=read32(read32(s.actor)+0x7c8);
        uint32_t cb[]={s.actor,s.actor+0x3020,1,row->host,flags};
        if(ok)ok=fn && call(fn,cb,5,NULL,0,&r);
    } else ok=invoke(0x2b7240,s.actor,0,row->host,variant==1?1:0,&r);
    put32(s.actor+0x319c,previous_geometry);
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=(uint8_t)((u8(s.actor+0x2749)&~8u)|draw_flag);
    lance.row_override=false;
    if(ok) {
        lance.source_row=index;lance.contact_slot=0;lance.contact_owned=true;
        lance.contact_serial=u16(s.actor+0x3054);lance.feedback_consumed=false;
        *(uint8_t*)(GB+s.actor+0x3026)=255;lance.attacks++;
    }
    return ok;
}
static bool water_lance_strikes(void) {
    const WaterLanceRecipe *r=water_lance_recipe(lance.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(lance.strike<r->strikes) {
        const WaterLanceStrike *e=&r->strike[lance.strike];
        if(e->segment!=lance.segment || frame<e->frame)break;
        if(!water_lance_submit(e->row,e->variant))return false;
        lance.strike++;
    }
    return true;
}
static bool water_lance_segment(void) {
    const WaterLanceRecipe *r=water_lance_recipe(lance.request);
    const WaterLanceSegment *p=&r->segment[lance.segment];lance.table=p->table;
    return water_lance_play(p->motion,(float)p->blend,(float)p->start) && water_lance_strikes();
}
static void water_lance_root_sample(WaterLanceRoot root,float frame,float out[3]) {
    float t=fminf(fmaxf(frame*2,0),(float)root.count-1);
    unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
    for(unsigned k=0;k<3;k++)out[k]=root.xyz[i][k]+(root.xyz[j][k]-root.xyz[i][k])*(t-i);
}
static bool water_lance_integrate(float tick) {
    const float *local=lance.move_local;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch);
    float z=local[1]*sinf(pitch)+local[2]*cosf(pitch),dt=tick*.5f;
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static void water_lance_turn(float tick) {
 WaterGlTurn out=water_gl_turn_step((WaterGlTurn){u16(s.actor+0xfec),u16(s.actor+0xff0),
  (int16_t)s.pitch,lance.turn_lean},s.target_yaw,s.target_pitch,
  lance.mode==LANCE_IDLE || lance.mode==LANCE_GUARD_SWIM,tick);
 lance.turn_lean=out.lean;s.pitch=out.pitch;
 put32(s.actor+0xfec,out.yaw);put32(s.actor+0x14a0,out.yaw);
 put32(s.actor+0xfe8,(uint16_t)out.pitch);put32(s.actor+0xff0,out.roll);
}
static bool water_lance_guard_clear(void) {
 if(lance.overlay_owned) {
  uint32_t result=0,args[]={s.actor};float weight[]={0};
  lance.overlay_owned=false;putf(s.actor+0x4f8,1);
  if(!call(MAIN+0x53a454,args,1,weight,1,&result))return false;
 }
 if(!lance.guard_owned)return true;
 uint32_t r=0;lance.guard_owned=false;return invoke(0x28321c,s.actor,0,0x10,0,&r);
}
static bool water_lance_guard_overlay(void) {
 /* JP2884840 then28848B4: both native secondary calls occur, in order.
  * Source1006 is private clip0 in the verified43-motion bank. */
 uint32_t r=0;unsigned motions[]={1006,1055};float starts[]={0,128};
 lance.overlay_call=true;
 for(unsigned i=0;i<2;i++) {
  uint32_t args[]={s.actor,1,lance.bank*1000+water_lance_clip(motions[i]),0};
  float fp[]={2,starts[i],1};
  if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r){lance.overlay_call=false;return false;}
  lance.overlay_owned=true;
 }
 lance.overlay_call=false;return true;
}
static bool water_lance_contact_grade(unsigned *grade) {
 /* JP2899DB0 aggregates both active contacts. GU2A87A8 additionally applies
  * styles, contact flags and later-game skills, so it is not the source rule. */
 *grade=255;
 for(unsigned i=0;i<2;i++) {
  uint32_t contact=s.actor+0x3020+i*0xb8;unsigned value=u8(contact+6);
  if(u8(contact+5) && value!=255 && (*grade==255 || value>*grade))*grade=value;
 }
 if(*grade!=0)return true;
 /* Native base Mind's Eye87 and its equipment composites supply source24.
  * Each uses the same native skill query; do not import GU's bounce cycle88. */
 const unsigned skills[]={87,303,278,296};uint32_t r=0;
 for(unsigned i=0;i<sizeof skills/sizeof skills[0];i++) {
  if(!invoke(0x2864c4,s.actor,skills[i],0,0,&r))return false;
  if(r){*grade=2;return true;}
 }
 /* JP285F268(mask1)/REC+D74: the native state bit and counter getters are
  * virtual208 (26941C) and virtual20C (269430), respectively. */
 if((u32(s.actor+0x2858)&1) && u8(s.actor+0x29dc)>=2)*grade=2;
 return true;
}
static bool water_lance_public_request(unsigned request,bool *accepted) {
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
    water_lance_cancel();stop_water_velocity();s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
    put32(a+0xfe8,0);orientation(a,0);*(uint8_t*)(GB+a+0x2505)=0;
    if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
    lance.public_active=true;*accepted=true;return true;
}
