/* JPv96 initializer241F1F4 ->20D2F84(kind1), updater22FC5F8.
 * A permanent controller distinct from the short-lived kind0/kind7 arcs. */
#include "water_abyssal_persistent_data.h"
static struct {
    unsigned phase,previous,mode,alpha,changes;
    float time;
    uint32_t children[7];
} persistent_electric;

static void persistent_electric_stop(void) {
    for(unsigned i=0;i<7;i++) {
        uint32_t h=persistent_electric.children[i],r=0;
        if(source_fx_live(h))invoke(0x32a400,h,0,0,0,&r);
    }
    memset(&persistent_electric,0,sizeof persistent_electric);
}
static unsigned persistent_electric_step(unsigned query,float dt) {
    if(query==1) {
        if(!persistent_electric.previous)persistent_electric.phase=1;
        persistent_electric.mode=1;
    } else if(query==2)persistent_electric.mode=0;
    else {
        persistent_electric.mode=2;
        if(persistent_electric.previous)persistent_electric.phase=3;
    }
    if(persistent_electric.phase==0)persistent_electric.alpha=0;
    else if(persistent_electric.phase==1 || persistent_electric.phase==3) {
        persistent_electric.time+=persistent_electric.phase==1?dt:-dt;
        if(persistent_electric.phase==1 && persistent_electric.time>25)
            persistent_electric.phase=2;
        if(persistent_electric.time<0) {
            persistent_electric.time=0;persistent_electric.phase=0;
        }
        /* Original2376720 table102516E8: integer clock, byte interpolation. */
        int tick=(int)persistent_electric.time;
        persistent_electric.alpha=tick<=15?0:tick>=25?255:(unsigned)((tick-15)*255/10);
    }
    persistent_electric.previous=query;
    return persistent_electric.mode==0?0x0fu:
        (persistent_electric.mode==1 || persistent_electric.phase!=0)?0x70u:0;
}
static void persistent_electric_tick(float dt,bool valid) {
    if(!valid){persistent_electric_stop();return;}
    if(!(dt>0))return;
    uint32_t query=0;
    if(!source_electrical_state(ab.actor,&query))return;
    unsigned previous=persistent_electric.previous;
    unsigned mask=persistent_electric_step(query,dt);
    for(unsigned i=0;i<7;i++) {
        uint32_t h=persistent_electric.children[i],r=0;
        if(!source_fx_live(h))h=0;
        if(!(mask&(1u<<i))) {
            if(h)invoke(0x32a400,h,0,0,0,&r);
            persistent_electric.children[i]=0;continue;
        }
        float position[3];
        if(!source_bone_offset(persistent_electric_rows[i].bone,
                persistent_electric_rows[i].offset,position))continue;
        /* Source uses actor+ED0 (model X scale), not relative-size product. */
        float scale=persistent_electric_rows[i].scale*f32(ab.actor+96);
        if(!h)h=source_post_fx_pose(persistent_electric_rows[i].id,position,NULL,scale);
        persistent_electric.children[i]=h;
        if(!h)continue;
        source_fx_transform(h,position,NULL,scale);
        source_common_water_rotation(h,persistent_electric_rows[i].bone);
        /* Source writes child+210 colour, NOT per-view visibility.
         * 030/031/033 control word=6: bit0x10 is clear, so original
         * 2A5AF28 ->2379BC0 ignores that colour altogether. Keep the EFL's
         * authored colours; applying aux+B1 as visibility hid rage arcs. */
    }
    if(query!=previous && log_line && persistent_electric.changes++<32)
        log_line("[WaterFx] persistent14 query=%u->%u phase=%u mask=%02x alpha=%u clock=%.2f\n",
            previous,query,persistent_electric.phase,mask,persistent_electric.alpha,persistent_electric.time);
}
