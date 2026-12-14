/* Native loading, playback, contact ownership and integration from W6. */
static bool water_sa_sword(uint32_t a){return u32(a+0x3328)==1;}
#include "../build/weapon-switchaxe/water_sa_data.h"
#include "../build/weapon-switchaxe/water_sa_roots.h"
static bool water_sa_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==8;
}
static bool water_sa_scope(uint32_t actor) {
    return owned(actor) && water_sa_type(actor) && !forced(actor) && u8(actor+0x1054)==s.area;
}
static void water_sa_clear_contact(void) {
    unsigned offset=sa.contact_slot*0xb8;
    if(sa.contact_owned && u16(s.actor+0x3054+offset)==sa.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    sa.contact_owned=false;
}
static bool water_sa_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    sa.drawn=draw;return true;
}
static bool water_sa_geometry_bind(void) {
    if(sa_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1472,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    sa_geometry=r;return true;
}
static bool water_sa_bind(void) {
    uint32_t r=0,a=s.actor;
    if(sa_resource && sa_resource==sa_validated_resource && sa.bank>=8 && sa.bank<16 &&
       u32(a+0xf04+sa.bank*4)==sa_resource)return true;
    if(!sa_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1440,1};
        if(!fn || !call(fn,args,4,NULL,0,&sa_resource) || !sa_resource)return false;
        if(!(read32(sa_resource+0x50)&1)) {
            invoke(0x887660,sa_resource,0,0,0,&r);sa_resource=0;return false;
        }
    }
    if(sa_resource!=sa_validated_resource) {
        for(unsigned clip=0;clip<sizeof water_sa_motions/sizeof water_sa_motions[0];clip++)
            if(!invoke(0xb49e54,sa_resource,clip,0,0,&r) || !r)return false;
        sa_validated_resource=sa_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==sa_resource){sa.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,sa_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=sa_resource)return false;
    sa.bank=available;return true;
}
static bool water_sa_play(unsigned logical,float blend,float start) {
    unsigned clip=water_sa_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,sa.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=sa.bank*256+clip)return false;
    sa.logical=logical;sa.clip=clip;sa.previous=start;s.plays++;return true;
}
static const WaterSaRecipe *water_sa_recipe(unsigned request) {
    return request>=46 && request<=90?&water_sa_recipes[request-46]:NULL;
}
static bool water_sa_submit(int source_index,unsigned variant) {
    unsigned index=(unsigned)abs(source_index);const WaterSaAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_sa_attacks/sizeof water_sa_attacks[0];i++)
        if(water_sa_attacks[i].source==index)row=&water_sa_attacks[i];
    uint32_t native=0,r=0;
    if(!row || !water_sa_geometry_bind() || !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
    water_sa_clear_contact();
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_sa_attack_mask[i]?row->mapped[i]:base[i];
    sa.row_template=row->host;sa.row_override=true;
    unsigned flags=variant?4:water_sa_sword(s.actor)?15:7;
    if(source_index<0)flags|=16;
    unsigned random=u16(s.actor+0x2522),counter=u8(s.actor+0x2524);
    uint32_t previous_geometry=u32(s.actor+0x319c);
    put32(s.actor+0x319c,sa_geometry);
    uint32_t args[]={s.actor,s.actor,s.actor,0,s.actor+0x3020,1,row->host,flags&~8u};
    bool ok=call(MAIN+0x2b72d4,args,8,NULL,0,&r);
    /* 2861148..1164 increments the source byte, then wraps values>30.
     * Only advance when the real generic constructor advanced its counter. */
    unsigned advanced=u8(s.actor+0x2524);
    if(ok)*(uint8_t*)(GB+s.actor+0x2524)=(uint8_t)water_sa_counter_after(counter,advanced);
    uint32_t fn=read32(read32(s.actor)+0x7c8);
    uint32_t cb[]={s.actor,s.actor+0x3020,1,row->host,flags&~8u};
    if(ok)ok=water_sa_base_status(flags,random,counter) && water_sa_phial_contact(flags,random,counter) &&
             water_sa_contact_critical(s.actor,s.actor+0x3020,flags,random);
    if(ok)ok=fn && call(fn,cb,5,NULL,0,&r);
    put32(s.actor+0x319c,previous_geometry);
    sa.row_override=false;
    if(ok) {
        sa.source_row=index;sa.contact_slot=0;sa.contact_owned=true;
        sa.contact_serial=u16(s.actor+0x3054);sa.feedback_consumed=false;
        *(uint8_t*)(GB+s.actor+0x3026)=255;sa.attacks++;
    }
    return ok;
}
static bool water_sa_strikes(void) {
    if(sa.request==61 || sa.request==62 || sa.request==89)return true;
    const WaterSaRecipe *r=water_sa_recipe(sa.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(sa.strike<r->strikes) {
        const WaterSaStrike *e=&r->strike[sa.strike];
        if(e->segment!=sa.segment || frame<e->frame)break;
        if(!water_sa_submit(e->row,e->variant))return false;
        sa.strike++;
    }
    return true;
}
static bool water_sa_segment(void) {
    const WaterSaRecipe *r=water_sa_recipe(sa.request);
    const WaterSaSegment *p=&r->segment[sa.segment];sa.table=p->table;
    return water_sa_play(p->motion,(float)p->blend,(float)p->start) && water_sa_strikes();
}
static void water_sa_root_sample(WaterSaRoot root,float frame,float out[3]) {
    float t=fminf(fmaxf(frame*2,0),(float)root.count-1);
    unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
    for(unsigned k=0;k<3;k++)out[k]=root.xyz[i][k]+(root.xyz[j][k]-root.xyz[i][k])*(t-i);
}
static bool water_sa_integrate(float tick) {
    const float *local=sa.move_local;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch);
    float z=local[1]*sinf(pitch)+local[2]*cosf(pitch),dt=tick*.5f;
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static void water_sa_turn(float tick) {
 WaterGlTurn out=water_gl_turn_step((WaterGlTurn){u16(s.actor+0xfec),u16(s.actor+0xff0),
  (int16_t)s.pitch,sa.turn_lean},s.target_yaw,s.target_pitch,
  sa.mode==SA_IDLE,tick);
 sa.turn_lean=out.lean;s.pitch=out.pitch;
 put32(s.actor+0xfec,out.yaw);put32(s.actor+0x14a0,out.yaw);
 put32(s.actor+0xfe8,(uint16_t)out.pitch);put32(s.actor+0xff0,out.roll);
}
static bool water_sa_contact_grade(unsigned *grade) {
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
static bool water_sa_public_request(unsigned request,bool *accepted) {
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
    water_sa_cancel();stop_water_velocity();s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
    put32(a+0xfe8,0);orientation(a,0);*(uint8_t*)(GB+a+0x2505)=0;
    if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
    sa.public_active=true;*accepted=true;return true;
}
