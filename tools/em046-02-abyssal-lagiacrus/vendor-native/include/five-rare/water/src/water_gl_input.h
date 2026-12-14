/* JP96 device20DF604: raw signed axes, source deadzone and radius. */
#ifndef WATER_GL_INPUT_H
#define WATER_GL_INPUT_H
typedef struct {uint16_t angle,magnitude;} WaterGlStick;
typedef struct {float current,previous;} WaterGlInputGate;
static void water_gl_input_gate_close(WaterGlInputGate *gate) {
 gate->current=gate->previous=15;
}
static void water_gl_input_gate_tick(WaterGlInputGate *gate,float tick) {
 if(gate->current>0) {gate->previous=gate->current;gate->current-=tick;}
}
/* JP2289C88..D38, after the manual-camera update. The source default
 * camera12B is zero: approach -1000 by48 per30Hz tick, snap on crossing.
 * Manual pitch input retains its own30-tick delay before this producer. */
static unsigned water_gl_surface_camera_step(bool surface,bool manual,float delay,
 float tick,int16_t *pitch) {
 if(!surface || manual || delay>0)return 0;
 unsigned step=(uint16_t)(int)(48.f*tick);
 int next=*pitch;bool below=next < -0x1000;
 next=below?next+(int)step:next-(int)step;
 *pitch=(int16_t)next;
 if((below && next > -0x1000) || (!below && next < -0x1000)) {
  *pitch=-0x1000;return 2;
 }
 return 1;
}
/* JP2894868 multiplies the float factor before truncating to one byte.
 *GU178234 instead multiplies the later contact result; do not apply both. */
static uint8_t water_gl_bounce_coefficient(bool buff,unsigned count) {
 float factor=buff?1.1f:1.f;
 for(unsigned i=0;i<count;i++)factor*=1.05f;
 return (uint8_t)(unsigned)(100.f*factor);
}
typedef struct {
 bool active,held;
 unsigned state;
 float duration,previous;
} WaterGlBInput;
/* JP2868E48 and286A2C8..40C. The caller supplies the input restriction
 * and action gate separately; release retains duration for one update. */
static unsigned water_gl_b_step(WaterGlBInput *b,bool fresh,bool held,
 bool restricted,float gate,float tick,WaterGlStick stick) {
 bool previous_held=b->held;
 if(!b->active) {
  b->duration=b->previous=0;
  if(held && !restricted){b->active=true;b->duration=b->previous=1;}
 } else if(held) {
  b->previous=b->duration;b->duration=fminf(100,b->duration+tick);
 } else b->active=false;
 unsigned tokens=0;
 if(!fresh && held && b->duration>4 && gate<=0 && b->state!=2 && stick.magnitude>=12000) {
  if(stick.angle>=0x2000 && stick.angle<=0x6000)tokens|=1;
  else if(stick.angle>=0xa000 && stick.angle<=0xe000)tokens|=2;
  if(tokens)b->state=1;
 }
 if(previous_held && !held && gate<=0 && b->duration<=10){tokens|=4;b->state=2;}
 b->held=held;return tokens;
}
/* JP28698F0: the option changes only the reference angle; the direction
 * gate remains50, independent of the movement class's12000 threshold. */
static uint16_t water_gl_relative_angle(uint16_t raw,bool project,uint16_t body,uint16_t camera) {
 return (uint16_t)(raw-(project?(uint16_t)(body-camera):0));
}
static bool water_gl_angle_in(uint16_t angle,uint16_t lo,uint16_t hi) {
 return (uint16_t)(angle-lo)<=(uint16_t)(hi-lo);
}
typedef struct {uint16_t yaw;int16_t pitch;} WaterGlRequestAngles;
typedef struct {uint16_t yaw;int8_t tilt;} WaterGlAim;
/* JP28A4638 mode4, including token priority and28D1DB0's signed-byte
 * narrowing before clamp. Tokens are current OR previous, as286BFFC(-1). */
static WaterGlAim water_gl_aim_step(WaterGlAim in,uint32_t tokens,unsigned option,float tick) {
 bool up=(tokens&(1u<<18))!=0,down=!up && (tokens&(1u<<19));
 bool left=(tokens&(1u<<10))!=0,right=!left && (tokens&(1u<<11));
 if(option&1){bool tmp=up;up=down;down=tmp;}
 if(option&2){bool tmp=left;left=right;right=tmp;}
 if(up || down) {
  int tilt=(int8_t)(int)fmaf(up?5.f:-5.f,tick*.5f,(float)in.tilt);
  in.tilt=(int8_t)(tilt>100?100:tilt < -100?-100:tilt);
 }
 if(left || right)in.yaw=(uint16_t)(int)fmaf(left?384.f:-384.f,tick*.5f,(float)in.yaw);
 return in;
}
typedef struct {unsigned logical,start;float primary,secondary;} WaterGlOverlay;
static WaterGlOverlay water_gl_aim_overlay(int tilt,bool firing,float frame) {
 float weight=abs(tilt)*.01f;
 unsigned logical=tilt>0?(firing?1187:1168):tilt<0?(firing?1188:1169):0;
 return (WaterGlOverlay){logical,logical?(unsigned)(int)(frame+2.f):0,1.f-weight,weight};
}
/* JP286C130: yaw is camera+raw-4000; camera pitch changes only the
 * vertical projection. Source camera+12A surface state preserves184. */
static WaterGlRequestAngles water_gl_camera_target(uint16_t camera,int16_t camera_pitch,
 uint16_t raw,bool preserve_pitch,int16_t previous_pitch) {
 float radians=(int16_t)(raw-0x4000)*(6.2831853071795864769f/65536);
 float p=camera_pitch*(6.2831853071795864769f/65536);
 float x=sinf(radians),z=cosf(radians)*cosf(p),y=cosf(radians)*sinf(p);
 int16_t pitch=preserve_pitch?previous_pitch:(int16_t)(int)(atan2f(y,sqrtf(x*x+z*z))*
  (65536/6.2831853071795864769f));
 return (WaterGlRequestAngles){(uint16_t)(camera+raw-0x4000),pitch};
}
static int16_t water_gl_pitch_adjust(int16_t pitch,bool up,bool down,bool surface_block) {
 if(up && !surface_block)pitch=(int16_t)(pitch-0x400);
 else if(down)pitch=(int16_t)(pitch+0x400);
 else if(pitch>=0)pitch=pitch<0x300?0:(int16_t)(pitch-0x300);
 else pitch=pitch>=-0x300?0:(int16_t)(pitch+0x300);
 if(pitch < -0x3e93)pitch=-0x3e93;
 if(pitch > 0x3e94)pitch=0x3e94;
 return pitch;
}
/* JP289F150/286C0E4 precedes2894A48. REC180 is the target yaw;
 * REC120 is the current body yaw. The type9 request's1000 correction
 * queries direction again after the accepted command updates that target. */
static WaterGlRequestAngles water_gl_request_angles(unsigned flags,bool orient,
 unsigned magnitude,uint16_t raw,bool project,uint16_t camera,
 uint16_t target,int16_t pitch) {
 if(orient && magnitude>=12000)target=(uint16_t)(camera+raw-0x4000);
 if((flags&0x1000) && magnitude>=50) { /* reachable type9 flag1080 */
  uint16_t direction=water_gl_relative_angle(raw,project,target,camera);
  if(water_gl_angle_in(direction,0x6000,0xa000))target=(uint16_t)(target+0x1000);
  else if(water_gl_angle_in(direction,0xe000,0x2000))target=(uint16_t)(target-0x1000);
 }
 return (WaterGlRequestAngles){target,(flags&0x80)?pitch:0};
}
static WaterGlStick water_gl_stick(int32_t x,int32_t y) {
 WaterGlStick out={0};
 /* PPC frsp precedes its double-precision sqrt library call; rounding the
  * result to float again changes integer boundaries (e.g. axis7679). */
 unsigned magnitude=(unsigned)sqrt((double)(float)((int64_t)x*x+(int64_t)y*y));
 if(magnitude<7500)return out;
 out.magnitude=(uint16_t)(magnitude>32767?32767:magnitude);
 float radians=atan2f((float)y,(float)x);
 if(radians<0)radians+=6.283185482025146484375f;
 unsigned degrees=(unsigned)(360.0f*(radians/6.283185482025146484375f));
 out.angle=(uint16_t)(degrees*65536u/360u);
 return out;
}
#endif
