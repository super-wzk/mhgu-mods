/* Presentation between the last two completed FU ticks. Never predict AI,
 * sample future events or write source clocks/banks/world/entity coordinates.
 * Native attached hit/hurt shapes follow the submitted skeleton as before;
 * their enable windows, IDs, radii and damage remain source-owned.
 * One FU tick of skeletal latency is the cost of interpolation, not slow motion.
 */
typedef struct {
 uint32_t actor,generation,ready,captures,submissions;
 float alpha;
 Bone previous[48];
} YamaPose82;
static YamaPose82 pose82_states[CAPACITY];
EXPORT const YamaPose82*m82_poses(void){return pose82_states;}
EXPORT unsigned m82_pose_size(void){return sizeof(YamaPose82);}
static YamaPose82*pose82_for(Instance*i){return &pose82_states[i-runtime.instances];}
#include "yama_root83.c"
static void pose82_reset(Instance*i){
 YamaPose82*p=pose82_for(i);
 *p=(YamaPose82){.actor=i->actor,.generation=i->generation};
 root83_reset(i);
}
static void pose82_capture(Instance*i){
 YamaPose82*p=pose82_for(i);
 for(unsigned j=0;j<48;j++)copy_bone(&p->previous[j],&i->pose.banks[0][j]);
 p->ready=1;p->captures++;
 root83_capture(i);
}
static void pose82_local(const Bone*a,const Bone*b,float t,Bone*out){
 if(t<=0.f){copy_bone(out,a);return;}
 if(t>=1.f){copy_bone(out,b);return;}
 float qa[4],qb[4],q[4],dot=0.f,n=0.f;
 quaternion(a->q,qa);quaternion(b->q,qb);
 for(unsigned k=0;k<4;k++)dot+=qa[k]*qb[k];
 /* Shortest-arc normalized quaternion blend avoids matrix shrink/shear. */
 for(unsigned k=0;k<4;k++){
  q[k]=qa[k]*(1.f-t)+(dot<0.f?-qb[k]:qb[k])*t;n+=q[k]*q[k];
 }
 n=sq(n);for(unsigned k=0;k<4;k++)q[k]/=n;
 float x=q[0],y=q[1],z=q[2],w=q[3];
 out->q[0]=1.f-2.f*(y*y+z*z);out->q[1]=2.f*(x*y-z*w);out->q[2]=2.f*(x*z+y*w);
 out->q[3]=2.f*(x*y+z*w);out->q[4]=1.f-2.f*(x*x+z*z);out->q[5]=2.f*(y*z-x*w);
 out->q[6]=2.f*(x*z-y*w);out->q[7]=2.f*(y*z+x*w);out->q[8]=1.f-2.f*(x*x+y*y);
 for(unsigned k=0;k<3;k++){
  out->p[k]=a->p[k]*(1.f-t)+b->p[k]*t;
  out->scale[k]=a->scale[k]*(1.f-t)+b->scale[k]*t;
 }
}
static int pose82_submit(Instance*i){
 YamaPose82*p=pose82_for(i);
 if(!p->ready)pose82_capture(i);
 /* Source credit, not wall time: pause/hitch cannot invent animation time. */
 float t=i->tick_credit;if(t<0.f)t=0.f;if(t>1.f)t=1.f;
 Bone local[48],world[48];
 for(unsigned j=0;j<48;j++)pose82_local(&p->previous[j],&i->pose.banks[0][j],t,&local[j]);
 pose_compose_bones(local,world);
 root83_apply(i,world,t);
 if(!binding_write_world(&i->binding,world,i->actor,i->generation))return 0;
 p->alpha=t;p->submissions++;return 1;
}
