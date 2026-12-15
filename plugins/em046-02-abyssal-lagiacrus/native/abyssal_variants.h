/* CommonLarge private slot 127 (replaces Lagiacrus 0xEA28DC + 3U 242F2E8).
 * Implements all low-HP, fatigue, rage, and electrical-state action substitutions
 * using generic GU queries and ab_direct_electrical_state, with zero host calls. */
static void ab_variant_hook(Cpu *c) {
    uint32_t actor = c->r[0], cat_ptr = c->r[1], act_ptr = c->r[2];
    if (!private_actor(actor) || !cat_ptr || !act_ptr) {
        c->r[0] = 0;
        return;
    }
    uint8_t cat = u8(cat_ptr), act = u8(act_ptr);
    if (cat == 2u) {
        uint8_t next = act;
        switch (act) {
        case 0: case 3: next = 4; break;
        case 5: next = 7; break;
        case 6: next = 8; break;
        case 9: next = 10; break;
        case 12: next = 13; break;
        case 19: next = 20; break;
        case 22: next = 23; break;
        case 24: next = 25; break;
        default: break;
        }
        if (next != act && ab_direct_low_hp(actor) == 1u)
            *(uint8_t *)(GB + act_ptr) = next;
    } else if (cat == 5u) {
        uint8_t next = act;
        switch (act) {
        case 2: next = 13; break;
        case 10: next = 14; break;
        case 11: next = 15; break;
        case 31: next = 32; break;
        case 36: next = 37; break;
        case 40: next = 41; break;
        default: break;
        }
        if (next != act && ab_direct_low_hp(actor) == 1u)
            *(uint8_t *)(GB + act_ptr) = next;
    } else if (cat == 7u) {
        switch (act) {
        case 6:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 23;
            break;
        case 7: case 15:
            if (u8(actor + 0xb5f5u) == 2u && ab_direct_enraged(actor) == 1u)
                *(uint8_t *)(GB + act_ptr) = 83;
            if (ab_direct_fatigued(actor) == 1u)
                *(uint8_t *)(GB + act_ptr) = 24;
            break;
        case 34:
            if (ab_direct_low_hp(actor) == 1u) {
                *(uint8_t *)(GB + cat_ptr) = 2;
                *(uint8_t *)(GB + act_ptr) = 4;
            }
            break;
        case 56:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 58;
            break;
        case 57: case 64: case 110:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 59;
            break;
        case 67:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 66;
            break;
        case 69:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 68;
            break;
        case 71:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 70;
            break;
        case 73:
            /* 3U 242F2E8 suppresses clip 221 projectile on fatigue (7/73 -> 7/72). */
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 72;
            break;
        case 75:
            if (ab_direct_low_hp(actor) == 1u) {
                *(uint8_t *)(GB + cat_ptr) = 2;
                *(uint8_t *)(GB + act_ptr) = 13;
            }
            break;
        case 91:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 92;
            break;
        case 111:
            if (ab_direct_enraged(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 112;
            break;
        case 143: case 144: case 145:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 145;
            else if (ab_direct_electrical_state(actor) == 2u) *(uint8_t *)(GB + act_ptr) = 144;
            break;
        case 150: case 151: case 152:
            if (ab_direct_fatigued(actor) == 1u) *(uint8_t *)(GB + act_ptr) = 152;
            else if (ab_direct_electrical_state(actor) == 2u) *(uint8_t *)(GB + act_ptr) = 151;
            break;
        default:
            break;
        }
    }
    c->r[0] = 0;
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
    uint32_t column=c->r[1],slot=c->r[2];
    original(c,MAIN+0x68310);
    if(column!=2 || c->r[0]!=140 || !ab_other_row)return;
    uint32_t live=read32(MAIN+0x188ad90), desc=live?read32(live+164):0;
    if(desc && u32(desc+8)==10011582u && u8(desc+16)==52)
        c->r[0]=ab_other_row;
    if(desc && u32(desc+8)==10011584u && u8(desc+16)==55 && slot<=9999)
        for(unsigned i=0;i<5;i++)if(read32(live+0x12d4+16*i)==slot){
            if(u16(desc+0x64+14*i)==0x50d && u8(desc+0x6b+14*i)==141 &&
               u8(live+0x14e5+8*i)==141)c->r[0]=ab_other_row;
            break;
        }
}
