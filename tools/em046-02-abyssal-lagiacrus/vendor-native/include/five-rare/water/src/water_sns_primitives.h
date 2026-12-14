/* JP96 type1. Shared GU services retain equipment and combat accounting. */
#include "../build/weapon-swordshield/motion-development/water_sns_data.h"
#include "../build/weapon-swordshield/motion-development/water_sns_roots.h"
static const WaterSnsRecipe *water_sns_recipe(unsigned request) {
    return request>=19 && request<=34?&water_sns_recipes[request-19]:NULL;
}
static bool water_sns_type(uint32_t actor) {
    uint32_t e=read32(actor+0x13c4);
    return e && (read32(e+0x4d4)&255)==1;
}


static void water_sns_clear_contact(void) {
    unsigned offset=sns.contact_slot*0xb8;
    if(sns.contact_owned && u16(s.actor+0x3054+offset)==sns.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    sns.contact_owned=false;
}

static bool water_sns_equipment(bool draw) {
    uint32_t fn=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    sns.drawn=draw;return true;
}

static bool water_sns_geometry_bind(void) {
    if(sns_geometry)return true;
    /* Ask the real equipped rHitSize for its native type descriptor. The
     * private resource is loaded by the same manager as the original. */
    uint32_t native=read32(s.actor+0x319c),type=0,r=0;
    uint32_t fn=native?read32(read32(native)+0x14):0;
    if(!fn || !call(fn,&native,1,NULL,0,&type) || !type)return false;
    uint32_t manager=read32(MAIN+0x2126a64);
    fn=manager?read32(read32(manager)+0x30):0;
    uint32_t args[]={manager,type,scratch+1184,1};
    if(!fn || !call(fn,args,4,NULL,0,&r) || !r)return false;
    if(!(read32(r+0x50)&1)){invoke(0x887660,r,0,0,0,&type);return false;}
    sns_geometry=r;return true;
}

static bool water_sns_bind(void) {
    uint32_t r=0,a=s.actor;
    if(sns_resource && sns_resource==sns_validated_resource && sns.bank>=8 && sns.bank<16 &&
       u32(a+0xf04+sns.bank*4)==sns_resource)return true;
    if(!sns_resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+1152,1};
        if(!fn || !call(fn,args,4,NULL,0,&sns_resource) || !sns_resource)return false;
        if(!(read32(sns_resource+0x50)&1)) {
            invoke(0x887660,sns_resource,0,0,0,&r);sns_resource=0;return false;
        }
    }
    if(sns_resource!=sns_validated_resource) {
        for(unsigned clip=0;clip<33;clip++)
            if(!invoke(0xb49e54,sns_resource,clip,0,0,&r) || !r)return false;
        sns_validated_resource=sns_resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==sns_resource){sns.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,sns_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=sns_resource)return false;
    sns.bank=available;return true;
}

static bool water_sns_play(unsigned logical,float blend,float start) {
    unsigned clip=water_sns_clip(logical);uint32_t r=0;
    if(clip==~0u)return false;
    uint32_t args[]={s.actor,0,sns.bank*1000+clip,0};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=sns.bank*256+clip)return false;
    sns.logical=logical;sns.clip=clip;sns.previous=start;s.plays++;return true;
}

static bool water_sns_submit(int source_index,unsigned variant) {
    unsigned index=(unsigned)abs(source_index);const WaterSnsAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_sns_attacks/sizeof water_sns_attacks[0];i++)
        if(water_sns_attacks[i].source==index)row=&water_sns_attacks[i];
    uint32_t native=0,r=0;
    if(!row || !water_sns_geometry_bind() || !invoke(0x2a8a88,s.actor,row->host,0,0,&native) || !span(native,56))return false;
    water_sns_clear_contact();
    uint8_t *copy=(void*)(GB+scratch+448),*base=(void*)(GB+native);
    for(unsigned i=0;i<56;i++)copy[i]=water_sns_attack_mask[i]?row->mapped[i]:base[i];
    sns.row_template=row->host;sns.row_override=true;
    unsigned draw_flag=u8(s.actor+0x2749)&8;
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
    /* Source flags7 / flags5 correspond to GU variants0 /4. */
    uint32_t previous_geometry=u32(s.actor+0x319c);
    put32(s.actor+0x319c,sns_geometry);
    bool ok=invoke(0x2b7240,s.actor,0,row->host,variant==1?4:0,&r);
    put32(s.actor+0x319c,previous_geometry);
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=(uint8_t)((u8(s.actor+0x2749)&~8u)|draw_flag);
    sns.row_override=false;
    if(ok) {
        sns.source_row=index;sns.contact_slot=0;sns.contact_owned=true;
        sns.contact_serial=u16(s.actor+0x3054);sns.feedback_consumed=false;
        *(uint8_t*)(GB+s.actor+0x3026)=255;sns.attacks++;
    }
    return ok;
}

static bool water_sns_strikes(void) {
    const WaterSnsRecipe *r=water_sns_recipe(sns.request);
    if(!r)return true;
    float frame=f32(s.actor+0x500);
    while(sns.strike<r->strikes) {
        const WaterSnsStrike *e=&r->strike[sns.strike];
        if(e->segment!=sns.segment || frame<e->frame)break;
        if(!water_sns_submit(e->row,e->variant))return false;
        sns.strike++;
    }
    return true;
}

static bool water_sns_segment(void) {
    const WaterSnsRecipe *r=water_sns_recipe(sns.request);
    const WaterSnsSegment *p=&r->segment[sns.segment];sns.table=p->table;
    return water_sns_play(p->motion,(float)p->blend,(float)p->start) && water_sns_strikes();
}

static bool water_sns_evade(unsigned request) {
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 25:motion=1061;break;case 26:motion=1060;break;
        case 27:motion=1062;break;case 100:motion=1068;break;
        case 101:motion=1069;break;default:return false;
    }
    water_sns_clear_contact();sns.mode=SNS_EVADE;sns.request=request;sns.table=0;
    sns.chord=(WaterAttackChord){0};sns.starts++;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    return water_sns_play(motion,request>=100?2:4,0) && water_evade_window_begin();
}

static bool water_sns_move(float tick,float current,bool moving) {
    WaterSnsRoot root=water_sns_root(sns.clip);float before[3]={0},after[3]={0};
    if(!root.count)return false;
    float frames[]={sns.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)(k?after:before)[c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    float local[3];
    for(unsigned i=0;i<3;i++){local[i]=after[i]-before[i];if(current<sns.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];}
    /* JP28D3E58: source local Y offset during [18,76), request33 only.
     * The original adds once per30Hz tick; scale by the native source tick. */
    if(sns.mode==SNS_ACTION && sns.request==33 && current>=18 && current<76)
        local[1]+=-10*sinf(((current-18)/58)*90*6.2831854820251465f/360)*tick*.5f;
    (void)moving;
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    stop_water_velocity();putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    sns.previous=current;uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
