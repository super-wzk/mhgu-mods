/* F001 encounter policy (MG002 refined), not source-monster AI.
 * Only the first four bosses are confined; never write any hunter position.
 * C46C8 remains the target producer, BF340 remains the floor solver, and
 * 979CC normalizes m63d beach polygon block IDs (+0x1065) on the continuous shore. */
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
        /* Slide smoothly along dry coastline before falling back to full XZ rollback. */
        float px=five_shore[slot].x,pz=five_shore[slot].z;
        TaintedGround gx=tainted_ground(x,y,pz);
        TaintedGround gz=tainted_ground(px,y,z);
        float rx=px,rz=pz;
        if(isfinite(gx.land)) {
            rx=x;rz=pz;ground=gx;
            five_shore[slot].x=rx;five_shore[slot].z=rz;
        } else if(isfinite(gz.land)) {
            rx=px;rz=z;ground=gz;
            five_shore[slot].x=rx;five_shore[slot].z=rz;
        } else {
            ground=tainted_ground(px,y,pz);
        }
        memcpy((void*)(GB+rec+64),&rx,4);
        memcpy((void*)(GB+rec+72),&rz,4);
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
    float tx=f32(target),ty=f32(target+4),tz=f32(target+8);
    /* Never falsify target when hunter/target is on dry land or shallow shore (bed > -150). */
    TaintedGround tg=tainted_ground(tx,ty,tz);
    if(isfinite(tg.land) || (isfinite(tg.bed) && tg.bed>-150.f))return;
    float dx=tx-x,dz=tz-z;
    float length=sqrtf(dx*dx+dz*dz);
    if(!isfinite(length) || length<1.f)return;
    unsigned steps=(unsigned)ceilf(length/128.f);
    float last=0.f;
    for(unsigned i=1;i<=steps;i++) {
        float t=(float)i/(float)steps;
        if(!isfinite(tainted_ground(x+dx*t,y,z+dz*t).land)) {
            /* Never collapse target onto the monster's own feet (last==0). */
            if(last<=0.f)return;
            float px=x+dx*last,pz=z+dz*last;
            TaintedGround ground=tainted_ground(px,y,pz);
            float py=fmaxf(ty,ground.land);
            memcpy((void*)(GB+target),&px,4);
            memcpy((void*)(GB+target+4),&py,4);
            memcpy((void*)(GB+target+8),&pz,4);
            return;
        }
        last=t;
    }
}

static void five_shore_block(Cpu *c) {
    uint32_t a=c->r[0],slot=c->r[2],lr=c->r[14];
    int boss=five_shore_slot(a);
    original(c,MAIN+0x979cc);
    /* Normalize op 0x4b(0,7) (lr==MAIN+0x88030) and pathing block check (lr==MAIN+0xb7508)
     * in m63d Area 1 where MH3U m14's y=+3.14 water-sheet groups in m01a01d-a-g00 have w1=0
     * (+0x1065=0) floating over the y=-57..0 dry sand beach (w1=0x01000001 -> +0x1065=1).
     * Note: [sp] at 0x8801c is player slot index (0), NOT area_id! */
    if(boss<0 || (lr!=MAIN+0x88030u && lr!=MAIN+0xb7508u) ||
       c->r[0]==0xffu || u8(a+0x1054)!=1u || slot>1u)return;
    uint32_t rec=read32(a+0x1428);
    if(!rec)return;
    uint32_t target=rec+0x1d0+slot*16;
    float tx=f32(target),ty=f32(target+4),tz=f32(target+8);
    TaintedGround tg=tainted_ground(tx,ty,tz);
    if(isfinite(tg.land) || (isfinite(tg.bed) && tg.bed>-150.f))
        c->r[0]=u8(a+0x1065);
}

static uint32_t five_shell_pt;

static void five_lucent_segment(Cpu *c) {
    uint32_t q=read32(MAIN+0x188ae38),qid=q?read32(q+0xd68):0;
    if(!qid){q=read32(MAIN+0x188ad90);qid=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    if(qid!=11503u || !stage || u8(stage+0x48)!=1u || c->r[3]!=1u) {
        original(c,MAIN+0x1838fc);
        return;
    }
    uint32_t lr=c->r[14],sp=c->r[13];
    typedef bool (*SubRangeFn)(uint32_t*,uint32_t*);
    static SubRangeFn s_sub_range; static bool s_sub_tried;
    if(!s_sub_tried){ s_sub_tried=true; HMODULE cm=GetModuleHandleW(L"MHGU002Core.dll");
        if(cm) *(FARPROC*)&s_sub_range=GetProcAddress(cm,"mhgu002_subsdk1_range"); }
    uint32_t sb=0, se=0;
    bool in_sub = s_sub_range && s_sub_range(&sb,&se) && lr>=sb+4u && lr<se;
    /* 1. Dynamic Lucent lc_native_call blx lr detection inside live 001/subsdk1 (immune to base/offset shifts!) */
    if(in_sub && (read32(lr-4u)==0xE12FFF3Eu || (lr-sb)==0xe4e44u)) {
        uint32_t start_ptr=c->r[1],end_ptr=c->r[2];
        if(start_ptr<0x1000u || end_ptr<0x1000u || sp<0x1000u) {
            original(c,MAIN+0x1838fc);
            return;
        }
        float sx=f32(start_ptr),sy=f32(start_ptr+4),sz=f32(start_ptr+8);
        float ex=f32(end_ptr),ey=f32(end_ptr+4),ez=f32(end_ptr+8);
        uint32_t out_pt=read32(sp),out_info=read32(sp+4),orig_mask=read32(sp+8);
        uint32_t wall_mask=0x20u;
        memcpy((void*)(GB+sp+8),&wall_mask,4);
        original(c,MAIN+0x1838fc);
        memcpy((void*)(GB+sp+8),&orig_mask,4);
        if(c->r[0]!=0u || !(orig_mask&1u))return;
        if(ey<sy-0.05f) {
            TaintedGround tg=tainted_ground(ex,sy,ez);
            float floor_y=isfinite(tg.land)?tg.land:tg.bed;
            if(isfinite(floor_y) && ey<=floor_y) {
                float t=(sy-floor_y)/(sy-ey);
                if(t<0.f)t=0.f;else if(t>1.f)t=1.f;
                float hit_pt[4]={sx+(ex-sx)*t,floor_y,sz+(ez-sz)*t,0.f};
                if(out_pt>=0x1000u)memcpy((void*)(GB+out_pt),hit_pt,16);
                if(out_info>=0x1000u)memset((void*)(GB+out_info),0,48);
                c->r[0]=1u;
            }
        }
        return;
    }
    /* 2. Native GU uShell raycasts on m01a01d-a-g00-shell (bit 0x10):
     *    Molten Tigrex rocks (uShellEm032_sp_00, mask 0x30), shockwaves (uShellEm032_sp_01, mask 0x10),
     *    blast powder clouds (uShellEm027_sp_21, mask 0x10); Gold Rathian & Silver Rathalos fireballs
     *    (uShellEm001_sp_00/01/11, mask 0x30/0x10); Abyssal land shells & hunter shots/arrows.
     *    In m63.arc Area 1, m01a01d-a-g00-shell grp[0] & grp[3] (gw0=0x00000003) are MH3U's y=+3.14
     *    water-surface sheet floating 30-60 units above the dry sand beach (grp[6/7], gw0=0x02000000),
     *    while GU uShell only passes flags=0x40. Exclude gw0=0x3 on 0x10 (real beach/rock/seabed groups
     *    all have gw0=0x02000000 and still collide normally via 0x1838fc + 0x1815a4), while keeping
     *    0x20 (m01a01d-a-w00-shell solid cliff walls grp[2/3]) on unmodified orig_flags. */
    if(sp<0x1000u) {
        original(c,MAIN+0x1838fc);
        return;
    }
    uint32_t orig_mask=read32(sp+8),orig_flags=read32(sp+12);
    if(!(orig_mask&0x10u) || (orig_flags&0x3u)==0x3u) {
        original(c,MAIN+0x1838fc);
        return;
    }
    uint32_t gnd_flags=orig_flags|0x3u;
    uint32_t other_mask=orig_mask&~0x10u;
    if(other_mask==0u) {
        memcpy((void*)(GB+sp+12),&gnd_flags,4);
        original(c,MAIN+0x1838fc);
        memcpy((void*)(GB+sp+12),&orig_flags,4);
        return;
    }
    Cpu saved_in=*c;
    uint32_t out_pt=read32(sp),out_info=read32(sp+4);
    if(out_pt<0x1000u && !five_shell_pt && alloc_guest)five_shell_pt=alloc_guest(16);
    uint32_t pt_buf=(out_pt>=0x1000u)?out_pt:five_shell_pt;
    uint32_t gnd_mask=0x10u;
    if(pt_buf>=0x1000u && out_pt<0x1000u)memcpy((void*)(GB+sp),&pt_buf,4);
    memcpy((void*)(GB+sp+8),&gnd_mask,4);
    memcpy((void*)(GB+sp+12),&gnd_flags,4);
    original(c,MAIN+0x1838fc);
    uint32_t r0_gnd=c->r[0];
    if(r0_gnd==0u) {
        *c=saved_in;
        memcpy((void*)(GB+sp),&out_pt,4);
        memcpy((void*)(GB+sp+8),&other_mask,4);
        memcpy((void*)(GB+sp+12),&orig_flags,4);
        original(c,MAIN+0x1838fc);
        memcpy((void*)(GB+sp+8),&orig_mask,4);
        return;
    }
    float gnd_pt[4]={0};
    uint8_t gnd_info[48];
    if(pt_buf>=0x1000u)memcpy(gnd_pt,(void*)(GB+pt_buf),16);
    if(out_info>=0x1000u)memcpy(gnd_info,(void*)(GB+out_info),48);
    *c=saved_in;
    if(pt_buf>=0x1000u && out_pt<0x1000u)memcpy((void*)(GB+sp),&pt_buf,4);
    memcpy((void*)(GB+sp+8),&other_mask,4);
    memcpy((void*)(GB+sp+12),&orig_flags,4);
    original(c,MAIN+0x1838fc);
    memcpy((void*)(GB+sp),&out_pt,4);
    memcpy((void*)(GB+sp+8),&orig_mask,4);
    memcpy((void*)(GB+sp+12),&orig_flags,4);
    uint32_t r0_wall=c->r[0];
    if(r0_wall==0u) {
        if(out_pt>=0x1000u)memcpy((void*)(GB+out_pt),gnd_pt,16);
        if(out_info>=0x1000u)memcpy((void*)(GB+out_info),gnd_info,48);
        c->r[0]=r0_gnd;
        return;
    }
    if(pt_buf>=0x1000u && saved_in.r[2]>=0x1000u) {
        float ox=f32(saved_in.r[2]),oy=f32(saved_in.r[2]+4),oz=f32(saved_in.r[2]+8);
        float wx=f32(pt_buf),wy=f32(pt_buf+4),wz=f32(pt_buf+8);
        float dgx=gnd_pt[0]-ox,dgy=gnd_pt[1]-oy,dgz=gnd_pt[2]-oz;
        float dwx=wx-ox,dwy=wy-oy,dwz=wz-oz;
        if(dgx*dgx+dgy*dgy+dgz*dgz<=dwx*dwx+dwy*dwy+dwz*dwz) {
            if(out_pt>=0x1000u)memcpy((void*)(GB+out_pt),gnd_pt,16);
            if(out_info>=0x1000u)memcpy((void*)(GB+out_info),gnd_info,48);
            c->r[0]=r0_gnd;
        }
    }
}
