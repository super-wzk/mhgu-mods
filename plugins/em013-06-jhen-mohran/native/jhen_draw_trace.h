/* One bounded main-thread summary of the first cruise. No drawing
 * observers, screen-thread I/O, allocations or per-frame formatting. */
extern void jhen_trace_report(const uint32_t *);
static struct {
    uint32_t ticks,done;
    float dt_max,last_speed,max_drop;
    uint32_t sample[16];
} jhen_first_cruise;
static void jhen_measure_cruise(uint32_t a,float frames) {
    if(jhen_first_cruise.done)return;
    const JhenCruise *c=&g_jhen.source_cruise;
    const bool moving=g_jhen.area==1 && g_jhen.action_cat==6 &&
        g_jhen.action_id==10 && c->phase==2;
    uint32_t *v=jhen_first_cruise.sample;
    if(moving) {
        ++jhen_first_cruise.ticks;
        const float speed=hypotf(c->velocity[0],c->velocity[2]);
        float drop=jhen_first_cruise.last_speed-speed;
        jhen_first_cruise.last_speed=speed;
        if(frames>jhen_first_cruise.dt_max)jhen_first_cruise.dt_max=frames;
        if(drop>jhen_first_cruise.max_drop || jhen_first_cruise.ticks==1) {
            if(drop>0)jhen_first_cruise.max_drop=drop;
            v[2]=jhen_first_cruise.ticks;
            memcpy(v+3,&frames,4);
            memcpy(v+4,&speed,4);
            v[5]=g_jhen.yaw_u16;
            v[6]=read16(a+0x4b4u); v[7]=read16(a+0x5f4u);
            v[8]=read32(a+0x500u); v[9]=read32(a+0x640u);
            v[10]=read32(a+0x4f8u); v[11]=read32(a+0x638u);
        }
        if(jhen_first_cruise.ticks<480)return;
    }
    if(!jhen_first_cruise.ticks)return;
    jhen_first_cruise.done=1;
    v[0]=19; v[1]=jhen_first_cruise.ticks;
    memcpy(v+12,&jhen_first_cruise.dt_max,4);
    memcpy(v+13,&jhen_first_cruise.max_drop,4);
    memcpy(v+14,&g_jhen.pos[0],4);
    memcpy(v+15,&g_jhen.pos[2],4);
    jhen_trace_report(v);
}
