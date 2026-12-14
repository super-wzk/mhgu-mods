#pragma once
#include <stdint.h>
typedef uint32_t U;
typedef uint8_t B;
typedef struct {
 U actor,record,stamp,epoch;
 int roster;
 U generation,action_stage,area;

 U blast_id,rock_id;
 struct MoltenMotion {
   float aim[4],stride[2],rotation[3],scale;
   B enabled,terrain,side,smoke;
   uint16_t hit;
   B red,flags;
   void *material;
   U stage;
   float time;
   U mode;
   float vectors[12];
 } storage, *motion;
 U offsets[3];
 U shells_registered;
 struct {
   void (*step)(U);
   U key;
 } action, intent;
} ClState;
int cl_birth(U actor,U stamp,int roster);
void cl_release(U actor);
ClState *cl_lookup(U actor);
