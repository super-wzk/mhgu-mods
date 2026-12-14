/* Combat family39 codes95/96/97/136/137/167/168 and source8 codes44/45/47.
 * Preserve each source jump-table branch's joint/snapshot pose semantics.
 * Source96 follows position;97/137 retain the creation joint matrix.
 * Native proof effects own particle completion and the lifetime owner ref.
 */
static uint32_t ce_fx_post(unsigned id,const float position[3],const float *degrees,float scale) {
    uint32_t request=shell16_scratch,r=0,handle=0;
    if(!ce.ready || !request || !read32(ce.actor+0xb624))return false;
    if(!invoke(0x40b10,request,0,0,0,&r))return false;
    if(!invoke(0x6be88,ce.actor,0,0,0,&r) || !r) {
        invoke(0x40b50,request,0,0,0,&r);return false;
    }
    put32(request+208,r);put32(request+28,read32(request+28)|3u);
    memcpy((void *)(GB+request+192),position,12);put32(request+204,0);
    if(degrees) {
        put32(request+20,read32(request+20)|2u);
        memcpy((void *)(GB+request+48),degrees,12);put32(request+60,0);
    }
    put32(request+20,read32(request+20)|0x40000000u);
    for(unsigned i=0;i<3;i++)memcpy((void *)(GB+request+64+4*i),&scale,4);
    put32(request+76,0);
    uint32_t args[]={ce.actor,read32(ce.actor+0xb624),2,id,request,read32(ce.actor+0xb628)};
    bool posted=guest_call(NULL,0x53b500,args,6,NULL,0,&handle)!=0;
    bool cleaned=invoke(0x40b50,request,0,0,0,&r);
    return posted && cleaned?handle:0;
}
static bool ce_fx_pose(uint32_t owner,unsigned bone,const uint32_t angles[3],
                       float y,float z,float position[3],float degrees[3]) {
    uint32_t r=0;
    if(!invoke(0xc1660,owner,bone,shell16_scratch,0,&r))return false;
    memcpy(position,(void *)(GB+shell16_scratch+48),12);
    float offset[3]={0,y,z};ce_s16_rotate(offset,angles);
    for(unsigned i=0;i<3;i++) {
        position[i]+=offset[i];degrees[i]=(float)(uint16_t)angles[i]*(360.f/65536.f);
    }
    return true;
}
static bool ce_attack_fx(unsigned code,unsigned bone,float y,float z);

/* Source8 22E98A4/22EAC18: one child per source object. Keep every
 * successful post until native completion, without a bounded event pool.
 * The real proof dtor removes the address before it can be recycled. */
typedef struct CeFollowFx {
    struct CeFollowFx *next;
    uint32_t handle,owner,angles[3];
    unsigned code;
    float timer;
    bool snapshot,matrix_rotation,joint_follow,position_follow;
    unsigned bone,category,action;float offset[3];
    float snapshot_matrix[16],snapshot_scale;
    uint32_t applied_draw[2];
} CeFollowFx;
static CeFollowFx *ce_follow_fx;
static uint32_t attack_fx_tick_previous,attack_fx_destroy_previous;
static CeFollowFx **ce_fx_find(uint32_t handle) {
    CeFollowFx **p=&ce_follow_fx;
    while(*p && (*p)->handle!=handle)p=&(*p)->next;
    return p;
}
static bool ce_fx_live(uint32_t h) {
    return read32(h)==MAIN+0x1731578 && read32(h+48)!=2 &&
        ((read32(h+12)&7u)-1u)<2u;
}
static void ce_fx_remove(CeFollowFx **p,bool stop) {
    CeFollowFx *node=*p;uint32_t h=node->handle,r=0;
    *p=node->next;HeapFree(GetProcessHeap(),0,node);
    if(stop && ce_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
}
static void ce_follow_fx_clear(bool stop) {
    while(ce_follow_fx)ce_fx_remove(&ce_follow_fx,stop);
}
static void ce_fx_snapshot_apply(CeFollowFx *node) {
    uint32_t h=node->handle,s=shell16_scratch,r=0;
    for(unsigned i=0;i<2;i++) {
        uint32_t draw=read32(h+336+4*i);
        if(!draw || node->applied_draw[i]==draw)continue;
        if(node->matrix_rotation) {
            /* Same native matrix->quaternion endpoint used by WaterAbyssal.
             * Source233B7B4 consumes the full matrix without normalizing. */
            memcpy((void *)(GB+s),node->snapshot_matrix,64);
            if(!invoke(0x72ea8,draw+80,s,0,0,&r))continue;
            if(node->code==137) {
                /*233D044..D098 normalizes this subtype's quaternion. */
                float q[4];memcpy(q,(void *)(GB+draw+80),16);
                float inv=1.f/sqrtf(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
                for(unsigned j=0;j<4;j++)q[j]*=inv;
                memcpy((void *)(GB+draw+80),q,16);
            }
        } else {
            float degrees[3];
            for(unsigned j=0;j<3;j++)degrees[j]=(uint16_t)node->angles[j]*(360.f/65536.f);
            memcpy((void *)(GB+s),degrees,12);
            if(!invoke(0x32a4c4,h,s,0,0,&r))continue;
        }
        for(unsigned j=0;j<3;j++)memcpy((void *)(GB+draw+96+4*j),&node->snapshot_scale,4);
        node->applied_draw[i]=draw;
    }
}
static bool ce_attack_fx(unsigned code,unsigned bone,float y,float z) {
    unsigned id=code==95?1700:code==96?1727:code==97?1725:
        code==136?1701:code==137?1724:code==167?1702:code==168?1728:0;
    if(!id || !ce.ready || !shell16_scratch)return false;
    float position[3],degrees[3],matrix[16];uint32_t angles[3],r=0;
    memcpy(angles,(void *)(GB+ce.record+80),12);
    if(!ce_fx_pose(ce.actor,bone,angles,y,z,position,degrees))return false;
    /*233C5FC/233CF9C retain the actual joint matrix, including its scale;
     *233C814 defers the pose to233DE28 and follows joint position using
     *the creation angles. Neither uses the95 snapshot pose branch. */
    bool joint=code==97 || code==137;
    if(joint) {
        if(!invoke(0xc1660,ce.actor,bone,shell16_scratch,0,&r))return false;
        memcpy(matrix,(void *)(GB+shell16_scratch),64);
        for(unsigned j=0;j<3;j++)position[j]=matrix[12+j]+y*matrix[4+j]+z*matrix[8+j];
    }
    float scale=joint?1.f:readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
    CeFollowFx *node=NULL;
    if(joint || code==96) {
        node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
        if(!node)return false;
        node->owner=ce.actor;node->code=code;node->bone=bone;
        node->snapshot=true;node->matrix_rotation=joint;node->position_follow=code==96;
        node->offset[1]=y;node->offset[2]=z;node->snapshot_scale=scale;
        memcpy(node->angles,angles,12);
        if(joint)memcpy(node->snapshot_matrix,matrix,64);
    }
    uint32_t handle=ce_fx_post(id,position,(joint || code==167 || code==168)?NULL:degrees,scale);
    if(!handle){if(node)HeapFree(GetProcessHeap(),0,node);return false;}
    if(node){node->handle=handle;node->next=ce_follow_fx;ce_follow_fx=node;ce_fx_snapshot_apply(node);}
    if(code==136 || code==137)ce_attack_audio4(position);
    return true;
}
static bool ce_source8_fx(unsigned code) {
    uint32_t stage=read32(MAIN+0x188ca48);
    if(!ce.ready || !shell16_scratch || !stage)return false;
    /* Both original factories consume an out-of-area event without a post. */
    if(read8(ce.actor+0x1054)!=read8(stage+0x49))return true;
    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
    if(!node)return false;
    node->owner=ce.actor;node->code=code;
    memcpy(node->angles,(void *)(GB+ce.record+80),12);
    /* 22EB888(44) passes pitch/roll zero;45 snapshots all three axes. */
    if(code==44)node->angles[0]=node->angles[2]=0;
    float position[3],degrees[3];
    if(!ce_fx_pose(node->owner,3,node->angles,code==47?-100:-50,code==44?50:code==47?150:100,position,degrees)) {
        HeapFree(GetProcessHeap(),0,node);return false;
    }
    float scale=readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
    node->handle=ce_fx_post(code==44?1703:code==47?1726:1704,position,degrees,scale);
    if(!node->handle){HeapFree(GetProcessHeap(),0,node);return false;}
    if(code==47){node->snapshot=true;node->snapshot_scale=scale;}
    node->next=ce_follow_fx;ce_follow_fx=node;return true;
}
static void attack_fx_tick_hook(Cpu *c) {
    uint32_t handle=c->r[0];
    CeFollowFx **p=ce_fx_find(handle);
    if(*p) {
        Cpu *old=active_cpu;active_cpu=c;CeFollowFx *node=*p;
        if(!ce_fx_live(node->handle))ce_fx_remove(p,false);
        else if(node->joint_follow) {
            /* Source233331C..33B0:100 source ticks, same owner request;
             *2333628 transforms the offset by the live joint matrix. */
            node->timer-=readf(handle+28)*.5f;
            if(node->timer<0 || !ce.demo.playing || node->owner!=ce.actor ||
               read8(node->owner+0x73e0)!=node->category ||
               read8(node->owner+0x73e1)!=node->action)ce_fx_remove(p,true);
            else {
                uint32_t r=0;
                if(invoke(0xc1660,node->owner,node->bone,shell16_scratch,0,&r)) {
                    float matrix[16],position[3];memcpy(matrix,(void *)(GB+shell16_scratch),64);
                    for(unsigned j=0;j<3;j++)position[j]=matrix[12+j]+
                        node->offset[0]*matrix[j]+node->offset[1]*matrix[4+j]+node->offset[2]*matrix[8+j];
                    memcpy((void *)(GB+shell16_scratch),position,12);put32(shell16_scratch+12,0);
                    invoke(0x32a45c,handle,shell16_scratch,0,0,&r);
                }
            }
        }
        else if(node->snapshot) {
            if(node->position_follow) {
                if(!ce.ready || node->owner!=ce.actor || !private_actor(node->owner))ce_fx_remove(p,true);
                else {
                    float position[3],degrees[3];uint32_t r=0;
                    if(ce_fx_pose(node->owner,node->bone,node->angles,node->offset[1],node->offset[2],position,degrees)) {
                        memcpy((void *)(GB+shell16_scratch),position,12);put32(shell16_scratch+12,0);
                        invoke(0x32a45c,handle,shell16_scratch,0,0,&r);
                        ce_fx_snapshot_apply(node);
                    }
                }
                active_cpu=old;forward_shared(c,CE_HOST_ATTACK_FX_TICK,attack_fx_tick_previous);return;
            }
            /* Source8/47's switch22EAF4C goes directly to22EB69C:
             * keep its creation pose/scale, unlike combat44/45 following. */
            if(node->code==47) {
                node->timer-=readf(handle+28)*.5f;
                if(node->timer<0 && (!ce.ready || node->owner!=ce.actor ||
                   !private_actor(node->owner) || ((read32(node->owner+12)&7u)-1u)>=2u)) {
                    ce_fx_remove(p,true);active_cpu=old;
                    forward_shared(c,CE_HOST_ATTACK_FX_TICK,attack_fx_tick_previous);return;
                }
            }
            ce_fx_snapshot_apply(node);
        }
        else {
            /* Source common+24 starts0; only a strictly negative value
             * follows. A paused child after the first tick still follows. */
            node->timer-=readf(node->handle+28)*.5f;
            if(node->timer<0) {
                /* Source25B744C's record eligibility has no verified GU
                 * mapping yet; do not infer it from unrelated record bytes. */
                if(!ce.ready || node->owner!=ce.actor || !private_actor(node->owner) ||
                   ((read32(node->owner+12)&7u)-1u)>=2u)ce_fx_remove(p,true);
                else {
                    float position[3],degrees[3];uint32_t r=0;
                    if(!ce_fx_pose(node->owner,3,node->angles,node->code==47?-100:-50,node->code==44?50:node->code==47?150:100,position,degrees))ce.gu.failed=1;
                    else {
                        uint32_t h=node->handle,s=shell16_scratch;
                        memcpy((void *)(GB+s),position,12);put32(s+12,0);
                        if(!invoke(0x32a45c,h,s,0,0,&r))ce.gu.failed=1;
                        memcpy((void *)(GB+s),degrees,12);
                        if(!invoke(0x32a4c4,h,s,0,0,&r))ce.gu.failed=1;
                        float scale=readf(ce.record+0x1ac)*readf(ce.record+0x1b0);
                        for(unsigned i=0;i<2;i++) {
                            uint32_t draw=read32(h+336+4*i);
                            if(draw) {
                                for(unsigned j=0;j<3;j++)memcpy((void *)(GB+draw+96+4*j),&scale,4);
                                put32(draw+108,0);
                            }
                        }
                    }
                }
            }
        }
        active_cpu=old;
    }
    /* Proof owns its native clocks, owner references and particle finish. */
    forward_shared(c,CE_HOST_ATTACK_FX_TICK,attack_fx_tick_previous);
    /* A native child can become ready inside this update. Apply its saved
     * creation rotation once; never read a later owner/bone pose. */
    p=ce_fx_find(handle);
    if(*p && (*p)->snapshot) {
        Cpu *old=active_cpu;active_cpu=c;
        ce_fx_snapshot_apply(*p);active_cpu=old;
    }
}
static void attack_fx_destroy_hook(Cpu *c) {
    CeFollowFx **p=ce_fx_find(c->r[0]);
    if(*p)ce_fx_remove(p,false);
    forward_shared(c,CE_HOST_ATTACK_FX_DESTROY,attack_fx_destroy_previous);
}
