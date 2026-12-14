/* F001 policy. Source m14 dry-floor footprint, extruded without a Y limit.
 * Do not change the stage collision or the supported weapons' shore owner.
 * WeaponRegistryV7 is optional; its ABI comes from mhgu-sdk/service.rs and
 * weapon/registry.rs. The equipment fallback is the SDK's native fallback. */
static struct {
    bool registry_checked,ready,allowed,position_valid,weapon_seeded;
    uint32_t equipped,actor,identity,last_vt,last_identity;
    float x,z;
    unsigned blocks;
} five_player_coast;

/* This list describes controllers actually composed into F001, not every
 * weapon present in 3U. Both bowgun controllers are composed in W12. */
static bool five_water_registered(uint32_t identity) {
    switch(identity) {
    case 0:case 1:case 2:case 3:case 4:case 6:case 7:case 8:case 9:case 10:case 11:case 12:return true;
    default:return false;
    }
}
static void five_weapon_refresh(uint32_t a) {
    if(!five_player_coast.registry_checked) {
        uint32_t args[]={scratch+1632,~0u},crc=0,descriptor=0;
        if(call(MAIN+0x7cbdb4,args,2,NULL,0,&crc)) {
            args[0]=crc&0x7fffffffu;
            if(call(MAIN+0x7aef68,args,1,NULL,0,&descriptor)) {
                five_player_coast.registry_checked=true;
                const char name[]="mhgu::WeaponRegistryV7";
                uint32_t text=descriptor?read32(descriptor+4):0;
                char actual[sizeof name];SIZE_T got=0;
                if(descriptor && text && ReadProcessMemory(GetCurrentProcess(),
                   (void*)(GB+text),actual,sizeof actual,&got) && got==sizeof actual &&
                   !memcmp(actual,name,sizeof name) &&
                   read32(descriptor+32)==0x374e5057u) {
                    uint32_t api=read32(descriptor+36);
                    if(api)five_player_coast.equipped=read32(api+4);
                }
            }
        }
    }
    uint32_t identity=~0u;
    if(read32(a+0x13cc)&4u) {
        identity=~0u;
    } else if(five_player_coast.equipped) {
        /* Never reinterpret a custom weapon as its borrowed native class. */
        if(!call(five_player_coast.equipped,NULL,0,NULL,0,&identity))identity=~0u;
    } else {
        uint32_t equipment=read32(a+0x13c4);
        if(equipment)identity=read32(equipment+0x4d4)&255;
    }
    uint32_t vt=read32(a);
    five_player_coast.identity=identity;
    five_player_coast.allowed=five_water_registered(identity);
    five_player_coast.ready=true;
    if(!five_player_coast.weapon_seeded || five_player_coast.actor!=a) {
        five_player_coast.actor=a;
        five_player_coast.last_vt=vt;
        five_player_coast.last_identity=identity;
        five_player_coast.weapon_seeded=true;
    } else if((five_player_coast.last_vt!=vt || five_player_coast.last_identity!=identity) &&
              !s.swimming && !private_action(a)) {
        five_player_coast.last_vt=vt;
        five_player_coast.last_identity=identity;
        rebind_equipped_weapon(a);
    }
}
static bool five_water_allowed(uint32_t a) {
    return a==s.actor && five_player_coast.ready && five_player_coast.allowed;
}

typedef struct {float lo,hi,nx,nz;} FiveDryInterval;
static int five_interval_compare(const void *a,const void *b) {
    float x=((const FiveDryInterval*)a)->lo,y=((const FiveDryInterval*)b)->lo;
    return (x>y)-(x<y);
}
/* Intersect the entire proposed XZ segment with the union of ORIGINAL dry
 * triangles. Source kind32 is the outer sealing floor, never playable land.
 * Union intervals also handle fast flights that leave and re-enter land. */
static float five_dry_sweep(float x,float z,float dx,float dz,float *nx,float *nz) {
    FiveDryInterval intervals[sizeof tainted_floor_kinds];unsigned count=0;
    for(unsigned i=0;i<sizeof tainted_floor_kinds;i++) {
        if(tainted_floor_kinds[i]!=2)continue;
        const float (*v)[3]=tainted_triangles[i];
        float area=(v[1][0]-v[0][0])*(v[2][2]-v[0][2])-(v[1][2]-v[0][2])*(v[2][0]-v[0][0]);
        if(fabsf(area)<.00001f)continue;
        float sign=area>0?1.f:-1.f;
        FiveDryInterval q={0,1,0,0};bool hit=true;
        for(unsigned e=0;e<3;e++) {
            unsigned b=(e+1)%3;
            float ex=v[b][0]-v[e][0],ez=v[b][2]-v[e][2];
            float ax=-ez*sign,az=ex*sign;
            float d=ax*(x-v[e][0])+az*(z-v[e][2]),step=ax*dx+az*dz;
            if(fabsf(step)<.00001f){if(d<0){hit=false;break;}continue;}
            float t=-d/step;
            if(step>0)q.lo=fmaxf(q.lo,t);
            else if(t<q.hi){q.hi=t;q.nx=ax;q.nz=az;}
            if(q.lo>q.hi){hit=false;break;}
        }
        if(hit && q.hi>=0 && q.lo<=1)intervals[count++]=q;
    }
    qsort(intervals,count,sizeof intervals[0],five_interval_compare);
    float end=0;*nx=*nz=0;
    for(unsigned i=0;i<count;i++) {
        if(intervals[i].lo>end+0.000001f)break;
        if(intervals[i].hi>end) {
            end=intervals[i].hi;*nx=intervals[i].nx;*nz=intervals[i].nz;
            if(end>=1)return 1;
        }
    }
    return end;
}
static bool five_dry_point(float x,float z) {
    for(unsigned i=0;i<sizeof tainted_floor_kinds;i++) {
        float height;
        if(tainted_floor_kinds[i]==2 && tainted_triangle_height(i,x,z,&height))return true;
    }
    return false;
}
static bool five_coast_scope(uint32_t a) {
    return a==s.actor && s.actor_valid && quest_active() && u8(a+0x1054)==1 &&
        !s.swimming && !private_action(a) &&
        five_player_coast.ready && !five_water_allowed(a);
}
static void five_coast_begin(uint32_t a) {
    five_weapon_refresh(a);
    five_player_coast.actor=a;
    five_player_coast.position_valid=five_coast_scope(a) &&
        five_dry_point(f32(a+0x40),f32(a+0x48));
    if(five_player_coast.position_valid) {
        five_player_coast.x=f32(a+0x40);five_player_coast.z=f32(a+0x48);
    }
}
static void five_coast_resolve(uint32_t a) {
    if(!five_coast_scope(a) || five_player_coast.actor!=a)return;
    if(!five_player_coast.position_valid) {
        /* New area/camp arrival establishes its own dry position. No old
         * frame, spawn or saved takeoff point is ever used as a recovery. */
        if(!five_dry_point(f32(a+0x40),f32(a+0x48)))return;
        five_player_coast.position_valid=true;
        five_player_coast.x=f32(a+0x40);five_player_coast.z=f32(a+0x48);return;
    }
    float x=five_player_coast.x,z=five_player_coast.z;
    float dx=f32(a+0x40)-x,dz=f32(a+0x48)-z;
    if(dx==0 && dz==0)return;
    bool blocked=false;
    /* Slide successively along contacted coast edges, including corners. */
    for(unsigned pass=0;pass<3;pass++) {
        float nx,nz,t=five_dry_sweep(x,z,dx,dz,&nx,&nz);
        if(t>=1){x+=dx;z+=dz;break;}
        blocked=true;
        float length=sqrtf(dx*dx+dz*dz);
        float stop=fmaxf(0,t-.5f/fmaxf(length,.5f));
        x+=dx*stop;z+=dz*stop;dx*=1-stop;dz*=1-stop;
        float normal2=nx*nx+nz*nz;
        if(normal2==0)break;
        float outward=fminf(0,(dx*nx+dz*nz)/normal2);
        dx-=nx*outward;dz-=nz*outward;
        if(dx*dx+dz*dz<.0001f)break;
    }
    if(blocked) {
        /* Only the rejected horizontal displacement changes. Keep altitude,
         * animation, damage, input, velocity and native recovery lifecycle. */
        putf(a+0x40,x);putf(a+0x48,z);
        if(log_line && five_player_coast.blocks++<8)log_line(
            "[FiveCoast] blocked weapon=%x y=%.2f dry=(%.2f,%.2f)\n",
            five_player_coast.identity,f32(a+0x44),x,z);
    }
    five_player_coast.x=x;five_player_coast.z=z;
}
