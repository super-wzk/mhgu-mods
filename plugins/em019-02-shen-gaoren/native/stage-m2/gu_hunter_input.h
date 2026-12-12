#ifndef SHEN_GU_HUNTER_INPUT_H
#define SHEN_GU_HUNTER_INPUT_H
typedef unsigned int Hu32;
enum { HUNTER_PRESENT=1,HUNTER_CLASS=2,HUNTER_ACTIVE=4,HUNTER_TARGETABLE=8,
       HUNTER_FINITE=16,HUNTER_SAME_AREA=32 };
typedef struct {
    Hu32 object,valid,area,fu_stage,action_category,action_number;
    float xyz[3],distance3d;
    Hu32 unresolved;
} GuHunterInput;
typedef struct {Hu32 owner,updates,area;GuHunterInput hunters[4];} GuHunterInputs;
extern GuHunterInputs shen_m2_hunters;
void shen_m2_hunters_sample(Hu32 base,void *obj);
void shen_m2_hunters_reset(void);
#endif
