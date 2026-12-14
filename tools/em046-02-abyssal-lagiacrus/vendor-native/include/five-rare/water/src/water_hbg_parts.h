/* Independent JP96 gun SRT after GU's final equipment callback. Reuse the
 * accepted SA matrix/quaternion/native hierarchy consumer, retaining the
 * model's native root, visibility metadata and equipped shield/power parts. */
#include "../build/weapon-heavybowgun/water_hbg_parts_data.h"
static void water_hbg_parts_sample(unsigned variant,unsigned part,unsigned clip,
    bool blend,float frame,float pose[45]) {
    const WaterHbgPartTrack *t=&water_hbg_part_tracks[water_hbg_part_indices[variant][part][clip][blend]];
    const WaterHbgPartKey *a=&water_hbg_part_keys[t->offset],*b=a;
    for(unsigned i=1;i<t->count;i++) {
        b=&water_hbg_part_keys[t->offset+i];if(frame<=b->frame)break;a=b;
    }
    float alpha=b->frame>a->frame?fminf(fmaxf((frame-a->frame)/(b->frame-a->frame),0),1):0;
    for(unsigned k=0;k<45;k++)pose[k]=a->value[k]+(b->value[k]-a->value[k])*alpha;
}
static void water_hbg_parts_apply(uint32_t model) {
    uint32_t actor=read32(model+0x30);
    if(!actor || !water_hbg_type(actor) || forced(actor) || read32(actor+0x23a0)!=model)return;
    bool local=actor==s.actor && owned(actor) && water_lbg_active() && private_action(actor);
    if(!local && !water_lbg_net_remote(actor))return;
    uint32_t resource=read32(model+0xf0);if(!resource || !span(resource+8,64))return;
    const char *path=(const char*)(GB+resource+8),*name=path;
    for(unsigned i=0;i<64 && path[i];i++)if(path[i]=='\\' || path[i]=='/')name=path+i+1;
    unsigned variant=~0u;
    for(unsigned i=0;i<sizeof water_hbg_part_models/sizeof *water_hbg_part_models;i++)
        if(!strncmp(name,water_hbg_part_models[i].name,32)){variant=water_hbg_part_models[i].variant;break;}
    if(variant==~0u)return;
    unsigned logical=local?lbg.logical:water_lbg_net_motion(actor),clip=water_hbg_clip(logical);
    if(clip==~0u)return;
    uint32_t equipped=0,ignored=0;
    /* These are the verified GU virtual equipment queries used by30FF24,
     * rather than the gameplay guard-admission hook at118AF10. */
    uint32_t vt=read32(actor),args[]={actor};unsigned part=0;
    if(call(read32(vt+0x2e4),args,1,NULL,0,&equipped) && equipped)part=1;
    else if(call(read32(vt+0x2e0),args,1,NULL,0,&equipped) && equipped)part=2;
    float pose[45];
    WaterLbgPeer *peer=local?NULL:water_lbg_peer(actor,false);
    float previous=local?lbg.part_previous:peer->runtime.part_previous;
    water_hbg_parts_sample(variant,part,clip,f32(actor+0x4f4)>0,previous,pose);
    uint32_t bind=read32(resource+0x6c),bones=read32(model+0x494),order=read32(model+0x49c);
    if(!bind || !bones || !order)return;
    bool changed[256]={0};
    for(unsigned i=0;i<u32(model+0x490);i++) {
        unsigned index=u8(order+i);uint32_t bone=bones+index*0xa0;
        unsigned joint=u8(bone+0x93),parent=(u32(bone+0x90)>>8)&255;
        if(joint>=1 && joint<=5) {
            const float *p=pose+9*(joint-1);float matrix[16];
            water_sa_part_matrix((const float*)(GB+bind+index*64),p+6,matrix);
            memcpy((void*)(GB+scratch+1008),matrix,64);
            if(!invoke(0x72ea8,bone+0x60,scratch+1008,0,0,&ignored))return;
            memcpy((void*)(GB+bone+0x70),p,12);
            for(unsigned j=0;j<3;j++)putf(bone+0x80+j*4,f32(bind+index*64+48+j*4)+p[3+j]);
            changed[index]=true;
        } else if(parent!=255 && changed[parent])changed[index]=true;
        if(changed[index] && !invoke(0x94e7b4,model,bone,0,0,&ignored))return;
    }
}
static void water_weapon_parts_hook(Cpu *c) {
    uint32_t model=c->r[0];water_sa_parts_hook(c);
    Cpu *before=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    water_hbg_parts_apply(model);active_cpu=before;in_call=nested;
}
