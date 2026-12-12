/* 3U 242F2E8 also suppresses the clip 221 projectile on fatigue.
 * GU EA28DC handles the other substitutions but lacks this case. */
static void ab_variant_hook(Cpu *c) {
    uint32_t actor=c->r[0], category=c->r[1], action=c->r[2];
    original(c,MAIN+0xea28dc);
    if(u8(category)!=7 || u8(action)!=73 || !private_actor(actor))return;
    uint32_t rec=read32(actor+0x1428);
    if(rec && (u8(rec+0x505)==2 || u8(rec+0x505)==3))
        *(uint8_t*)(GB+action)=72;
}

/* Same resource and ownership as 002 hook_nando_load. The 3U JP v96
 * quest 11825 uses row 115 at (*101F9C08)+115*32. Never replace a
 * retail row or assume the next index if another plugin appended one. */
static unsigned ab_other_row;
static void ab_difficulty_load(Cpu *c) {
    static const float values[8]={6.f,10.f,.7f,1.8f,1.8f,1.3f,1.f,1.3f};
    uint32_t res=c->r[0];
    original(c,MAIN+0x58a60);
    if(c->r[0]!=1)return;
    uint32_t count=read32(res+0x68),old=read32(res+0x64);
    ab_other_row=0;
    if(!old || count<141 || count>255)return;
    for(unsigned i=141;i<count;i++) {
        if(!memcmp((void*)(GB+old+32*i),values,32)){ab_other_row=i;return;}
    }
    /* 58B00 allocates with 7AF3A0, 58C38 releases via 7AF3E4. */
    typedef uint32_t (*Allocate)(uint32_t);
    typedef void (*Release)(uint32_t);
    uint32_t data=((Allocate)(uintptr_t)(MAIN+0x7af3a0))((count+1)*32);
    if(!data)return;
    memcpy((void*)(GB+data),(void*)(GB+old),count*32);
    memcpy((void*)(GB+data+count*32),values,32);
    put32(res+0x64,data); put32(res+0x68,count+1);
    ab_other_row=count;
    ((Release)(uintptr_t)(MAIN+0x7af3e4))(old);
}

static void ab_nando_hook(Cpu *c) {
    /* 493AC/493CC -> 68498 or manager vtable +38. r0 is the manager,
     * r1 selects HP, attack or other. 68470 clamps 141 to 140. */
    uint32_t column=c->r[1];
    original(c,MAIN+0x68310);
    if(column!=2 || c->r[0]!=140 || !ab_other_row)return;
    uint32_t live=read32(MAIN+0x188ad90), desc=live?read32(live+164):0;
    if(desc && u32(desc+8)==10011582u && u8(desc+16)==62)
        c->r[0]=ab_other_row;
}
