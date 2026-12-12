/* 233F634/644/64C and 233FBB0. The private PEL entries use the same
 * source layers as water roar 0/1/3 and em020_020 for event 183. */
static bool ce_roar_pose(CeFollowFx *node) {
    uint32_t r=0;
    if(!ce.ready || node->owner!=ce.actor ||
       !invoke(0xc1660,node->owner,node->bone,shell16_scratch,0,&r))return false;
    memcpy(node->snapshot_matrix,(void*)(GB+shell16_scratch),64);
    for(unsigned i=0;i<3;i++){
        float *m=node->snapshot_matrix;
        m[12+i]+=node->offset[1]*m[4+i]+node->offset[2]*m[8+i];
    }
    return true;
}
static bool ce_roar_effect(unsigned code) {
    uint32_t stage=read32(MAIN+0x188ca48);
    if(!stage || read8(ce.actor+0x1054)!=read8(stage+0x49))return false;
    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
    if(!node)return false;
    node->owner=ce.actor;node->code=code;node->bone=code==183?105:3;
    node->roar=true;node->snapshot=true;node->matrix_rotation=code!=183;
    node->snapshot_scale=readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
    if(code==3){node->offset[1]=-100;node->offset[2]=110;}
    if(!ce_roar_pose(node)){HeapFree(GetProcessHeap(),0,node);return false;}
    unsigned id=1730+(code==183?3:code==3?2:code);
    uint32_t handle=ce_fx_post(id,node->snapshot_matrix+12,NULL,node->snapshot_scale);
    if(!handle){HeapFree(GetProcessHeap(),0,node);return false;}
    if(code==183){HeapFree(GetProcessHeap(),0,node);return true;}
    node->next=ce_follow_fx;node->handle=handle;ce_follow_fx=node;
    ce_fx_snapshot_apply(node);return true;
}
static void ce_update_roar(CeFollowFx *node) {
    if(!ce_roar_pose(node))return;
    uint32_t r=0;
    memcpy((void*)(GB+shell16_scratch),node->snapshot_matrix+12,12);
    put32(shell16_scratch+12,0);
    invoke(0x32a45c,node->handle,shell16_scratch,0,0,&r);
    node->applied_draw[0]=node->applied_draw[1]=0;
    ce_fx_snapshot_apply(node);
}
