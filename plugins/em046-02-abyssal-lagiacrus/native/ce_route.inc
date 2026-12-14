/* 25BF850, 25C6A28, 25A765C. Keep the parent on the private
 * controller as well as GU's 7340/41/44. GU can replace those three
 * fields when a reaction runs its own script during a crossing. */
static uint32_t ce_move_code(uint32_t a,unsigned slot) {
    uint32_t root=read32(a+0x72f4),group=root?read32(root+8):0;
    return group && slot<2 ? read32(group+slot*4) : 0;
}
static void route_save(uint32_t a,uint32_t operand){
    ce.parent_group=read8(a+0x72fc);
    ce.parent_slot=read8(a+0x72fd);
    ce.parent_next=operand+4;
    *(uint8_t *)(GB+a+0x7340)=ce.parent_group;
    *(uint8_t *)(GB+a+0x7341)=ce.parent_slot;
    put32(a+0x7344,ce.parent_next);
}
static void route_return(uint32_t a){
    if(!ce.parent_next)return;
    *(uint8_t *)(GB+a+0x72fc)=ce.parent_group;
    *(uint8_t *)(GB+a+0x72fd)=ce.parent_slot;
    /* 855AC adds four bytes after this callback. */
    put32(a+0x72f8,ce.parent_next-4);
    ce.move_node=ce.parent_next=ce.move_index=0;
}
static bool move_target(uint32_t a) {
    unsigned way=move_word(ce.move_node+4)+12*ce.move_index;
    unsigned slot=ce_source_move[way+8];
    uint32_t code=ce_move_code(a,slot);
    if(!code)return false;
    uint32_t result=0,args[]={a,5,8,move_half(way),0};
    guest_call(NULL,0xc6e14,args,5,NULL,0,&result);
    invoke(0xc46c8,a,0,0,0,&result);
    *(uint8_t *)(GB+a+0x72fc)=2;
    *(uint8_t *)(GB+a+0x72fd)=slot;
    put32(a+0x72f8,code-4);
    return true;
}
static void ce_commit_route(uint32_t a,unsigned destination){
    uint32_t result=0;
    /* B5D6C takes the destination from +73F8, not r1. The accepted
     * cross-area EMG entry is authoritative after a child interruption. */
    if(read8(a+0x1054)!=destination){
        *(uint8_t *)(GB+a+0x73f8)=(uint8_t)destination;
        invoke(0xb5d6c,a,0,0,0,&result);
    }
    if(read8(a+0x1054)==destination){
        *(uint8_t *)(GB+a+0x73f9)=255;
        uint32_t args[]={a,6,255,0,0};
        guest_call(NULL,0xc6e14,args,5,NULL,0,&result);
        invoke(0xc46c8,a,0,0,0,&result);
    }
    route_return(a);
}
static void ce_move_return(uint32_t a){
    if(!ce.parent_next || !ce.move_node)return;
    uint32_t node=ce.move_node,way=move_word(node+4)+12*ce.move_index;
    float radius;uint32_t bits=move_word(way+4);memcpy(&radius,&bits,4);
    float x=readf(ce.record+0x1d0)-readf(ce.record+64);
    float z=readf(ce.record+0x1d8)-readf(ce.record+72);
    unsigned tries=read8(a+0x733d)+1;
    *(uint8_t *)(GB+a+0x733d)=tries;
    /* The ten-return bound is the original 25C6A28/25C5370 counter. */
    bool reached=tries>=10 || sqrtf(fmaf(x,x,z*z))<=radius;
    if(!reached || ce.move_index) {
        if(reached){ce.move_index--;*(uint8_t *)(GB+a+0x733d)=0;}
        if(!move_target(a))route_return(a);
        return;
    }
    unsigned destination=move_word(node);
    if(destination==252 || destination==254){route_return(a);return;}
    unsigned entry=move_half(node+8);
    float point[4];
    if((entry>>8)!=destination || !ceadeus_source_point(destination,entry&255,point)){
        route_return(a);return;
    }
    if(read8(a+0x1054)!=destination){
        memcpy((void *)(GB+ce.record+64),point,sizeof point);
        put32(ce.record+0x54,move_half(node+10));
    }
    ce_commit_route(a,destination);
}
extern void water_content_call_shared_next(uint32_t role, uint32_t layer, Cpu *c);
static void target_command_hook(Cpu *c) {
    uint32_t a=c->r[0],operand=c->r[1];
    if(a!=ce.actor || !ce.ready || !private_actor(a) || read8(operand)!=CE_AI_ROUTE_TAG){
        water_content_call_shared_next(5u, 1u, c);return;
    }
    uint32_t op=read8(operand+1),mode=read8(operand+2),value=read8(operand+3);
    c->r[0]=0;
    if(op==93){*(uint8_t *)(GB+a+0x733f)=1;return;}
    if(op==255){
        /* A 2/0 or 2/1 FF with no active route already has the
         * interpreter's next FF (end of script). Never use a stale node. */
        if(read8(a+0x72fc)==2)ce_move_return(a);
        return;
    }
    if(op==3 && mode==1 && value>=1 && value<=3){
        *(uint8_t *)(GB+a+0x73f8)=value;*(uint8_t *)(GB+a+0x73f9)=value;
        return;
    }
    if(op!=6 || (mode!=1 && mode!=2 && mode!=255) || value!=0){
        init_log("[Ceadeus] unknown EMG operand %x/%x/%x\n",op,mode,value);return;
    }
    *(uint8_t *)(GB+a+0x733c)=mode;
    *(uint8_t *)(GB+a+0x733d)=0;
    *(uint8_t *)(GB+a+0x733e)=value;
    put32(a+0x7348,0);
    route_save(a,operand);
    uint32_t destination=read8(a+0x73f8);
    ce.move_node=entrance_move(read8(a+0x1054),destination,mode);
    if(ce.move_node){
        move_select(a,ce.move_node);
        if(!move_target(a))route_return(a);
    }else if(destination!=255)ce_commit_route(a,destination);
    else route_return(a);
}
