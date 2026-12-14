/* Scene49's original frame predicates and effect-specific snapshot poses.
 * Native proof objects retain ownership, particles, pause and completion. */
#include "ceadeus_intro_fx_data.h"
static bool ce_intro_fx_post(unsigned code,unsigned bone,float scale,const float offset[3]) {
    static const unsigned codes[]={189,190,191,192,193,194,195,200,201,207};
    static const unsigned ids[]={1710,1711,1712,1713,1714,1715,1716,1717,1718,1715};
    uint32_t stage=read32(MAIN+0x188ca48),r=0;
    if(!stage || !ce.ready || !shell16_scratch)return false;
    /* Source20D62AC rejects an owner outside the displayed area. */
    if(read8(ce.actor+0x1054)!=read8(stage+0x49))return true;
    unsigned i=0;while(i<10 && codes[i]!=code)i++;
    if(i==10)return false;
    float matrix[16]={0},position[3]={0},degrees[3]={0};
    uint32_t angles[3]={0};
    if(code==207) {
        memcpy(position,(void *)(GB+ce.record+64),12);
        position[1]=-5.f; /* Source233C750, original camp REC134=0. */
    } else if(code!=194 && code!=195) {
        if(bone==255) {
            /* Source mapping[255]=FF ->2A29B00(-1), actor world matrix.
             * GU's converted mapping[255]=0 would select a different pose. */
            memcpy(matrix,(void *)(GB+ce.actor+0x70),64);
        } else {
            if(!invoke(0xc1660,ce.actor,bone,shell16_scratch,0,&r))return false;
            memcpy(matrix,(void *)(GB+shell16_scratch),64);
        }
        for(unsigned j=0;j<3;j++)position[j]=matrix[12+j]+
            offset[0]*matrix[j]+offset[1]*matrix[4+j]+offset[2]*matrix[8+j];
        if(code!=200) {
            position[1]=5.f; /*233D330: water plane, not the bone's Y. */
            memcpy(angles,(void *)(GB+ce.record+80),12);
            for(unsigned j=0;j<3;j++)degrees[j]=(uint16_t)angles[j]*(360.f/65536.f);
        }
    }
    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
    if(!node)return false;
    node->handle=ce_fx_post(ids[i],position,code==200?NULL:degrees,scale);
    if(!node->handle){HeapFree(GetProcessHeap(),0,node);return false;}
    node->owner=ce.actor;node->code=code;node->snapshot=true;node->matrix_rotation=code==200;
    memcpy(node->angles,angles,12);memcpy(node->snapshot_matrix,matrix,64);node->snapshot_scale=scale;
    node->next=ce_follow_fx;ce_follow_fx=node;ce_fx_snapshot_apply(node);
    return true;
}
static void ce_intro_fx_events(unsigned phase) {
    for(unsigned e=0;e<sizeof ce_intro_events/sizeof ce_intro_events[0];e++) {
        if(ce_intro_events[e].phase!=phase)continue;
        bool fire=false;
        for(unsigned j=0;j<ce_intro_events[e].count;j++) {
            unsigned g=ce_intro_events[e].guard+j;
            uint32_t args[]={ce.actor,ce_intro_guards[g].mode,0},result=0;
            float fp[]={ce_intro_guards[g].first,ce_intro_guards[g].last};
            if(guest_call(NULL,0xb0a24,args,3,fp,2,&result) && result){fire=true;break;}
        }
        if(!fire)continue;
        if(ce_intro_events[e].kind==1) {
            ce.demo.action_time-=readf(ce.actor+28);
            if(ce.demo.action_time>=0)continue;
        } else if(ce_intro_events[e].kind==2 &&
            (uint32_t)(ce.demo.clock/10.f)==(uint32_t)(ce.demo.previous_clock/10.f))continue;
        /* Source drops a failed cosmetic allocation; it does not stop AI. */
        (void)ce_intro_fx_post(ce_intro_events[e].code,ce_intro_events[e].bone,
            ce_intro_events[e].scale,ce_intro_events[e].offset);
        if(ce_intro_events[e].kind==1)ce.demo.action_time=16.f; /*1003EC04*/
    }
}

/* Scene50 events remain separate from scene49's surface-plane factories.
 * Ordinary family39 snapshots rotate offsets by the owner's full posture;
 * source8/47 retains the same native follow lifetime as44/45. */
static bool ce_scene50_snapshot(unsigned id,unsigned bone,float scale,
                                 float x,float y,float z) {
    uint32_t stage=read32(MAIN+0x188ca48);
    if(!stage || read8(ce.actor+0x1054)!=read8(stage+0x49))return false;
    uint32_t angles[3];memcpy(angles,(void *)(GB+ce.record+80),12);
    float position[3],degrees[3];
    if(!ce_fx_pose(ce.actor,bone,angles,y,z,position,degrees))return false;
    if(x) {
        float offset[3]={x,0,0};ce_s16_rotate(offset,angles);
        for(unsigned i=0;i<3;i++)position[i]+=offset[i];
    }
    return ce_fx_post(id,position,degrees,scale)!=0;
}
static bool ce_scene50_joint(unsigned bone,float scale,float y,float z) {
    uint32_t r=0;
    if(!shell16_scratch || !invoke(0xc1660,ce.actor,bone,shell16_scratch,0,&r))return false;
    float matrix[16],position[3];memcpy(matrix,(void *)(GB+shell16_scratch),64);
    for(unsigned j=0;j<3;j++)position[j]=matrix[12+j]+y*matrix[4+j]+z*matrix[8+j];
    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
    if(!node)return false;
    node->handle=ce_fx_post(1723,position,NULL,scale);
    if(!node->handle){HeapFree(GetProcessHeap(),0,node);return false;}
    node->owner=ce.actor;node->joint_follow=true;node->bone=bone;
    node->category=13;node->action=2;node->timer=100;
    node->offset[1]=y;node->offset[2]=z;
    node->next=ce_follow_fx;ce_follow_fx=node;return true;
}
static void ce_scene50_fx_events(unsigned phase) {
    static const struct {unsigned phase,frame,id,bone;float scale,x,y,z;} events[]={
        {2,102,1720,4,.699999988079071f,-50,-100,125},
        {2,150,1721,4,.699999988079071f,0,-100,50},
        {2,152,1720,4,.699999988079071f,50,-100,50},
        {2,230,1722,104,1,0,-150,400},
        {3,920,1724,3,.5f,0,-80,50}};
    for(unsigned i=0;i<sizeof events/sizeof events[0];i++) {
        if(events[i].phase!=phase)continue;
        uint32_t args[]={ce.actor,0,0},r=0;float fp[]={(float)events[i].frame,0};
        if(guest_call(NULL,0xb0a24,args,3,fp,2,&r) && r)
            (void)ce_scene50_snapshot(events[i].id,events[i].bone,events[i].scale,
                events[i].x,events[i].y,events[i].z);
    }
    if(phase==2) {
        const unsigned frames[]={160,180},bones[]={146,104};
        for(unsigned i=0;i<2;i++) {
            uint32_t args[]={ce.actor,0,0},r=0;float fp[]={(float)frames[i],0};
            if(guest_call(NULL,0xb0a24,args,3,fp,2,&r) && r)
                (void)ce_scene50_joint(bones[i],i?2.5f:1.5f,i?-300:0,i?150:0);
        }
    }
    uint32_t r=0,args[]={ce.actor,0,0};float fp[]={784,0};
    if(phase==3 && guest_call(NULL,0xb0a24,args,3,fp,2,&r) && r)(void)ce_source8_fx(44);
    fp[0]=794;
    if(phase==3 && guest_call(NULL,0xb0a24,args,3,fp,2,&r) && r){(void)shell13_begin_kind(4);(void)shell16_movie_begin();}
    if(phase==2 || phase==4) {
        args[1]=3;fp[0]=phase==2?320:1150;fp[1]=phase==2?720:1160;
        if(guest_call(NULL,0xb0a24,args,3,fp,2,&r) && r &&
           source_service(NULL,CE_EVENT_PERIOD,phase==2?4:2,0,0,0,0)) {
            if(phase==2)(void)ce_source8_fx(47);
            else (void)ce_scene50_snapshot(1725,3,1,0,-80,100);
        }
    }
}
