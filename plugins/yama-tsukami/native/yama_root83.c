/* Root presentation in the submitted skeleton, never in FU or GU physics.
 * The native root remains at authoritative position/yaw. Bake its inverse
 * compensation into the model pose so root motion and bones share one phase.
 * Tower's actor root has uniform scale; preserve the native scale explicitly.
 */
typedef struct {
 uint32_t actor,generation,ready,captures,previous_yaw;
 float previous_xyz[3],render_yaw,render_xyz[3];
 uint32_t submissions;
} YamaRoot83;
static YamaRoot83 root83_states[CAPACITY];
EXPORT const YamaRoot83*m83_roots(void){return root83_states;}
EXPORT unsigned m83_root_size(void){return sizeof(YamaRoot83);}
static YamaRoot83*root83_for(Instance*i){return &root83_states[i-runtime.instances];}
static void root83_reset(Instance*i){
 *root83_for(i)=(YamaRoot83){.actor=i->actor,.generation=i->generation};
}
static void root83_capture(Instance*i){
 YamaRoot83*r=root83_for(i);r->previous_yaw=i->entry.yaw&65535u;
 for(unsigned k=0;k<3;k++)r->previous_xyz[k]=i->entry.xyz[k];
 r->ready=1;r->captures++;
}
static void root83_apply(Instance*i,Bone*world,float alpha){
 YamaRoot83*r=root83_for(i);Entry*s=&i->entry;
 unsigned current=s->yaw&65535u;
 int difference=(int)((current-r->previous_yaw+32768u)&65535u)-32768;
 float delta=-(float)difference*(1.f-alpha);
 r->render_yaw=(float)current+delta;
 float radians=delta*0.00009587380255199969f,ss=sn(radians),cc=cs(radians);
 float a=current*0.00009587380255199969f,as=sn(a),ac=cs(a),offset[3],d[3];
 for(unsigned k=0;k<3;k++){
  r->render_xyz[k]=r->previous_xyz[k]*(1.f-alpha)+s->xyz[k]*alpha;
  d[k]=r->render_xyz[k]-s->xyz[k];
 }
 offset[0]=ac*d[0]-as*d[2];offset[1]=d[1];offset[2]=as*d[0]+ac*d[2];
 for(unsigned k=0;k<3;k++){
  float scale=*(float*)(uintptr_t)(i->actor+0x60+4*k);
  offset[k]/=scale;
 }
 /* GU's exported rig is flat UNDER bone0, not 48 independent roots.
  * Apply the presentation transform at that common parent once. Applying
  * it to the child tracks as well doubles translation and yaw after native
  * FK, producing alternating short/long steps despite updated local bones. */
 {
  Bone*b=&world[0];
  for(unsigned k=0;k<3;k++){
   float x=b->q[k],z=b->q[6+k];
   b->q[k]=cc*x+ss*z;b->q[6+k]=-ss*x+cc*z;
  }
  float x=b->p[0],z=b->p[2];
  b->p[0]=cc*x+ss*z+offset[0];b->p[1]+=offset[1];b->p[2]=-ss*x+cc*z+offset[2];
 }
 r->submissions++;
}
