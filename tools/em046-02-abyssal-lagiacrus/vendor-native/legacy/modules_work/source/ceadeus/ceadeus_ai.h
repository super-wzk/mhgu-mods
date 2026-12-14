#ifndef CEADEUS_AI_H
#define CEADEUS_AI_H
#include "ceadeus_actions.h"
CE_API uint32_t ceadeus_source_point(uint32_t area,uint32_t point,float *out);
CE_API uint32_t ceadeus_source_point_species(uint32_t species,uint32_t area,uint32_t point,float *out);
CE_API uint32_t ceadeus_distance_band(const float *own,const float *target);
#endif
