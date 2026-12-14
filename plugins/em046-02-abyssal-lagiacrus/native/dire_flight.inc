/* Only the GU class-231 carrier is addressed here. The SDK world attack
 * is opaque. As in abyssal_flight.h, sample 4A2790's adjusted attack then
 * remove its native collision before anyone can enqueue a second hit. */
typedef struct {
    float previous[3],current[3],radius,duration;
    uint16_t power,amount;
    unsigned status;
} DireSweep;
_Static_assert(sizeof(DireSweep)==40,"WorldCapsuleSweep");
extern unsigned abyssal_attack_spawn(unsigned,unsigned,const void*,unsigned,uint16_t,uint8_t);
extern bool abyssal_attack_sweep(unsigned,unsigned,const DireSweep*,unsigned);
extern void abyssal_attack_cancel(unsigned,unsigned);
extern int abyssal_attack_contact(unsigned,unsigned);
typedef struct {
    unsigned id,owner,count;
    DireSweep shape[2];
    float delay,remaining;
    bool landing;
} DireFlight;
static DireFlight flight[64];
static DireFlight *flight_of(DireShell001Runtime *s){return flight+(s-runtime_shell001_objects);}
static int dire_contact(DireShell001Runtime *s){
    DireFlight *f=flight_of(s);
    return f->id ? abyssal_attack_contact(f->owner,f->id):-1;
}
static void dire_cancel(DireShell001Runtime *s){
    DireFlight *f=flight_of(s);
    if(f->id)abyssal_attack_cancel(f->owner,f->id);
    s->attack_active=false;
    *f=(DireFlight){0};
}
static void dire_cancel_attacks(void){
    for(unsigned i=0;i<64;i++)dire_cancel(&runtime_shell001_objects[i]);
}
static bool dire_arm(DireShell001Runtime *s){
    if(!s->source.live || s->source.phase!=1)return false;
    unsigned a=s->shell,k=s->source.launch.kind;
    unsigned row=s->family==54?12+dire_shell054_hit_rows[s->meteor_launch.kind]:
        s->family==5?dire_shell005_row(k):s->family==3?(k==22?15:k==18?16:17):dire_shell001_row(k);
    /* 002 miralis\shell001\shl_hitsize, 18 HTS groups, second sphere Y=-300. */
    static const float radius[]={300,300,300,300,480,280,300,700,800,120,300,120,160,182,1113.75f,430,900,800};
    DireFlight *f=flight_of(s);
    dire_cancel(s);
    unsigned targets=u8(a+5040),root=read32(a+4996);
    f->shape[0]=(DireSweep){.duration=100,.power=read16(a+5088),.amount=read16(a+5112),.status=read32(a+5104)};
    ((void(*)(unsigned,unsigned))(MAIN+0x4a2a50))(a,0);
    /* As in abyssal_flight.h: 3FA770 reads this signed carrier row and
     * would otherwise rearm GU damage independently of the SDK attack. */
    *(uint32_t *)(uintptr_t)(a+0x15d8)=UINT32_MAX;
    if(!root || row>=18 || runtime_death_native || !dm.actor ||
       dm.actor!=s->source.launch.owner || !u8(dm.actor+0x7420))return false;
    unsigned hds=((unsigned(*)(unsigned))(MAIN+0x48aa10))(root);
    unsigned hts=((unsigned(*)(unsigned))(MAIN+0x48aa60))(root);
    if(!hds || !hts || (u8(hds+80)&0x51)!=1 || (u8(hts+80)&0x51)!=1)return false;
    const void *data=((const void*(*)(unsigned,unsigned))read32(read32(hds)+68))(hds,row);
    if(!data)return false;
    /* 3U 02897F18 and 02897E9C share 02898090. At strength 30
     * GU type 2 selects the corresponding land and swim reactions.
     * Spawn copies the whole HDS row synchronously. Leave shared HDS intact. */
    uint8_t blast[56];
    if(s->family==1 && (k==105 || k==107)){
        memcpy(blast,data,sizeof blast);
        if(blast[6]==33 && blast[11]==30)blast[6]=2;
        data=blast;
        f->landing=true;
        f->delay=(float)(blast[0]|(blast[1]<<8));
        f->remaining=(float)(blast[2]|(blast[3]<<8));
        f->shape[0].duration=f->remaining;
    }
    f->owner=dm.actor;f->count=row==5 || row==6?2:1;
    f->shape[0].radius=radius[row]*(s->family==3?s->impact_scale:1.f);
    f->shape[1]=f->shape[0];
    f->id=abyssal_attack_spawn(f->owner,hts,data,f->count,s->source.launch.serial,targets);
    s->attack_active=f->id!=0;
    return s->attack_active;
}
static void dire_sweep(DireShell001Runtime *s) {
    DireFlight *f=flight_of(s);
    if(!f->id)return;
    if(f->owner!=dm.actor || !u8(dm.actor+0x7420)){dire_cancel(s);return;}
    /* No new motion sample during GU hit stop. */
    if(!(*(float *)(uintptr_t)(s->shell+0x1c)>0.f))return;
    if(f->landing){
        /* 16919C uses scene dt for these unscaled contacts. Delay consumes
         * a tick before the first scan, carrying excess into the duration.
         * Keep this SDK id through the last scan. The next move retires it. */
        float dt=*(float *)(uintptr_t)(read32(MAIN+0x2126764)+104);
        if(!(dt>0.f))return;
        if(f->delay>0.f){
            f->delay-=dt;
            if(f->delay<0.f)f->remaining+=f->delay;
            return;
        }
        if(!(f->remaining>0.f)){dire_cancel(s);return;}
        f->shape[0].duration=f->remaining;
        f->remaining-=dt;
        if(f->remaining<=0.f)s->attack_active=false;
    }
    for(unsigned i=0;i<f->count;i++){
        memcpy(f->shape[i].previous,(void*)(s->shell+4096),12);
        memcpy(f->shape[i].current,(void*)(s->shell+64),12);
        if(i){f->shape[i].previous[1]-=300;f->shape[i].current[1]-=300;}
    }
    if(!abyssal_attack_sweep(f->owner,f->id,f->shape,f->count))dire_cancel(s);
}
