/* FU09c3e698 st197 player floor selection. Included after world_provider:
 * reuse the original grid/triangles and projected-point predicate, but NOT
 * the monster's zero-floor rule. Input is FU coordinates, not GU coordinates.
 * Stage197 surface properties at09d63300 for IDs0/1/2 are0/0/1: neither
 * reject-bit5 nor special-floor-bit7 is set. Unknown properties fail closed.
 * Empty/outside cells have no certified classification; caller must wait.
 */
typedef struct {uint32_t flags,candidates;float height;} YamaHunterFloor;
__attribute__((visibility("default"))) int yama_hunter_floor(const float*p,YamaHunterFloor*q){
 if(!p||!q)return 0;*q=(YamaHunterFloor){0};
 for(int k=0;k<3;k++){
  union{float f;uint32_t u;}v={p[k]};if((v.u&0x7f800000)==0x7f800000)return 0;
 }
 float x=p[0],z=p[2];
 if(!(x>=8.f&&x<20032.f&&z>=8.f&&z<20032.f))return 0;
 int ix=(int)(x*(1.f/501.f)),iz=(int)(z*(1.f/501.f));
 if(ix<0||ix>=40||iz<0||iz>=40)return 0;
 unsigned off=m1_grid[ix*40+iz],flags[5],count=0;float h[5];
 for(;;){
  unsigned id=m1_indices[off++];if(id==65535)break;
  const M1Floor*t=&m1_floors[id];if(t->n[1]<=0)continue;
  float area=m1_orientation(t->v[0],t->v[1],t->v[2]);
  int expected=(int)area>0?2:1;if(m1_triangle(t,p)!=expected)continue;
  if(count>=5)continue;
  if((t->flags&255)>2)return 0;
  h[count]=-(t->d+(t->n[0]*x+t->n[2]*z))/t->n[1];
  flags[count++]=t->flags;
 }
 if(!count)return 0;
 unsigned pick=0;int eligible=0;float ceiling=50.f+p[1];
 /* One candidate bypasses eligible-height filtering in the original. With
  * multiple candidates choose highest <=Y+50, or lowest if none eligible.
  * All ties retain first grid occurrence. */
 if(count>1){
  for(unsigned k=0;k<count;k++)if(h[k]<=ceiling){
   if(!eligible||h[pick]<h[k])pick=k;eligible=1;
  }
  if(!eligible)for(unsigned k=1;k<count;k++)if(h[k]<h[pick])pick=k;
 }
 q->flags=flags[pick];q->candidates=count;q->height=h[pick]==0.f?0.f:h[pick];return 1;
}
/*09c3db00's point query uses the same first-five and height selection, with
 * no surface metadata. On empty/outside cells it returns the supplied Y.
 * This equivalence is specific to st197's three ordinary surface properties.*/
__attribute__((visibility("default"))) int yama_contact_ground(const float*p,float*height){
 if(!p||!height)return 0;
 for(int k=0;k<3;k++){
  union{float f;uint32_t u;}v={p[k]};if((v.u&0x7f800000)==0x7f800000)return 0;
 }
 YamaHunterFloor q;
 *height=yama_hunter_floor(p,&q)?q.height:(p[1]==0.f?0.f:p[1]);return 1;
}
