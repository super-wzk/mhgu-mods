/* Detached em020 head. Source25BE22C,25AFFE4,25B0794,25B08EC,25B0A30.
 * Engine model construction, draw, interaction and destruction stay native.
 * In water source duration48 is DOUBLED at25B05D0, not48 video frames. */
#include "ceadeus_horn_data.h"
typedef struct {
    float elapsed,phase_y,phase_x,position[3],target[3];
    uint32_t yaw;
    bool requested,accepted,started;
} CeHorn;

static void ce_horn_step(CeHorn *h,float dt,bool moving,float out[3],float q[4]) {
    float source_dt=dt*.5f;
    if(moving)h->elapsed+=source_dt;
    else {
        h->phase_y+=source_dt;if(h->phase_y>300.f)h->phase_y=0;
        h->phase_x+=source_dt;if(h->phase_x>420.f)h->phase_x=0;
    }
    /*25B08EC uses the CURRENT position, not a linear interpolation from start.
     * The water branch keeps this convergence after carving becomes ready. */
    float divisor=(CE_HORN_SOURCE_DURATION*2.f)*.25f;
    for(unsigned i=0;i<3;i++)out[i]=h->position[i]=
        fmaf(-(h->position[i]-h->target[i])/divisor,source_dt,h->position[i]);
    float roll=fminf(h->elapsed,40.f)*(90.f/40.f);
    uint32_t roll_word=(uint16_t)(uint32_t)(roll*65536.f/360.f+.5f),pitch_word=0;
    if(!moving) {
        /* Original25B1218/127C call atanf, not sinf. Preserve phase quantization. */
        float y_angle=(float)(uint16_t)(uint32_t)(h->phase_y/300.f*65535.f);
        float x_angle=(float)(uint16_t)(uint32_t)(h->phase_x/420.f*65535.f);
        out[1]+=20.f*atanf(y_angle*(1.f/65536.f)*6.2831854820251465f);
        float pitch=10.f*atanf(x_angle*(1.f/65536.f)*6.2831854820251465f);
        pitch_word=(uint16_t)(uint32_t)(pitch*65536.f/360.f+.5f);
    }
    /* Source short-angle X/Y/Z -> GU's model quaternion, same Euler order
     * used by74038's native32-byte physics-row rotation conversion. */
    float x=(float)(uint16_t)pitch_word*(3.1415927410125732f/65536.f);
    float y=(float)(uint16_t)h->yaw*(3.1415927410125732f/65536.f);
    float z=(float)(uint16_t)roll_word*(3.1415927410125732f/65536.f);
    float sx=sinf(x),cx=cosf(x),sy=sinf(y),cy=cosf(y),sz=sinf(z),cz=cosf(z);
    q[0]=sx*cy*cz-cx*sy*sz;q[1]=cx*sy*cz+sx*cy*sz;
    q[2]=cx*cy*sz-sx*sy*cz;q[3]=cx*cy*cz+sx*sy*sz;
}
