/* F001 encounter policy, not source-monster AI. Reuse m14 dry-floor classes.
 * Only the first four bosses are confined; never write any hunter position.
 * C46C8 remains the target producer and BF340 remains the floor solver. */
static struct {uint32_t actor,record;float x,z;bool ready;} five_shore[4];

static int five_shore_slot(uint32_t a) {
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    if(id!=11503 || !stage || u8(stage+0x48)!=1)return -1;
    switch(u16(a+0xb5f4)) {
    case 549:return 0;case 544:return 1;case 513:return 2;case 514:return 3;
    default:return -1;
    }
}

static void five_shore_floor(Cpu *c) {
    uint32_t a=c->r[0];int slot=five_shore_slot(a);
    if(slot<0){mixed_floor_hook(c);return;}
    uint32_t rec=read32(a+0x1428);
    if(!rec){original(c,MAIN+0xbf340);return;}
    if(five_shore[slot].actor!=a || five_shore[slot].record!=rec) {
        five_shore[slot].actor=a;five_shore[slot].record=rec;five_shore[slot].ready=false;
    }
    float x=f32(rec+64),y=f32(rec+68),z=f32(rec+72);
    TaintedGround ground=tainted_ground(x,y,z);
    if(isfinite(ground.land)) {
        five_shore[slot].x=x;five_shore[slot].z=z;five_shore[slot].ready=true;
    } else if(five_shore[slot].ready) {
        /* Reject this update's coast crossing. Preserve native flight height,
         * reactions and animation; no warp to a spawn or centre waypoint. */
        memcpy((void*)(GB+rec+64),&five_shore[slot].x,4);
        memcpy((void*)(GB+rec+72),&five_shore[slot].z,4);
        ground=tainted_ground(five_shore[slot].x,y,five_shore[slot].z);
        memcpy((void*)(GB+rec+1460),&ground.land,4);
    }
    original(c,MAIN+0xbf340);
}

static void five_shore_target(Cpu *c) {
    uint32_t a=c->r[0],slot=c->r[2];int boss=five_shore_slot(a);
    original(c,MAIN+0xc46c8);
    if(boss<0 || slot>1)return;
    uint32_t rec=read32(a+0x1428),target=rec+0x1d0+slot*16;
    float x=f32(rec+64),y=f32(rec+68),z=f32(rec+72);
    if(!isfinite(tainted_ground(x,y,z).land))return;
    float dx=f32(target)-x,dz=f32(target+8)-z;
    float length=sqrtf(dx*dx+dz*dz);
    if(!isfinite(length) || length<1.f)return;
    unsigned steps=(unsigned)ceilf(length/128.f);
    float last=0.f;
    for(unsigned i=1;i<=steps;i++) {
        float t=(float)i/(float)steps;
        if(!isfinite(tainted_ground(x+dx*t,y,z+dz*t).land)) {
            /* The previous 128-unit sample is on the same dry corridor.
             * Flight targets keep their native altitude; landing/ground
             * targets cannot be below the dry floor. Identity is untouched. */
            float px=x+dx*last,pz=z+dz*last;
            TaintedGround ground=tainted_ground(px,y,pz);
            float py=fmaxf(f32(target+4),ground.land);
            memcpy((void*)(GB+target),&px,4);
            memcpy((void*)(GB+target+4),&py,4);
            memcpy((void*)(GB+target+8),&pz,4);
            return;
        }
        last=t;
    }
}
