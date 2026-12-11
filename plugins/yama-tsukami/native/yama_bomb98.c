/* Native Lao origin is the authored ground placement point (45F970).
 * Bomb-only rendered-skin projection. FU37 hunter quads remain untouched.
 * Scan once on placement; skin just three vertices for subsequent carry. */
#include "yama_bomb98_data.h"
typedef struct {unsigned char bone[4];float local[4][4];} Bomb98Vertex;
typedef struct {unsigned valid,triangle;float weights[3],last[3];} Bomb98Skin;
static Bomb98Skin bomb98_skin[16];
static const unsigned*b98_data(Instance*i){
 unsigned r=read32(i->actor+0xf04),p=r?read32(r+0x64):0;
 if(!p)return 0;
 const unsigned*h=(const unsigned*)(uintptr_t)(p+B98_OFFSET);
 if(h[0]!=0x38534d59||h[1]!=1||h[2]!=B98_VERTICES||h[3]!=B98_TRIANGLES||h[6]!=B98_BYTES)return 0;
 return h;
}
static void b98_vertex(unsigned actor,const Bomb98Vertex*v,const float*mat,float*out){
 float live[16] __attribute__((aligned(16)));
 out[0]=out[1]=out[2]=0;
 for(unsigned k=0;k<4;k++){
  const float*p=v->local[k];if(p[3]==0)continue;
  const float*m=mat?mat+16*v->bone[k]:live;
  if(!mat)B90_FN(void(*)(unsigned,unsigned,float*),0xc1660)(actor,pose_bone_ids[v->bone[k]],live);
  for(unsigned q=0;q<3;q++)out[q]+=m[q]*p[0]+m[4+q]*p[1]+m[8+q]*p[2]+m[12+q]*p[3];
 }
}
static unsigned b98_point(Instance*i,Bomb98Skin*s,float*out){
 const unsigned*h=b98_data(i);if(!h||!s->valid)return 0;
 const Bomb98Vertex*v=(const Bomb98Vertex*)(h+8);
 const uint16_t*t=(const uint16_t*)((const unsigned char*)h+h[5])+s->triangle*3;
 out[0]=out[1]=out[2]=0;
 for(unsigned k=0;k<3;k++){
  float p[3];b98_vertex(i->actor,v+t[k],0,p);
  for(unsigned q=0;q<3;q++)out[q]+=p[q]*s->weights[k];
 }
 return finite(out[0])&&finite(out[1])&&finite(out[2]);
}
EXPORT unsigned m98_bomb_project(Instance*i,unsigned slot,unsigned actor){
 Bomb98Skin*s=bomb98_skin+slot;zero(s,sizeof(*s));
 const unsigned*h=b98_data(i);if(!h)return 0;
 float mats[48*16] __attribute__((aligned(16)));
 for(unsigned k=0;k<48;k++)B90_FN(void(*)(unsigned,unsigned,float*),0xc1660)(i->actor,pose_bone_ids[k],mats+k*16);
 const Bomb98Vertex*v=(const Bomb98Vertex*)(h+8);
 const uint16_t*t=(const uint16_t*)((const unsigned char*)h+h[5]);
 float x=B90_AT(float,actor,0x40),y=B90_AT(float,actor,0x44),z=B90_AT(float,actor,0x48),best=1.e30f;
 for(unsigned k=0;k<B98_TRIANGLES;k++){
  float p[3][3];for(unsigned q=0;q<3;q++)b98_vertex(i->actor,v+t[k*3+q],mats,p[q]);
  float ax=p[1][0]-p[0][0],az=p[1][2]-p[0][2],bx=p[2][0]-p[0][0],bz=p[2][2]-p[0][2];
  float det=ax*bz-az*bx;if(det>-.0001f&&det<.0001f)continue;
  float u=((x-p[0][0])*bz-(z-p[0][2])*bx)/det;
  float w=(ax*(z-p[0][2])-az*(x-p[0][0]))/det;
  if(u<0||w<0||u+w>1)continue;
  float py=p[0][1]+u*(p[1][1]-p[0][1])+w*(p[2][1]-p[0][1]);
  float d=py-y;d=d<0?-d:d;
  if(d<best){best=d;s->valid=1;s->triangle=k;s->weights[0]=1-u-w;s->weights[1]=u;s->weights[2]=w;}
 }
 float point[3];if(!b98_point(i,s,point)){s->valid=0;return 0;}
 for(unsigned q=0;q<3;q++){
  float old=B90_AT(float,actor,0x40+q*4);s->last[q]=point[q];
  B90_AT(float,actor,0x40+q*4)=point[q];B90_AT(float,actor,0x1000+q*4)+=point[q]-old;
 }
 return 1;
}
static unsigned b98_carry(Instance*i,unsigned slot,const float*p,float*out){
 Bomb98Skin*s=bomb98_skin+slot;float point[3];if(!b98_point(i,s,point))return 0;
 for(unsigned q=0;q<3;q++){out[q]=p[q]+point[q]-s->last[q];s->last[q]=point[q];}
 return 1;
}
