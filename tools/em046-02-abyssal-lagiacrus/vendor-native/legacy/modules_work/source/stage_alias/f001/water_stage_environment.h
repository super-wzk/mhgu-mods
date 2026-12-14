/* JP96 m14 source selectors; GU owns lights and render constants. */
#include "tainted_geometry.h"
#include "tainted_visual_inputs.h"
static uint32_t env_u32(uint32_t p){uint32_t v;memcpy(&v,(void*)(UINT64_C(0x10000000000)+p),4);return v;}
static float env_f32(uint32_t p){float v;memcpy(&v,(void*)(UINT64_C(0x10000000000)+p),4);return v;}
static void env_put(uint32_t p,const void *v,size_t n){memcpy((void*)(UINT64_C(0x10000000000)+p),v,n);}
static void env_putf(uint32_t p,float v){env_put(p,&v,4);}
static void env_putu(uint32_t p,uint32_t v){env_put(p,&v,4);}
static bool env_private(void){
    uint32_t st=env_u32(MAIN+0x188ca48),q=env_u32(MAIN+0x188ae38);
    unsigned id=q?env_u32(q+0xd68):0;
    if(!id){q=env_u32(MAIN+0x188ad90);id=q?env_u32(q+0xe0):0;}
    return st && (env_u32(st+0x48)&255)==HOST_STAGE && (id==11503u || id==11584u);
}
typedef struct {unsigned area,water;uint32_t camera;unsigned ground;} TaintedView;
static unsigned tainted_camera_kind(float x,float y,float z){
    int cx=(int)floorf(x/1000),cz=(int)floorf(z/1000);
    float below=-INFINITY,above=INFINITY;unsigned below_kind=0,above_kind=0;
    for(unsigned c=0;c<sizeof tainted_cells/sizeof tainted_cells[0];c++){
        if(tainted_cells[c].x!=cx || tainted_cells[c].z!=cz)continue;
        for(unsigned j=0;j<tainted_cells[c].count;j++){
            unsigned i=tainted_indices[tainted_cells[c].start+j];float h;
            if(!tainted_triangle_height(i,x,z,&h))continue;
            unsigned kind=tainted_floor_kinds[i];
            if(h<=y+50){if(h>below){below=h;below_kind=kind;}}
            else if(h<above){above=h;above_kind=kind;}
        }
        break;
    }
    return isfinite(below)?below_kind:above_kind;
}
/* 227EA94/2135330 classify ground at the camera, not at the hunter;
 * 2123114 tests its low3 bits and eye.y<0. Map14 excludes camp. */
static TaintedView tainted_view(void){
    TaintedView v={.area=UINT32_MAX};
    uint32_t pm=env_u32(MAIN+0x1885b58),a=pm?env_u32(pm+0x1c):0;
    if(!a)return v;
    v.area=env_u32(a+0x1054)&255;
    uint32_t cm=env_u32(MAIN+0x2126504);v.camera=cm?env_u32(cm+0x54):0;
    if(v.area!=1 || !v.camera)return v;
    float y=env_f32(v.camera+0x44);
    v.ground=tainted_camera_kind(env_f32(v.camera+0x40),y,env_f32(v.camera+0x48));
    v.water=(v.ground&7)!=0 && y<0;
    return v;
}
static void environment_player_area(void){}
static void environment_summary(void){}
static bool tainted_dir(uint32_t p,const float *d){
    for(unsigned i=0;i<3;i++)if(fabsf(env_f32(p+960+4*i)-d[i])>.00001f)return false;
    return true;
}
/* JP96 214A554: interpolate bytes once per actor-light update. The render
 * constant producer can run more than once; it must only read the result. */
static struct {uint32_t light,owner;uint8_t rgb[3];} tainted_actor_colour[2];
static uint8_t tainted_colour_step(uint8_t current,uint8_t target){
    float step=(float)((int)target-current)/255.f;
    step=step/5.f;step=step*255.f;
    if(step>0.f && step<1.f)step=1.f;
    return (uint8_t)((float)current+step);
}
static void tainted_source_light(uint32_t p,bool advance){
    uint32_t vt=env_u32(p);
    bool owned_type=vt==MAIN+0x176bfe0u;
    if((vt==MAIN+0x178b774u || owned_type) && env_private()){
        TaintedView view=tainted_view();
        /* r76 actor lights use group 0x0f00, not scene group1. Both camera
         * branches must replace the GU StageDataSet inputs before constants. */
        uint32_t group=env_u32(p+52);
        bool camera_light=!owned_type && group==0x10 && (env_u32(p+48)&0x10);
        bool selected=group==1 || camera_light || (owned_type && group);
        if(view.area<2 && selected){
            /* Ordinary InfiniteLight ends at 0x3d0. The owner/index fields
             * belong only to the player subclass, not the scene lights. */
            int role=-1;uint32_t owner=owned_type?env_u32(p+976):0;
            if(camera_light)role=2;
            else if(owner){unsigned index=env_u32(p+980)&255;if(index<2)role=(int)index;}
            else for(unsigned i=0;i<3;i++)for(unsigned branch=0;branch<2;branch++)
                if(tainted_dir(p,tainted_lights[view.area][branch][i]+3))role=(int)i;
            if(role>=0){
                const float *v=tainted_lights[view.area][view.water][role];
                float rgb[3]={v[0],v[1],v[2]};
                uint32_t pm=env_u32(MAIN+0x1885b58);
                bool local=owned_type && owner && pm && owner==env_u32(pm+0x1c);
                if(local && role<2){
                    unsigned slot=(unsigned)role;
                    bool known=tainted_actor_colour[slot].light==p && tainted_actor_colour[slot].owner==owner;
                    if(advance){
                        for(unsigned i=0;i<3;i++){
                            uint8_t target=(uint8_t)lroundf(v[i]*255.f);
                            tainted_actor_colour[slot].rgb[i]=known?
                                tainted_colour_step(tainted_actor_colour[slot].rgb[i],target):target;
                        }
                        tainted_actor_colour[slot].light=p;tainted_actor_colour[slot].owner=owner;known=true;
                    }
                    if(known)for(unsigned i=0;i<3;i++)rgb[i]=(float)tainted_actor_colour[slot].rgb[i]/255.f;
                }
                /* User-requested cosmetic lift: local hunter on land only.
                 * Always derive from source, never multiply last frame. */
                float gain=local && !view.water ? 1.05f : 1.f;
                for(unsigned i=0;i<3;i++)rgb[i]*=gain;
                env_put(p+80,rgb,12);env_put(p+960,v+3,12);env_putf(p+56,0);
                static unsigned seen;unsigned bit=1u<<(view.area*6+view.water*3+(unsigned)role+(owned_type?12:0));
                if(host_log && !(seen&bit)){
                    seen|=bit;
                    host_log("[TaintedVisual] light area=%u water=%u role=%d owner=%08x group=%08x ground=%x eye_y=%.3f rgb=(%.6f,%.6f,%.6f)\n",
                        view.area,view.water,role,owner,group,view.ground,view.camera?env_f32(view.camera+0x44):0,rgb[0],rgb[1],rgb[2]);
                }
            }
        }
    }
}
static void environment_light(Cpu *c){
    tainted_source_light(c->r[0],false);
    original(c,MAIN+0x923650);
}
static void environment_actor_light_update(Cpu *c){
    uint32_t p=c->r[0];
    original(c,MAIN+0x53d554);
    /* Festa refreshes colour/balance from StageDataSet and copies its scene
     * template's direction each frame. Restore source inputs at that producer,
     * before the native light buffer is built/submitted. */
    tainted_source_light(p,true);
}
static void environment_light_delete(Cpu *c){
    for(unsigned i=0;i<2;i++)if(tainted_actor_colour[i].light==c->r[0])tainted_actor_colour[i].light=0;
    original(c,MAIN+0x923420);
}
