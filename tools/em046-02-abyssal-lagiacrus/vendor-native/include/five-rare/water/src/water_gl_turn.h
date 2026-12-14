/* JP96 28A1448, underwater type9 logical motions (no swim3/4 roll drive). */
#ifndef WATER_GL_TURN_H
#define WATER_GL_TURN_H
typedef struct {uint16_t yaw,roll;int16_t pitch,lean;} WaterGlTurn;
static uint16_t water_gl_turn_angle(uint16_t current,uint16_t target,unsigned step) {
 uint16_t delta=(uint16_t)(target-current);
 if((uint16_t)(delta+step)<2*step)return target;
 return (uint16_t)(current+(delta<0x8000?(int)step:-(int)step));
}
static int16_t water_gl_turn_lean(int16_t previous,int drive,bool settle,float factor) {
 int next=(int16_t)(previous+(int)(drive*factor));
 if(next < -100)next=-100;
 if(next > 100)next=100;
 if(settle && previous*next<0)next=0;
 return (int16_t)next;
}
static WaterGlTurn water_gl_turn_step(WaterGlTurn in,uint16_t yaw,int16_t pitch,
 bool idle,float tick) {
 float factor=tick*.5f;
 unsigned step=(unsigned)(0x71c*factor);
 uint16_t delta=(uint16_t)(yaw-in.yaw);
 bool snap=(uint16_t)(delta+step)<2*step;
 in.yaw=water_gl_turn_angle(in.yaw,yaw,step);
 if(snap) {
  unsigned roll_step=(unsigned)(768*factor);
  if((unsigned)in.roll+roll_step<=0x600)in.roll=0;
  else in.roll=(uint16_t)(in.roll+(in.roll<0x8000?-(int)roll_step:(int)roll_step));
  unsigned settle_step=(unsigned)(256*factor);
  if((uint16_t)(delta+settle_step)<2*settle_step) {
   if(in.lean)in.lean=water_gl_turn_lean(in.lean,in.lean>0?-5:5,true,factor);
  } else in.lean=water_gl_turn_lean(in.lean,delta<0x8000?-10:10,false,factor);
 } else in.lean=water_gl_turn_lean(in.lean,delta<0x8000?-10:10,false,factor);
 int roll=(int16_t)in.roll;
 if(roll>0xa00)in.roll=0xa00;
 if(roll< -0xa00)in.roll=(uint16_t)-0xa00;
 in.pitch=(int16_t)water_gl_turn_angle((uint16_t)in.pitch,(uint16_t)pitch,
  (unsigned)((idle?0x16c:0x71c)*factor));
 return in;
}
#endif
