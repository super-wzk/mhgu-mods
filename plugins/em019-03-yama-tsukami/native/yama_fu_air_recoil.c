/* FU major4/minors2..5 handler control only (09d1ec70..09d1eebc).
 * Animation/script-reset callbacks are explicit commands, not fabricated clocks.
 * GU installation and damage admission are separate; no host memory writes.
 */
#include <stdint.h>
typedef struct {
 uint32_t minor,step,flags410,mode,animation_flags,pending;
 float speed_factor;
} YamaAirRecoil;
typedef struct {
 uint32_t supported,animation,slot,reset_script,complete,major,minor,argument;
} YamaAirRecoilCommands;
void yama_air_recoil_tick(YamaAirRecoil*s,YamaAirRecoilCommands*out){
 *out=(YamaAirRecoilCommands){0};
 if((s->minor<2||s->minor>5)&&s->minor!=15)return;
 out->supported=1;
 if(s->step==0){
  s->step=1;s->flags410&=~2u;if(s->minor!=15)s->mode=2;
  out->animation=1;out->slot=s->minor==2||s->minor==15?60:(s->minor==3?61:67);
  /* 09abaff0 -> 09ac8b78 resets the interpreter; not a bone-root clear. */
  out->reset_script=1;
 }else if(s->step==1&&!(s->animation_flags&1)){
  /* Only minor2 increments its step before the shared completion helper.
   * Do not normalize away this difference: the original bytes retain it. */
  if(s->minor==2||s->minor==15)s->step=2;
  s->speed_factor=1.f;s->flags410&=~2u;s->pending=1;
  if(s->minor!=15)s->mode=2;
  out->complete=1;out->major=s->mode?2:0;out->minor=s->mode?0:1;out->argument=0;
 }
}
