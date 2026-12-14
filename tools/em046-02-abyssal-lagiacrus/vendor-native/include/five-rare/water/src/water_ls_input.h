/* Reuse the JP96 raw-axis and B-hold producers already executed for water GL.
 * LS tokens and command priority remain in the LS controller. */
typedef struct {uint16_t angle,magnitude;} WaterLsStick;
typedef struct {bool active,held;unsigned state;float duration,previous;} WaterLsBInput;
static WaterLsStick water_ls_stick(int32_t x,int32_t y) {
    WaterLsStick out={0};
    unsigned magnitude=(unsigned)sqrt((double)(float)((int64_t)x*x+(int64_t)y*y));
    if(magnitude<7500)return out;
    out.magnitude=(uint16_t)(magnitude>32767?32767:magnitude);
    float radians=atan2f((float)y,(float)x);
    if(radians<0)radians+=6.283185482025146484375f;
    unsigned degrees=(unsigned)(360.f*(radians/6.283185482025146484375f));
    out.angle=(uint16_t)(degrees*65536u/360u);return out;
}
static unsigned water_ls_b_step(WaterLsBInput *b,bool fresh,bool held,bool restricted,
                                float gate,float tick,WaterLsStick stick) {
    bool previous=b->held;
    if(!b->active) {
        b->duration=b->previous=0;
        if(held && !restricted){b->active=true;b->duration=b->previous=1;}
    } else if(held){b->previous=b->duration;b->duration=fminf(100,b->duration+tick);}
    else b->active=false;
    unsigned tokens=0;
    if(!fresh && held && b->duration>4 && gate<=0 && b->state!=2 && stick.magnitude>=12000) {
        if(stick.angle>=0x2000 && stick.angle<=0x6000)tokens=1;
        else if(stick.angle>=0xa000 && stick.angle<=0xe000)tokens=2;
        if(tokens)b->state=1;
    }
    if(previous && !held && gate<=0 && b->duration<=10){tokens|=4;b->state=2;}
    b->held=held;return tokens;
}
