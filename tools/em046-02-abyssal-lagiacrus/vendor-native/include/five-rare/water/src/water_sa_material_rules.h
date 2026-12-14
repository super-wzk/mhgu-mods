#ifndef WATER_SA_MATERIAL_RULES_H
#define WATER_SA_MATERIAL_RULES_H
#include "../build/weapon-switchaxe/water_sa_material_data.h"
static const WaterSaMaterialKey *water_sa_material_sample(unsigned variant,unsigned motion,
 bool sword,bool drawn,bool blend,float frame) {
 unsigned mi=0;
 for(unsigned i=0;i<sizeof water_sa_part_motions/sizeof water_sa_part_motions[0];i++)
  if(water_sa_part_motions[i]==motion)mi=i;
 if(water_sa_part_motions[mi]!=motion)
  for(unsigned i=0;i<sizeof water_sa_part_motions/sizeof water_sa_part_motions[0];i++)
   if(water_sa_part_motions[i]==1050)mi=i;
 unsigned ti=water_sa_material_indices[variant][sword][drawn][mi][blend];
 const typeof(water_sa_material_tracks[0])*t=&water_sa_material_tracks[ti];
 const WaterSaMaterialKey *key=&water_sa_material_keys[t->offset];
 for(unsigned i=1;i<t->count && frame>=water_sa_material_keys[t->offset+i].frame;i++)
  key=&water_sa_material_keys[t->offset+i];
 return key;
}
static unsigned water_sa_material_byte(float value) {
 return value>1?255:(unsigned)(int)(value*255.f)&255;
}
static unsigned water_sa_material_alpha(unsigned before,bool reset) {
 return reset?255:before>10?before-10:0;
}
/* JP282413C..2824198 also names land/common counterparts. They are outside
 * the underwater SRT table, whose fallback must not erase this reset rule. */
static bool water_sa_material_reset(unsigned motion) {
 return motion==313 || motion==356 || motion==1140 || motion==1190 ||
        motion==1142 || motion==1192;
}
#endif
