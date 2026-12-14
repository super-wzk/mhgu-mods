#pragma once
#include <stdint.h>
typedef uint32_t U;
typedef uint8_t B;
typedef struct {
 U actor,record,stamp,epoch;
 int roster;
 U generation,action_stage,area,observed;

 float macro_wait;
 U effect,family,tail_family;
 struct {
   B broken,mode,reserved[2];
   U state,attack;
   B flag,active,pad[2];
   float remaining;
 } visibility;
 struct {
   float reach[6],rage_scale;
   U initial;
   float angle[5],opened,elapsed,rate,delay,limit;
 } tuning;
 struct {
   B variant,side,combo,chain;
   U arguments[4];
   float path[4][4];
   U controls[3];
   uint16_t target;
   B orientation,flag;
   U sequence,stage,flags,substate;
   float speeds[3],weights[6];
   U mask,trail;
 } movement __attribute__((aligned(16)));
 U offsets[49];
 U shells_registered;
 struct {
   void (*step)(U);
   U key;
 } action, intent;
} ClState;
int cl_birth(U actor,U stamp,int roster);
int cl_current(ClState*,U,U);
void cl_unit_released(U);
ClState *cl_lookup(U actor);
