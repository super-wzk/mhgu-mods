/* GU equipment predicates and native ammunition ring. No JP ammo IDs. */
static bool water_hbg_siege_ammo(uint32_t actor,const WaterLbgNativeCombat *c,
    bool *qualified,unsigned *count) {
    uint32_t record=0,r=0,equipment=read32(actor+0x13c4);
    *qualified=false;*count=0;
    if(c->config==74 || c->carry<=0)return true;
    if(!equipment || !invoke(0xe19b8,equipment+4,c->config,0,0,&record) || !record ||
       !invoke(0xe10d8,record,0,0,0,&r))return false;
    *qualified=r!=0;
    if(!*qualified)return true;
    if(!invoke(0xe1118,record,0,0,0,&r))return false;
    *count=r<(unsigned)c->carry?r:(unsigned)c->carry;
    return true;
}
static bool water_hbg_siege_candidate(uint32_t actor,unsigned *selected) {
    uint32_t r=0;
    /* GU2FE6FC r2=2 examines the current slot then follows the native ring;
     * r3=1 requires E10D8 and positive native inventory.255 means none. */
    if(!invoke(0x2fe6fc,actor,u8(actor+0x2b80),2,1,&r))return false;
    *selected=r;return true;
}
static bool water_hbg_siege_select(uint32_t actor,unsigned selected) {
    uint32_t r=0;
    *(uint8_t*)(GB+actor+0x2b80)=(uint8_t)selected;
    /* Rebuild config/capacity/HUD through the actual GU selection consumer. */
    return invoke(0x2fec70,actor,0,0,0,&r);
}
static bool water_hbg_siege_load(uint32_t actor,unsigned remaining) {
    uint32_t r=0,fn=read32(read32(actor)+0x40c);
    uint32_t args[]={actor,remaining,u8(actor+0x2b84),0};
    return fn && call(fn,args,4,NULL,0,&r);
}
