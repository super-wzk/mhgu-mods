#ifndef WATER_SA_PART_RULES_H
#define WATER_SA_PART_RULES_H
#include "../build/weapon-switchaxe/water_sa_parts_data.h"
typedef struct {float value[4][9];} WaterSaPartPose;
static void water_sa_part_sample(unsigned variant,unsigned motion,bool sword,bool drawn,bool blend,float frame,WaterSaPartPose *pose) {
 unsigned mi=0;
 for(unsigned i=0;i<sizeof water_sa_part_motions/sizeof water_sa_part_motions[0];i++)
  if(water_sa_part_motions[i]==motion)mi=i;
 if(water_sa_part_motions[mi]!=motion)
  for(unsigned i=0;i<sizeof water_sa_part_motions/sizeof water_sa_part_motions[0];i++)if(water_sa_part_motions[i]==1050)mi=i;
 const WaterSaPartTrack *t=&water_sa_part_tracks[water_sa_part_indices[variant][sword][drawn][mi][blend]];
 const WaterSaPartKey *a=&water_sa_part_keys[t->offset],*b=a;
 for(unsigned i=1;i<t->count;i++) {
  b=&water_sa_part_keys[t->offset+i];
  if(frame<=b->frame)break;
  a=b;
 }
 float alpha=b->frame>a->frame?fminf(fmaxf((frame-a->frame)/(b->frame-a->frame),0),1):0;
 for(unsigned k=0;k<36;k++)((float*)pose)[k]=a->value[k]+(b->value[k]-a->value[k])*alpha;
}
static void water_sa_part_matrix(const float bind[16],const float angles[3],float out[16]) {
 memcpy(out,bind,64);
 out[12]=out[13]=out[14]=0;out[15]=1;
 for(unsigned axis=0;axis<3;axis++) {
  /* JP2841F80..1FD8: float degrees->radians, fused index conversion,
   * then low12 bits of the source4096-entry table. */
  float radians=angles[axis]*.01745329424738884f;
  union {float f;uint32_t u;} index={.f=fmaf(radians,651.8986206054688f,12582912.f)};
  unsigned n=index.u&4095;
  float sn=water_sa_part_sin[n],cs=water_sa_part_sin[(n+1024)&4095];
  unsigned j=(axis+1)%3,k=(axis+2)%3;
  for(unsigned row=0;row<3;row++) {
   float a=out[4*row+j],b=out[4*row+k];
   out[4*row+j]=a*cs-b*sn;out[4*row+k]=a*sn+b*cs;
  }
 }
}
#endif
