/* GU Lao Anti-dragon Bomb: item1732, native shell24/variant3.
 * Native input, inventory, fuse, effects and attack remain original. Only the
 * FU moving-back transform is added; Dala's variant4/grip API is not borrowed.
 */
typedef struct {
 unsigned actor,owner,generation,bone,active,updates,exploded,retired;
 float matrix[16];
} YamaBomb91;
static YamaBomb91 bomb91_states[16];
static unsigned bomb91_created,bomb91_unbound;
#include "yama_bomb98.c"
EXPORT unsigned m91_bomb_size(void){return sizeof(YamaBomb91);}
static unsigned bomb91_matrix(Instance*i,unsigned k,float*m){
 if(!back90_scope(i)||k>=13)return 0;
 B90_FN(void(*)(unsigned,unsigned,float*),0xc1660)(i->actor,pose_bone_ids[back90_bones[k]],m);
 for(unsigned q=0;q<16;q++)if(!finite(m[q]))return 0;
 return 1;
}
EXPORT void m91_bomb_bind(unsigned actor,unsigned pl){
 if(!actor)return;
 /* Native pools reuse actor addresses, including for ordinary barrel bombs. */
 for(unsigned k=0;k<16;k++)if(bomb91_states[k].actor==actor){bomb91_states[k].active=0;bomb98_skin[k].valid=0;}
 if(B90_AT(uint16_t,pl,0x2520)!=1732)return;
 /* 4A1B50 resolves the shell setup variant; the factory owns setup lifetime. */
 if(B90_FN(unsigned(*)(unsigned),0x4a1b50)(actor)!=3)return;
 YamaBack90Rider*r=&back90_rider;YamaBack90*b=back90_riding(pl);
 if(!r->bound||r->player!=pl||!b||!b->enabled){bomb91_unbound++;return;}
 unsigned slot=16;for(unsigned k=0;k<16;k++)
  if(bomb91_states[k].actor==actor){slot=k;break;}
 if(slot==16)for(unsigned k=0;k<16;k++)if(!bomb91_states[k].active){slot=k;break;}
 if(slot==16){bomb91_unbound++;return;}
 float m[16] __attribute__((aligned(16)));
 if(!bomb91_matrix(find(b->actor),r->surface,m)){bomb91_unbound++;return;}
 YamaBomb91*s=&bomb91_states[slot];zero(s,sizeof(*s));
 s->actor=actor;s->owner=b->actor;s->generation=b->generation;s->bone=r->surface;s->active=1;
 for(unsigned k=0;k<16;k++)s->matrix[k]=m[k];bomb91_created++;
 m98_bomb_project(find(b->actor),slot,actor);
}
EXPORT unsigned m91_bomb_before(unsigned actor){
 for(unsigned k=0;k<16;k++){
  YamaBomb91*s=&bomb91_states[k];if(!s->active||s->actor!=actor)continue;
  if(byte(actor+4)!=0){s->active=0;return 1;}
  if(!(B90_AT(float,actor,0x1c)>0))return 1;
  Instance*i=find(s->owner);float m[16] __attribute__((aligned(16))),p[3],out[3];
  if(!i||i->generation!=s->generation||!bomb91_matrix(i,s->bone,m)){
   s->active=0;s->retired++;
   ((void(*)(unsigned))(uintptr_t)read32(read32(actor)+0x40))(actor);return 0;
  }
  for(unsigned j=0;j<3;j++)p[j]=B90_AT(float,actor,0x40+4*j);
  if(!b98_carry(i,k,p,out)&&!m90_transport(s->matrix,m,p,out))return 1;
  for(unsigned j=0;j<3;j++){
   B90_AT(float,actor,0x40+4*j)=out[j];B90_AT(float,actor,0x1000+4*j)+=out[j]-p[j];
  }
  for(unsigned j=0;j<16;j++)s->matrix[j]=m[j];s->updates++;return 1;
 }return 1;
}
EXPORT void m91_bomb_after(unsigned actor){
 for(unsigned k=0;k<16;k++){
  YamaBomb91*s=&bomb91_states[k];if(s->active&&s->actor==actor&&byte(actor+4)==1){s->exploded++;s->active=0;return;}
 }
}
