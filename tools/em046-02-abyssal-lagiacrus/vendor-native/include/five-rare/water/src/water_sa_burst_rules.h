#ifndef WATER_SA_BURST_RULES_H
#define WATER_SA_BURST_RULES_H
/* JP22E7568/22E83C0/22E8248/22E7F4C. Bit0: submit pose,
 * bit1: stop emission, bit2: retire controller. Particle lifetime stays native. */
typedef struct {unsigned selector,phase,marker;float remaining,fade;} WaterSaBurstLife;
static unsigned water_sa_burst_step(WaterSaBurstLife *f,unsigned group,unsigned request,float frame,float dt) {
 if(f->phase>1) {
  if(f->selector<6)return 4;
  unsigned flags=1;
  if(!f->marker){f->marker=1;f->fade=10;flags|=2;}
  f->fade-=dt;
  if(f->fade<0)f->phase++;
  return flags;
 }
 if(f->selector<6 && group!=4){f->phase++;f->marker=2;return 0;}
 f->remaining-=dt;
 bool keep=f->remaining>=0;
 if(f->selector>=6) {
  keep=false;
  if(group==4) {
   if(request>=77 && request<=80)keep=frame<108;
   else if(request==81)keep=frame<10;
   else if(request==89){if(!f->marker)f->marker=1;keep=true;}
  }
  if(!keep){f->phase++;f->marker=0;return 0;}
 } else if(!keep){f->phase++;return 0;}
 return 1;
}
#endif
