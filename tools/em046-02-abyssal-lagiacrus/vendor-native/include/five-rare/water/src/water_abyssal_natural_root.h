/* JP v96 root0/14 and GU's original EMC interpreter. Five adapters apply
 * only while this private actor is inside the original interpreter. */
static bool source_natural_begin(void) {
    const uint8_t prefix[]={0x43,0,0x0a,0,0x0a,1,1,1,0,0,0,0};
    uint32_t a=ab.actor,root=read32(a+0x72f4),table=read32(root);
    uint32_t script=read32(table+14*4);
    const uint8_t dispatch[]={0x92,0,0x92,1,0,0x20,14};
    uint32_t entry=read32(table);
    if(!span(entry,sizeof dispatch) || memcmp((void*)(GB+entry),dispatch,sizeof dispatch))return false;
    if(!span(script,sizeof prefix) || memcmp((void*)(GB+script),prefix,sizeof prefix))return false;
    put32(a+0x72f8,script);put32(a+0x7300,0);
    *(uint8_t*)(GB+a+0x72fc)=0;*(uint8_t*)(GB+a+0x72fd)=14;
    *(uint8_t*)(GB+a+0x734c)=0;
    ab.script_started=true;ab.script_finished=false;
    /* FF reloads root0/0. Its PRIVATE type operand0 routes the host back
     * to source69's retained0/14 branch without changing actor identity. */
    return true;
}
static bool natural_query_owner(uint32_t a) {
    return natural_ai_running && a==ab.actor && private_actor(a);
}
static void natural_distance_hook(Cpu *c) {
    if(natural_query_owner(c->r[0])) {
        unsigned row=u8(ab.record+0x1ba)==2;
        c->r[0]=natural_distance_data+16*row;return;
    }
    original(c,MAIN+0x71164);
}
static void natural_origin_hook(Cpu *c) {
    if(natural_query_owner(c->r[0])) {
        /* Original25C07A4 measures target minus rec40; no extra rotated
         * weapon/rank offset. Native own-position virtual6BEBC is rec40. */
        put32(c->r[1],0);put32(c->r[1]+4,0);put32(c->r[1]+8,0);
        c->r[0]=0;return;
    }
    original(c,MAIN+0x71190);
}
static void natural_query_hook(Cpu *c) {
    if(natural_query_owner(c->r[0]) && c->r[1]==7) {
        /* Original24345D4: count(3)<3 AND electrical query !=0. */
        uint32_t count=0,state=0;
        bool ok=invoke(0x9d428,c->r[0],3,0,0,&count);
        if(ok && count<3)ok=source_electrical_state(c->r[0],&state);
        if(!ok)block("natural query7 service unavailable");
        c->r[0]=ok && count<3 && state!=0;return;
    }
    original(c,MAIN+0xeac840);
}
static void natural_state24_hook(Cpu *c) {
    if(natural_query_owner(c->r[0])) {
        unsigned s=u8(ab.record+0x505);c->r[0]=s==2 || s==3;return;
    }
    original(c,MAIN+0x816f0);
}
static void natural_state1c_hook(Cpu *c) {
    if(natural_query_owner(c->r[0])) {c->r[0]=u8(ab.record+0x518)==1;return;}
    original(c,MAIN+0x81744);
}
