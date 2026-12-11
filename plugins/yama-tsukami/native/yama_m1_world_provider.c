/* st197 provider: original grid order and point predicates. Ground still
 * admits ordinary zero-height floors only. Uncertified body sweeps execute
 * the original FU collision CFG rather than surrendering to the GU host.
 */
#include "yama_m1_world_data.h"
#include "yama_m1_sweep_bounds.h"
#include "yama_fu_sweep_core.c"
_Static_assert(sizeof(m1_wall_planes)/sizeof(m1_wall_planes[0])==sizeof(m1_sweep_walls)/sizeof(m1_sweep_walls[0]),"wall bounds count");
static float m1_unsigned_float(uint32_t x){
 if(x&0x80000000u){float v=(float)(int32_t)((x>>1)|(x&1));return v+v;}
 return (float)(int32_t)x;
}
static float m1_orientation(const float*a,const float*b,const float*c){
 union{float f;uint32_t u;}left={(b[0]-a[0])*(c[2]-a[2])},right={(c[0]-a[0])*(b[2]-a[2])};
 float l=m1_unsigned_float(left.u),r=m1_unsigned_float(right.u);
 if(l==r+1.f||l==r-1.f)left.f=right.f;
 return left.f-right.f;
}
static int m1_triangle(const M1Floor*t,const float*p){
 float a=m1_orientation(t->v[0],t->v[1],t->v[2]);
 if(a==0)return 0;
 for(int k=0;k<3;k++){
  float e=m1_orientation(t->v[k],t->v[(k+1)%3],p);
  if(a<0?e>0:e<0)return 0;
 }
 return a<0?1:2;
}
static int m1_ground_query(const uint8_t*f,unsigned scene,YamaGroundResult*q){
 *q=(YamaGroundResult){0};q->hunter_scene=scene;
 for(int k=0;k<3;k++)q->position[k]=fuf((uint8_t*)f,0x200+4*k);
 if(scene!=197){q->result=-1;return 1;}
 float x=q->position[0],z=q->position[2];
 if(!(x>=8&&x<=20032&&z>=8&&z<=20032))return 0;
 int ix=(int)(x*(1.f/501.f)),iz=(int)(z*(1.f/501.f)),found=0;
 if(ix<0||ix>=40||iz<0||iz>=40)return 0;
 unsigned off=m1_grid[ix*40+iz],flag=0;
 for(;;){
  unsigned id=m1_indices[off++];if(id==65535)break;
  const M1Floor*t=&m1_floors[id];if(t->n[1]<=0)continue;
  float area=m1_orientation(t->v[0],t->v[1],t->v[2]);
  int expected=(int)area>0?2:1;if(m1_triangle(t,q->position)!=expected)continue;
  if(found>=5)continue;
  float height=-(t->d+(t->n[0]*x+t->n[2]*z))/t->n[1];
  if(height!=0||((t->flags&255)>2))return 0;
  /* Equal ordinary heights retain the first grid candidate in BOTH the
   * original maximum-eligible and minimum-fallback branches. */
  if(!found)flag=t->flags;found++;
 }
 if(!found)return 0;
 q->ground=0;q->secondary=fuf((uint8_t*)f,0x2a0);q->surface=flag;q->result=1;
 return 1;
}
/* A separating axis is only a certificate, never a response. Both endpoints
 * must be farther than radius+1 from EVERY triangle vertex on the same side.
 * Linear interpolation then proves separation for the whole swept segment.
 * Axis normalization is unnecessary: compare squared projection/norm. The
 * existing one-unit numerical margin and the original sphere are unchanged. */
static int m1_wall_axis(const YamaSweepQuery*q,const M1SweepWall*w,const float*a){
 float norm=0;for(int k=0;k<3;k++)norm+=a[k]*a[k];
 if(!(norm>0)||!__builtin_isfinite(norm))return 0;
 float smallest=0;
 for(int side=0;side<2;side++)for(int j=0;j<3;j++){
  const float*p=side?q->current_center:q->previous_center;float d=0;
  for(int k=0;k<3;k++)d+=(p[k]-w->v[j][k])*a[k];
  if(!(d>0)||!__builtin_isfinite(d))return 0;
  if((!side&&!j)||d<smallest)smallest=d;
 }
 float limit=q->radius+1.f;
 return smallest*smallest>limit*limit*norm;
}
static int m1_wall_separated(const YamaSweepQuery*q,const M1SweepWall*w){
 float mid[3],axis[3],facing=0;
 for(int k=0;k<3;k++){mid[k]=(q->previous_center[k]+q->current_center[k])*.5f;facing+=(mid[k]-w->v[0][k])*w->n[k];}
 for(int k=0;k<3;k++)axis[k]=facing<0?-w->n[k]:w->n[k];
 if(m1_wall_axis(q,w,axis))return 1;
 /* Closest points on each finite edge also cover its endpoint vertices.
  * They only propose axes: admission always uses the six projections above. */
 for(int j=0;j<3;j++){
  const float*a=w->v[j],*b=w->v[(j+1)%3];float edge[3],length=0,dot=0;
  for(int k=0;k<3;k++){edge[k]=b[k]-a[k];length+=edge[k]*edge[k];dot+=(mid[k]-a[k])*edge[k];}
  float t=length>0?dot/length:0;if(t<0)t=0;if(t>1)t=1;
  for(int k=0;k<3;k++)axis[k]=mid[k]-(a[k]+t*edge[k]);
  if(m1_wall_axis(q,w,axis))return 1;
 }
 return 0;
}
static int m1_sweep_query(const YamaSweepQuery*q,YamaSweepResult*r){
 *r=(YamaSweepResult){0};for(int k=0;k<4;k++)r->position[k]=q->current[k];
 if(!q->enabled)return 1;
 if(q->scene!=197)return 0;
 for(int side=0;side<2;side++){
  const float*p=side?q->current_center:q->previous_center;
  if(!(p[0]>=8&&p[0]<=20032&&p[2]>=8&&p[2]<=20032))return 0;
 }
 for(unsigned j=0;j<sizeof(m1_wall_planes)/sizeof(m1_wall_planes[0]);j++){
  const float*n=m1_wall_planes[j],*a=q->previous_center,*b=q->current_center;
  if(n[0]*a[0]+n[1]*a[2]-n[2]>q->radius+1.f&&n[0]*b[0]+n[1]*b[2]-n[2]>q->radius+1.f)continue;
  if(!m1_wall_separated(q,&m1_sweep_walls[j]))return yama_sweep_native_query(q,r);
 }
 return 1;
}
static int m1_recovery_world(Entry*s,YamaRecoveryPlayer*r,unsigned scene){
 YamaSweepQuery sweep;YamaSweepResult result;YamaGroundResult ground;
 if(!recovery_player_sweep_query(r,scene,0,&sweep)||!m1_sweep_query(&sweep,&result)||
    !recovery_player_sweep(s,r,&sweep,&result)||!m1_ground_query((uint8_t*)r->scratch,scene,&ground)||
    !recovery_player_ground(s,r,&ground))return 0;
 return 1;
}
