/* JP v96 25C7A60 ->20D6434 ->2340F7C/23401D8/2340B50, kind0.
 * Native GU particles/models draw the original resources. This controller
 * retains source anchors, eight fragments, rotation, water drag and fade. */
typedef struct {
    uint32_t handle,angle[3];
    float position[3],velocity[3],scale;
} SourceBreakPiece;
static struct {
    bool active,fading;
    float clock,delay,remaining,alpha;
    uint32_t bubble;
    SourceBreakPiece pieces[8];
} source_break[4];
static const unsigned source_break_enum[4]={8,13,27,24};
static const unsigned source_break_bone[4]={2,100,100,140};
static uint32_t source_break_random(void) {
    uint32_t r=0;invoke(0x496f0,0,0,0,0,&r);return r;
}
static void source_break_stop(unsigned slot) {
    uint32_t r=0,h=source_break[slot].bubble;
    if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
    for(unsigned j=0;j<8;j++) {
        h=source_break[slot].pieces[j].handle;
        if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
    }
    memset(&source_break[slot],0,sizeof source_break[slot]);
}
static void source_break_stop_all(void) {
    for(unsigned i=0;i<4;i++)if(source_break[i].active)source_break_stop(i);
}
static void source_break_begin(unsigned slot) {
    source_break_stop(slot);
    float origin[3];const float zero[3]={0,0,0};
    if(!source_bone_offset(source_break_bone[slot],zero,origin))return;
    float full=f32(ab.record+0x1ac)*f32(ab.record+0x1b0),relative=full/1.5f;
    source_break[slot].active=true;source_break[slot].delay=10;
    source_break[slot].remaining=40;source_break[slot].alpha=1;
    /* Source constructor consumes all scale draws before pose/velocity draws. */
    for(unsigned j=0;j<8;j++)source_break[slot].pieces[j].scale=
        fmaf(.1f,(float)(source_break_random()&3),1.2f)*relative;
    for(unsigned j=0;j<8;j++) {
        SourceBreakPiece *p=&source_break[slot].pieces[j];
        memcpy(p->position,origin,12);
        for(unsigned k=0;k<3;k++)p->angle[k]=source_break_random();
        uint32_t pitch=(uint16_t)(-0x4000-(int)((float)(source_break_random()%60)*65536.f/360.f+.5f));
        uint32_t launch[3]={pitch,source_break_random(),0};
        p->velocity[2]=j<4?30.f:40.f;
        ab_shell_rotate(p->velocity,launch); /*205D680 then205D76C.*/
    }
    for(unsigned j=0;j<8;j++) {
        SourceBreakPiece *p=&source_break[slot].pieces[j];float degrees[3];
        for(unsigned k=0;k<3;k++)degrees[k]=(uint16_t)p->angle[k]*(360.f/65536.f);
        unsigned variant=source_break_random()&1;
        p->handle=source_post_fx_pose(1450+slot*2+variant,p->position,degrees,p->scale);
    }
    if(u8(ab.record+442)==2 && origin[1]<0)
        source_break[slot].bubble=source_post_fx_pose(1458+slot,origin,NULL,relative*full);
    if(log_line)log_line("[WaterParts] source40 slot=%u enum=%u bone=%u pieces=8 relative=%.3f xyz=(%.1f,%.1f,%.1f)\n",
        slot,source_break_enum[slot],source_break_bone[slot],relative,origin[0],origin[1],origin[2]);
}
static void source_break_tick(float dt,bool valid) {
    if(!valid){source_break_stop_all();return;}
    if(!(dt>0))return;
    for(unsigned i=0;i<4;i++)if(source_break[i].active) {
        source_break[i].clock+=dt;
        /* Source velocity/drag are per source update, not per GU render tick. */
        while(source_break[i].clock>=1 && source_break[i].active) {
            source_break[i].clock-=1;source_break[i].delay-=1;
            if(source_break[i].delay>=0)continue;
            source_break[i].remaining-=1;
            if(source_break[i].remaining<0){source_break_stop(i);break;}
            if(source_break[i].fading) {
                source_break[i].alpha=source_break[i].remaining<=0?0:
                    source_break[i].alpha-.09803922474384308f;
            } else if(source_break[i].remaining<10)source_break[i].fading=true;
            for(unsigned j=0;j<8;j++) {
                SourceBreakPiece *p=&source_break[i].pieces[j];
                float degrees[3];
                for(unsigned k=0;k<3;k++)p->velocity[k]*=.9f;
                p->velocity[1]-=.5f;
                for(unsigned k=0;k<3;k++) {
                    p->position[k]+=p->velocity[k];
                    p->angle[k]+=source_break_random()&0xfff;
                    degrees[k]=(uint16_t)p->angle[k]*(360.f/65536.f);
                }
                if(!source_fx_live(p->handle))continue;
                source_fx_transform(p->handle,p->position,degrees,p->scale);
                for(unsigned d=0;d<2;d++) {
                    uint32_t draw=read32(p->handle+336+4*d),r=0;
                    if(draw)call(0x9bcd00,&draw,1,&source_break[i].alpha,1,&r);
                }
            }
        }
    }
}
