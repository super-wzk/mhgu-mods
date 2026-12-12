/* Four FU airborne reactions connected to the existing two-channel player.
 * Private development entry: no GU reaction suppression or live hook.
 * The seven-slot data profile maps FU1/22/23/24/60/61/67 to local0..6.
 */
#ifndef YAMA_PLAYERS_COMBINED
#include "yama_m1_binding.c"
#endif
#include "yama_fu_air_recoil.c"
typedef struct {
 YamaAirRecoil control;
 uint32_t active,major,recoil,variant,returned,ticks,script_resets;
} YamaAirPlayer;
__attribute__((visibility("default"))) uint32_t air_player_size(void){return sizeof(YamaAirPlayer);}
__attribute__((visibility("default"))) int air_player_begin(Entry*s,YamaAirPlayer*r,uint32_t minor){
 if(!s||!r||!s->pose||s->fault||s->pose->fault||r->active||((minor<2||minor>5)&&minor!=15))return 0;
 r->control=(YamaAirRecoil){minor,0,r->control.flags410,r->control.mode,0,s->pending,1.f};
 r->active=1;r->major=4;r->returned=0;r->ticks=0;r->script_resets=0;
 /* Original action initializer09d1aa50, only the four supported branches. */
 if(minor==2)r->recoil=1;
 else if(minor==3)r->recoil=2;
 else if(minor!=15){r->recoil=0;r->variant=minor==4?1:0;}
 s->minor=minor;s->step=0;s->speed_factor=1;s->decel=0;
 return 1;
}
__attribute__((visibility("default"))) int air_player_tick(Entry*s,YamaAirPlayer*r){
 if(!s||!r||!r->active||s->fault||!s->pose||s->pose->fault)return 0;
 YamaAirRecoilCommands cmd;
 r->control.animation_flags=s->ch[0].flags;
 r->control.pending=s->pending;r->control.speed_factor=s->speed_factor;
 yama_air_recoil_tick(&r->control,&cmd);
 if(!cmd.supported){s->fault=5;return 0;}
 s->step=r->control.step;s->speed_factor=r->control.speed_factor;
 if(cmd.animation){
#ifdef YAMA_PLAYERS_COMBINED
  int slot=recovery_slot(cmd.slot);if(slot<0){s->fault=5;return 0;}anim(s,slot);
#else
  anim(s,cmd.slot==60?4:(cmd.slot==61?5:6));
#endif
 }
 if(cmd.reset_script){
  /* Normal context: no 6db external action handshake. Reset descriptor1's
   * interpreter PC/stack; do not confuse this with clearing bone1 movement. */
  s->pending=0;s->pc=0x09d27648;s->level=0;s->root_index=1;s->return_pc=0;
  r->script_resets++;
 }
 if(cmd.complete){
  s->pending=1;r->major=cmd.major;
  if(cmd.major==2){action(s,0);dispatch(s,1);s->redispatch=0;}
  else{
   s->minor=1;s->step=1;
#ifdef YAMA_PLAYERS_COMBINED
   anim(s,recovery_slot(1));
#else
   anim(s,0);
#endif
  }
  r->active=0;r->returned=1;
 }
 for(int i=0;i<2;i++)s->ch[i].speed=2*s->speed_factor;
 whole(s);r->ticks++;s->updates++;
 return !s->fault&&!s->pose->fault;
}
