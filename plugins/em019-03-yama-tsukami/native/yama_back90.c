/* FU58 back:37 source quads on13 bones, clips1012/1014/1066 only.
 * Native GU owns initial landing. FU cached-bone carry is the sole subsequent
 * platform delta; queued matrices always use discontinuous flag1. Adapted from
 * fortress/back_surface + back_fu_carry, with Yama-specific source geometry.
 * Single local rider; no FU hunter-state or multiplayer equivalence claim.
 */
#include "yama_back90_data.h"
#include "yama_back90_contact.c"
#define B90_AT(t,p,o) (*(t volatile *)(uintptr_t)((uint32_t)(p)+(o)))
#define B90_FN(t,o) ((t)(MAIN+(o)))
typedef struct {uint32_t resource,entry;int handle;uint32_t updates;} Back90Surface;
typedef struct {
 uint32_t actor,generation,manager,enabled,clip,updates,fault,registrations,releases;
 uint32_t point,point_manager;int point_handle;uint32_t remaining,consumed;
 Back90Surface surfaces[13];
} YamaBack90;
typedef struct {
 uint32_t player,owner,generation,bound,surface,selected,selected_surface;
 uint32_t acquired,transported,released,reason;
 float matrix[16];unsigned char primary[48];
} YamaBack90Rider;
static YamaBack90 back90_states[CAPACITY];
static YamaBack90Rider back90_rider;
EXPORT const YamaBack90*m90_backs(void){return back90_states;}
EXPORT unsigned m90_back_size(void){return sizeof(YamaBack90);}
EXPORT const YamaBack90Rider*m90_rider(void){return &back90_rider;}
static YamaBack90*back90_for(Instance*i){return &back90_states[i-runtime.instances];}
static void back90_unbind(unsigned why){
 if(back90_rider.bound)back90_rider.released++;
 back90_rider.bound=back90_rider.selected=0;back90_rider.reason=why;
}
static unsigned back90_entry(YamaBack90*b,unsigned k){
 Back90Surface*s=&b->surfaces[k];uint32_t m=read32(MAIN+0x21270e0);
 if(!m||m!=b->manager||s->handle<0||(unsigned)s->handle>=read32(m+0xbc))return 0;
 uint32_t t=read32(m+0xc8),e=t?read32(t+4u*(unsigned)s->handle):0;
 return e&&e==s->entry&&read32(e+0x54)==s->resource&&read32(e+0x1c)==b->actor?e:0;
}
static unsigned back90_point(YamaBack90*b){
 uint32_t m=read32(MAIN+0x1889ec0);
 if(!b->point||b->point_handle<0||!m||m!=b->point_manager||!read32(m+0x24))return 0;
 uint32_t p=B90_FN(uint32_t(*)(uint32_t,int),0x31b16c)(m,b->point_handle);
 return p==b->point&&read32(p+0x38)==(uint32_t)(uintptr_t)back90_loot?p:0;
}
static void back90_point_close(YamaBack90*b){
 uint32_t p=back90_point(b);
 if(p){unsigned left=B90_AT(uint16_t,p,0x4e);if(left<b->remaining){b->consumed+=b->remaining-left;b->remaining=left;}
  B90_FN(void(*)(uint32_t,uint32_t),0x31aaf4)(b->point_manager,p);
 }else if(b->point){b->consumed+=b->remaining;b->remaining=0;}
 b->point=b->point_manager=0;b->point_handle=-1;
}
static void back90_close(YamaBack90*b){
 if(back90_rider.owner==b->actor)back90_unbind(1);
 back90_point_close(b);
 for(unsigned k=0;k<13;k++)if(back90_entry(b,k))
  B90_FN(void(*)(uint32_t,unsigned,int),0xc47dec)(b->manager,0,b->surfaces[k].handle);
 b->enabled=0;
}
static void back90_detach(Instance*i){
 YamaBack90*b=back90_for(i);if(b->actor!=i->actor||b->generation!=i->generation)return;
 back90_close(b);
 for(unsigned k=0;k<13;k++){
  Back90Surface*s=&b->surfaces[k];
  if(back90_entry(b,k)){B90_FN(void(*)(uint32_t,int),0xc482a0)(b->manager,s->handle);b->releases++;}
  if(s->resource)B90_FN(void(*)(uint32_t),0x887660)(s->resource);
  s->resource=s->entry=0;s->handle=-1;
 }
 b->manager=0;
}
static int back90_scope(Instance*i){
 return i&&(i->status==RUNNING||i->status==HANDOFF)&&!i->reason&&i->body&&
  byte(i->actor+0x1053)==YAMA_TOWER_CARRIER&&byte(i->actor+0x1054)==7&&
  byte(i->actor+0xb5f4)==19&&byte(i->actor+0xb5f5)==3&&!byte(i->actor+0xb5f7)&&
  read32(i->actor+0x1428)==i->body&&(int32_t)read32(i->body+0x370)>0&&
  B90_AT(uint16_t,i->actor,0x73e0)!=11&&owner_ok(&i->binding,i->actor,i->generation);
}
EXPORT unsigned m90_walk_clip(unsigned clip){return clip==12||clip==14||clip==66;}
static int back90_load(YamaBack90*b,Instance*i){
 uint32_t m=read32(MAIN+0x21270e0),rm=read32(MAIN+0x2126a64);
 if(!m||!rm)return 0;
 if(b->manager&&b->manager!=m){back90_detach(i);return 0;}
 b->manager=m;uint32_t findres=read32(read32(rm)+0x38);
 for(unsigned k=0;k<13;k++){
  Back90Surface*s=&b->surfaces[k];
  if(!s->resource)s->resource=((uint32_t(*)(uint32_t,uint32_t,unsigned,unsigned))(uintptr_t)findres)(rm,findres,back90_hashes[k],0x51fc779f);
  if(!s->resource){b->fault=1;return 0;}
  if(s->handle<0){
   int h=B90_FN(int(*)(uint32_t,uint32_t,unsigned,unsigned,unsigned,unsigned),0xc47f68)(m,s->resource,1,7,1,0);
   if(h<0){b->fault=2;return 0;}
   s->handle=h;B90_FN(void(*)(uint32_t,uint32_t,int),0xc47dc8)(m,b->actor,h);
   uint32_t t=read32(m+0xc8);s->entry=t?read32(t+4*(unsigned)h):0;b->registrations++;
   B90_FN(void(*)(uint32_t,unsigned,int),0xc47dec)(m,0,h);
  }
  if(!back90_entry(b,k)){b->fault=3;return 0;}
 }
 return 1;
}
static void back90_point_update(YamaBack90*b,const float*matrix){
 unsigned p=back90_point(b);
 if(b->point&&!p){b->consumed+=b->remaining;b->remaining=0;b->point=0;}
 if(p){unsigned left=B90_AT(uint16_t,p,0x4e);if(left<b->remaining){b->consumed+=b->remaining-left;b->remaining=left;}}
 if(!b->remaining){back90_point_close(b);return;}
 uint32_t pm=read32(MAIN+0x1889ec0);if(!pm||!read32(pm+0x24))return;
 unsigned created=0;
 if(!p){
  p=B90_FN(uint32_t(*)(uint32_t,unsigned),0x31b6e0)(pm,0);if(!p)return;
  B90_FN(void(*)(uint32_t,unsigned),0x3191a0)(p,7);
  b->point=p;b->point_manager=pm;b->point_handle=B90_AT(int16_t,p,0x4c);
  B90_AT(float,p,0x44)=800.f;B90_AT(float,p,0x48)=300.f;
  B90_AT(uint32_t,p,0x64)=1;B90_AT(uint8_t,p,0x56)|=1;
  B90_AT(uint16_t,p,0x4e)=B90_AT(uint16_t,p,0x50)=(uint16_t)b->remaining;
  B90_FN(void(*)(uint32_t,const void*,unsigned),0x319358)(p,back90_loot,0);
  B90_AT(float,p,0x40)=0.f;created=1;
 }
 /* FU local bone2+(0,400,0), query [y-200,y+100). GU symmetric
  * height300 is centred50 below this anchor, never below the model. */
 for(unsigned k=0;k<3;k++)B90_AT(float,p,4+4*k)=matrix[12+k]+400.f*matrix[4+k]-(k==1?50.f:0.f);
 if(created)B90_FN(void(*)(uint32_t,uint32_t,unsigned),0x31abac)(pm,p,0);
}
/* Registered instances also need the post-bones detach path after losing ownership. */
EXPORT unsigned m90_back_bones_owned(uint32_t actor){
 return find(actor)!=0;
}
EXPORT void m90_back_after_bones(uint32_t actor){
 Instance*i=find(actor);if(!i)return;YamaBack90*b=back90_for(i);
 if(!back90_scope(i)){back90_detach(i);return;}
 if(b->actor!=actor||b->generation!=i->generation){
  zero(b,sizeof(*b));b->actor=actor;b->generation=i->generation;b->remaining=4;b->point_handle=-1;
  for(unsigned k=0;k<13;k++)b->surfaces[k].handle=-1;
 }
 unsigned slot=i->entry.ch[0].slot;
 b->clip=slot<M1_POSE_SLOT_COUNT?recovery_slots[slot]:0xffffffffu;
 if(!m90_walk_clip(b->clip)){if(b->enabled||b->point)back90_close(b);return;}
 if(!back90_load(b,i)){back90_close(b);return;}
 float m[16] __attribute__((aligned(16))),anchor[16];
 for(unsigned k=0;k<13;k++){
  unsigned bone=back90_bones[k],id=pose_bone_ids[bone];
  if(byte(read32(actor+0x498)+id)!=bone){b->fault=4;back90_close(b);return;}
  B90_FN(void(*)(uint32_t,unsigned,float*),0xc1660)(actor,id,m);
  for(unsigned q=0;q<16;q++)if(!finite(m[q])){b->fault=5;back90_close(b);return;}
  B90_FN(void(*)(uint32_t,unsigned,int),0xc47dec)(b->manager,1,b->surfaces[k].handle);
  if(B90_FN(int(*)(uint32_t,int,const float*,unsigned),0xc473c0)(b->manager,b->surfaces[k].handle,m,1)!=1){b->fault=6;back90_close(b);return;}
  b->surfaces[k].updates++;if(k==0)for(unsigned q=0;q<16;q++)anchor[q]=m[q];
 }
 b->enabled=1;b->fault=0;b->updates++;back90_point_update(b,anchor);
}
/* General affine inverse (source cached-old-bone -> current bone). */
EXPORT int m90_transport(const float*old,const float*now,const float*p,float*out){
 float a=old[0],b=old[1],c=old[2],d=old[4],e=old[5],f=old[6],g=old[8],h=old[9],i=old[10];
 float det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
 if(!finite(det)||det==0)return 0;
 float x=p[0]-old[12],y=p[1]-old[13],z=p[2]-old[14];
 float l[3]={(x*(e*i-f*h)+y*(f*g-d*i)+z*(d*h-e*g))/det,
 (x*(c*h-b*i)+y*(a*i-c*g)+z*(b*g-a*h))/det,
 (x*(b*f-c*e)+y*(c*d-a*f)+z*(a*e-b*d))/det};
 for(unsigned j=0;j<3;j++){out[j]=l[0]*now[j]+l[1]*now[4+j]+l[2]*now[8+j]+now[12+j];if(!finite(out[j]))return 0;}
 return 1;
}
static YamaBack90*back90_riding(unsigned pl){
 Instance*i=find(back90_rider.owner);if(!back90_scope(i))return 0;
 YamaBack90*b=back90_for(i);
 return b->enabled&&b->generation==back90_rider.generation&&byte(pl+0x1054)==7&&
  byte(pl+0x2505)==0&&B90_AT(uint16_t,pl,0x2506)==1?b:0;
}
static int back90_contact(YamaBack90*b,const void*hit){
 unsigned h=B90_AT(unsigned,hit,8),part=B90_AT(unsigned,hit,12),desc=B90_AT(unsigned,hit,0x34);
 for(unsigned k=0;k<13;k++){
  Back90Surface*s=&b->surfaces[k];unsigned e=back90_entry(b,k);
  if(!e||!byte(e+5)||h!=(unsigned)s->handle||part>=read32(e+0x5c)||!desc)continue;
  unsigned parts=read32(e+0x58),descriptors=read32(s->resource+0xcc);
  if(parts&&descriptors&&byte(parts+part*0x40+12)&&!byte(parts+part*0x40+0x1f)&&desc==descriptors+part*0x50)return (int)k;
 }return -1;
}
static int back90_support(YamaBack90*b,unsigned pl,float*y){
 unsigned char filter[208] __attribute__((aligned(16))),hit[208] __attribute__((aligned(16)));
 float low[4],high[4],up[4]={0,1,0,0};
 B90_FN(void(*)(void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned),0xc178c0)(filter,0x7fffffffu,0x3fffffffu,0,0,0,10,0,1,1,0,1);
 B90_FN(void(*)(void*,unsigned,unsigned,unsigned,unsigned),0xc17aa0)(filter,1,2,1u<<7,1);
 filter[0xc9]=0;B90_FN(void(*)(void*),0xc1c3b8)(hit);
 for(unsigned j=0;j<3;j++)low[j]=high[j]=B90_AT(float,pl,0x40+4*j);
 low[1]-=30;high[1]+=30;low[3]=high[3]=0;
 if(!B90_FN(unsigned(*)(unsigned,const float*,const float*,const float*,void*,void*),0xc31ca8)(b->manager,low,high,up,hit,filter))return -1;
 int k=back90_contact(b,hit);if(k>=0)*y=B90_AT(float,hit,0x74);return k;
}
static int back90_source_support(YamaBack90*b,unsigned pl,float*y,float*normal){
 static const unsigned triids[2][3]={{0,1,2},{1,2,3}};
 float p[3],world[4][3],tri[3][3],out[3];for(unsigned j=0;j<3;j++)p[j]=B90_AT(float,pl,0x40+4*j);
 for(unsigned q=0;q<37;q++){
  const Back90Quad*s=&back90_quads[q];unsigned e=back90_entry(b,s->bone);
  const float*m=e?(const float*)(uintptr_t)read32(e+0x38):0;if(!m)continue;
  for(unsigned k=0;k<4;k++)for(unsigned j=0;j<3;j++)world[k][j]=s->vertices[k][0]*m[j]+s->vertices[k][1]*m[4+j]+s->vertices[k][2]*m[8+j]+m[12+j];
  for(unsigned k=0;k<2;k++){
   for(unsigned a=0;a<3;a++)for(unsigned j=0;j<3;j++)tri[a][j]=world[triids[k][a]][j];
   if(!shen_back_fu_triangle(tri,p,-30,30,out))continue;
   float a[3],v[3];for(unsigned j=0;j<3;j++){a[j]=tri[1][j]-tri[0][j];v[j]=tri[2][j]-tri[0][j];}
   normal[0]=a[1]*v[2]-a[2]*v[1];normal[1]=a[2]*v[0]-a[0]*v[2];normal[2]=a[0]*v[1]-a[1]*v[0];
   float length=__builtin_sqrtf(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);if(!(length>0))continue;
   if(normal[1]<0)length=-length;for(unsigned j=0;j<3;j++)normal[j]/=length;
   *y=out[1];return (int)s->bone;
  }
 }return -1;
}
EXPORT void m90_ride_before(unsigned pl){
 YamaBack90Rider*r=&back90_rider;if(!r->bound||r->player!=pl)return;r->selected=0;
 YamaBack90*b=back90_riding(pl);if(!b||r->surface>=13){back90_unbind(2);return;}
 if(!(B90_AT(float,pl,0x1c)>0))return;
 unsigned e=back90_entry(b,r->surface);const float*m=e?(const float*)(uintptr_t)read32(e+0x38):0;
 if(!m){back90_unbind(3);return;}
 float p[3],out[3];for(unsigned j=0;j<3;j++)p[j]=B90_AT(float,pl,0x40+4*j);
 if(!m90_transport(r->matrix,m,p,out)){back90_unbind(4);return;}
 for(unsigned j=0;j<3;j++){B90_AT(float,pl,0x40+4*j)=out[j];B90_AT(float,pl,0x1000+4*j)+=out[j]-p[j];}
 for(unsigned j=0;j<16;j++)r->matrix[j]=m[j];
 B90_AT(uint8_t,pl,0x2ed0)=0;r->transported++;
}
static YamaBack90*back90_ground_owner(unsigned pl){
 YamaBack90Rider*r=&back90_rider;
 if(!pl||!r->bound||r->player!=pl)return 0;
 YamaBack90*b=back90_riding(pl);
 return b&&B90_AT(float,pl,0x1c)>0?b:0;
}
EXPORT unsigned m90_ground_owned(unsigned pl){
 return back90_ground_owner(pl)!=0;
}
EXPORT int m90_source_ground(unsigned pl,float*y,void*hit,void*attr,int native_hit){
 YamaBack90*b=back90_ground_owner(pl);if(!b)return native_hit;
 YamaBack90Rider*r=&back90_rider;
 float sy,normal[3];int k=back90_source_support(b,pl,&sy,normal);
 if(k<0||(native_hit&&*y>sy+.02f))return native_hit;
 if(attr&&(!native_hit||__builtin_fabsf(*y-sy)>.02f)){
  B90_AT(uint8_t,attr,4)=native_hit!=0;
  if(native_hit){for(unsigned j=0;j<28;j++)B90_AT(uint8_t,attr,16+j)=B90_AT(uint8_t,hit,j);
   for(unsigned j=0;j<3;j++)B90_AT(float,attr,48+4*j)=B90_AT(float,hit,32+4*j);
   B90_AT(unsigned,attr,60)=0;B90_AT(float,attr,64)=*y;}
 }
 for(unsigned j=0;j<48;j++)B90_AT(uint8_t,hit,j)=r->primary[j];
 for(unsigned j=0;j<3;j++)B90_AT(float,hit,32+4*j)=normal[j];
 *y=sy;r->selected=1;r->selected_surface=(unsigned)k;return 1;
}
EXPORT void m90_ride_after(unsigned pl){
 YamaBack90Rider*r=&back90_rider;if(r->bound&&r->player!=pl)return;
 if(byte(pl+0x1054)!=7||byte(pl+0x2505)!=0||B90_AT(uint16_t,pl,0x2506)!=1){if(r->bound)back90_unbind(2);return;}
 if(!(B90_AT(float,pl,0x1c)>0))return;
 for(unsigned j=0;j<CAPACITY;j++){
  YamaBack90*b=&back90_states[j];if(!b->enabled||!back90_scope(find(b->actor)))continue;
  float y=0;int k=back90_support(b,pl,&y);
  if(k<0&&r->bound&&r->owner==b->actor&&r->selected){float normal[3];k=back90_source_support(b,pl,&y,normal);}
  if(k<0||__builtin_fabsf(y-B90_AT(float,pl,0x10f0))>.02f||__builtin_fabsf(y-B90_AT(float,pl,0x44))>.02f)continue;
  unsigned e=back90_entry(b,(unsigned)k);const float*m=e?(const float*)(uintptr_t)read32(e+0x38):0;if(!m)continue;
  if(!r->bound)r->acquired++;
  r->bound=1;r->player=pl;r->owner=b->actor;r->generation=b->generation;r->surface=(unsigned)k;r->reason=0;
  for(unsigned z=0;z<16;z++)r->matrix[z]=m[z];
  for(unsigned z=0;z<48;z++)r->primary[z]=byte(pl+0x1060+z);
  return;
 }
 if(r->bound)back90_unbind(5);
}
EXPORT int m90_ground_collect(unsigned sc,void*pl,const float*pos,const float*prev,unsigned area,float*y,void*hit,void*attr,unsigned a8,unsigned a9){
 int r=B90_FN(int(*)(unsigned,void*,const float*,const float*,unsigned,float*,void*,void*,unsigned,unsigned),0x18192c)(sc,pl,pos,prev,area,y,hit,attr,a8,a9);
 return pl&&y&&hit?m90_source_ground((unsigned)(uintptr_t)pl,y,hit,attr,r):r;
}
