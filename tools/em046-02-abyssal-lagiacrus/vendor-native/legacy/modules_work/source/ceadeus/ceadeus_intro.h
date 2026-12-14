/* Scene49's world camera. Native GU consumes an up vector, not Euler angles. */
#ifndef CEADEUS_INTRO_H
#define CEADEUS_INTRO_H
#include "ceadeus_actions.h"
typedef struct {float eye[3],target[3],roll,fov;} CeDemoPose;
CE_API uint32_t ceadeus_demo_sample(float source_clock,CeDemoPose *);
CE_API uint32_t ceadeus_demo_scene_sample(unsigned scene,float source_clock,CeDemoPose *);
CE_API void ceadeus_demo_glow(float source_clock,uint8_t rgb[3]);
#endif
