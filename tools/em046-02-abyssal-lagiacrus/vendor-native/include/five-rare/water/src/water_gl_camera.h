/* JP212357C/227E91C/227E4CC. Only GL's source cues0 and41 are owned. */
typedef struct {
 bool active;
 unsigned selector;
 float remaining,origin[3];
} WaterGlCameraCue;
static WaterGlCameraCue gl_camera;
static uint16_t water_gl_camera_yaw(float x,float z) {
 /* JP205D318, including the original +0.5 then truncation for negatives. */
 return (uint16_t)(int)(atan2f(x,z)*65536.f/(2.f*PI)+.5f);
}
static void water_gl_camera_sample(WaterGlCameraCue *cue,float step,float distance,
 uint16_t yaw,float out[3]) {
 out[0]=out[1]=out[2]=0;
 if(!cue->active)return;
 cue->remaining-=step;
 if((int)cue->remaining<=0){cue->remaining=0;cue->active=false;return;}
 float length=cue->selector==65?20:10,amplitude=cue->selector==65?12:16;
 float phase=fmaf(cue->remaining/length,180.f,90.f)*(2.f*PI)/360.f;
 amplitude*=fmaf(-(sinf(phase)+1.f),.5f,1.f);
 amplitude*=distance>2000?0:1.f-distance/2000.f;
 int parity=(int)cue->remaining>>1;
 amplitude*=(parity&1)?-1.f:1.f;
 out[1]=amplitude;
 if(cue->selector==65 && cue->remaining>10) {
  float x=amplitude*.5f*((parity&2)?-1.f:1.f);
  float angle=yaw*(2.f*PI)/65536.f;
  out[0]=cosf(angle)*x;out[2]=-sinf(angle)*x;
 }
}
static void water_gl_camera_emit(unsigned selector) {
 gl_camera=(WaterGlCameraCue){.active=true,.selector=selector,
  .remaining=selector==65?20:10};
 for(unsigned k=0;k<3;k++)gl_camera.origin[k]=f32(s.actor+0x40+4*k);
}
static void water_gl_camera_hook(Cpu *c) {
 uint32_t camera=c->r[0];
 /* Native21A90 has already selected its pose and added native impact cues.
  * Only220A4 reaches this finalisation call before1C334 builds the view.
  * Feed equal world deltas to eye/target: source Y is world-up, not GU's
  * pitched view-up. No persistent pose fields or native cue are replaced. */
 if(c->r[14]==MAIN+0x220a8 && gl_camera.active && water_gl_scope(s.actor) &&
    !s.fault && read32(camera+0x85c)==s.actor) {
  float eye[3],d[3],distance=0;
  for(unsigned k=0;k<3;k++) {
   eye[k]=f32(camera+0x40+4*k);
   float a=gl_camera.origin[k]-eye[k];distance=fmaf(a,a,distance);
  }
  uint16_t yaw=water_gl_camera_yaw(eye[0]-f32(camera+0x60),eye[2]-f32(camera+0x68));
  water_gl_camera_sample(&gl_camera,f32(camera+0x1c)*.5f,sqrtf(distance),yaw,d);
  for(unsigned k=0;k<3;k++) {
   putf(camera+0x40+4*k,eye[k]+d[k]);
   putf(camera+0x60+4*k,f32(camera+0x60+4*k)+d[k]);
  }
 }
 water_lbg_shot_camera_final(c);
 original(c,MAIN+0x22350);
}
static void water_gl_native_camera_cue_hook(Cpu *c) {
 /* GU1193FFC's special-ammo camera requests share this entry. Keep a
  * single hook registration and exclude only the synchronous LBG shot. */
 if(water_lbg_native_camera_suppressed(c->r[0]))return;
 /* The native Wyvern queue writer posts GU event19 internally. Its source
  * replacement is emitted by our firing owner. Preserve all other callers. */
 if(c->r[14]==MAIN+0x11b0990 && c->r[1]==19 && water_gl_scope(c->r[0])) {
  c->r[0]=0;return;
 }
 original(c,MAIN+0x2a063c);
}
