/* FU08813024 /08814E18 /08812DB8. Add only the owned source request;
 * leave native GU shake records and hunter camera control untouched.
 * Source decrements before rendering: the request's first sample is29.
 */
typedef struct {
 uint32_t actor,generation,requests,remaining,draws;
 float origin[3],last_offset;
} YamaShake74;
static YamaShake74 shake74_states[CAPACITY];
EXPORT const YamaShake74*m74_shakes(void){return shake74_states;}
EXPORT unsigned m74_shake_size(void){return sizeof(YamaShake74);}
EXPORT float m74_shake_value(unsigned remaining,float distance){
 if(!remaining||remaining>=30||distance>=2000.f)return 0.f;
 float a=sn(1.5707963267948966f*((float)remaining/30.f))*12.f*(1.f-distance/2000.f);
 return remaining&2u?-a:a;
}
static void shake74_tick(Instance*i){
 YamaShake74*s=&shake74_states[i-runtime.instances];
 if(s->generation!=i->generation)*s=(YamaShake74){.actor=i->actor,.generation=i->generation};
 if(s->remaining)s->remaining--;
}
static void shake74_request(Instance*i){
 YamaShake74*s=&shake74_states[i-runtime.instances];
 if(s->generation!=i->generation)*s=(YamaShake74){.actor=i->actor,.generation=i->generation};
 s->requests++;s->remaining=29;
 for(unsigned k=0;k<3;k++)s->origin[k]=i->entry.xyz[k]-(k==0?10110.f:k==2?9809.f:0.f);
}
EXPORT void m74_camera_apply(uint32_t camera){
 uint32_t manager=read32(MAIN+0x2126f48),h=manager?read32(manager+0x58):0;
 if(!camera||!h||byte(h+0x1054)!=7)return;
 float*eye=(float*)(uintptr_t)(camera+0x40),*target=(float*)(uintptr_t)(camera+0x60);
 for(unsigned k=0;k<CAPACITY;k++){
  Instance*i=&runtime.instances[k];YamaShake74*s=&shake74_states[k];
  if(!s->remaining||s->generation!=i->generation||s->actor!=i->actor||i->reason||
    (i->status!=RUNNING&&i->status!=HANDOFF)||!i->body||
    (int32_t)read32(i->body+0x370)<=0||!owner_ok(&i->binding,i->actor,i->generation))continue;
  float dx=eye[0]-s->origin[0],dy=eye[1]-s->origin[1],dz=eye[2]-s->origin[2];
  s->last_offset=m74_shake_value(s->remaining,sq(dx*dx+dy*dy+dz*dz));
  eye[1]+=s->last_offset;target[1]+=s->last_offset;s->draws++;
 }
}
