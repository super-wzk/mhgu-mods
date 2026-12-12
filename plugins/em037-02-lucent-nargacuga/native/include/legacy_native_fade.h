/* Scoped adaptation only. Native handlers, reactions, parts and attacks run
 * exactly once. Source scalar update precedes native display, material overlay
 * follows native material animation. No per-frame allocation or log flush. */
#include "legacy_source_fade.h"
#define MF_MAX_MATERIALS 64
typedef struct MFMaterial {
 uint32_t object,flags;float alpha,applied;unsigned dirty;
} MFMaterial;
typedef struct {
 uint32_t owner,record,updates,events,phase,failed,camera_denied,camera_samples,camera_last;
 SourceFade state;
 float model_alpha,model_applied;unsigned model_dirty,materials_dirty;
 MFMaterial materials[MF_MAX_MATERIALS];
 unsigned first_started,first_samples;
 uint64_t cost,peak,restore_cost;unsigned samples;
} FadeState;
static FadeState fades[LC_MONSTER_SLOTS];
static void mf_log(FadeState *mf, const char*why,uint32_t caller){
 if(!m_log||m_checked.failed||mf->events++>=256)return;
 ll_printf(&m_checked,"{\"event\":\"fade\",\"reason\":\"%s\",\"update\":%u,\"caller\":%u,\"cat\":%u,\"action\":%u,\"alpha\":%.9g,\"remaining\":%.9g,\"active\":%u,\"materials\":%u}\n",
  why,mf->updates,caller,m_byte(mf->owner+0x73e0),m_byte(mf->owner+0x73e1),mf->state.alpha,mf->state.remaining,mf->state.active,m_word(mf->owner+0xfc));
}
static FadeState *mf_find(uint32_t self) {
 for (unsigned i = 0; i < LC_MONSTER_SLOTS; ++i)
  if (fades[i].owner == self) return &fades[i];
 return NULL;
}
static FadeState *mf_bind(uint32_t self) {
 if (!m_scope(self)) return NULL;
 uint32_t record = m_word(self + 0x1428);
 if (!record) return NULL;
 FadeState *mf = mf_find(self);
 if (mf) return mf->record == record ? mf : NULL;
 for (unsigned i = 0; i < LC_MONSTER_SLOTS; ++i) {
  mf = &fades[i];
  if (!mf->owner) {
   mf->owner = self;
   mf->record = record;
   mf->state.alpha = 1.f;
   mf->phase = 3;
   mf->camera_last = UINT32_MAX;
   return mf;
  }
 }
 return NULL;
}
static void mf_sync(FadeState *mf){
 uint8_t active=(uint8_t)mf->state.active;
 fx_cpu_write(NULL,mf->owner+0xcbf1,&active,1);
 fx_cpu_write(NULL,mf->owner+0xcbf4,&mf->state.remaining,4);
}
static int mf_color(uint32_t mat,float color[4],int write){
 uint32_t vt=m_word(mat),pc=m_word(vt+(write?0x24:0x28)),out=0;
 uint32_t tmp=m_scratch+0x300,args[2]={write?mat:tmp,write?tmp:mat};
 if(write&&!fx_cpu_write(NULL,tmp,color,16))return 0;
 /* Unlike spike calls, an optional display failure does not quarantine spikes. */
 if(!fx_cpu_call(&m_cpu,pc,args,2,&out))return 0;
 return write||fx_cpu_read(NULL,tmp,color,16);
}
/* Source025B184C writes uModel+154 in addition to material alpha.
 * GU uModel+158 reaches895DDC ->886BB4 -> CBROPTest.fGlobalTransparency.
 * Keep the native material blend/depth states. Material-only alpha with an
 * imposed BSBlendAlpha omitted this independent model shader input in LB041. */
static void mf_restore(FadeState *mf, uint32_t self){
 if(mf->owner!=self)return;
 if(mf->model_dirty){
  if(m_float(self+0x158)==mf->model_applied)
   fx_cpu_write(NULL,self+0x158,&mf->model_alpha,4);
  mf->model_dirty=0;
 }
 if(!mf->materials_dirty)return;
 mf->materials_dirty=0;
 uint32_t count=m_word(self+0xfc),array=m_word(self+0xf8);
 for(unsigned i=0;i<MF_MAX_MATERIALS;i++){
  MFMaterial*p=mf->materials+i;if(!p->dirty)continue;
  /* Material replacement is native-owned. Never follow a retired pointer. */
  if(i>=count||!array||m_word(array+4*i)!=p->object){memset(p,0,sizeof *p);continue;}
  float color[4];
  if(!mf_color(p->object,color,0)){mf->materials_dirty=1;continue;}
  /* Preserve a newer host alpha if a native operation replaced ours. */
  if(color[3]==p->applied){
   color[3]=p->alpha;
   if(!mf_color(p->object,color,1)){mf->materials_dirty=1;continue;}
  }
  uint32_t flags=m_word(p->object+0x14);
  m_put(p->object+0x14,(flags&~SF_MATERIAL_MASK)|(p->flags&SF_MATERIAL_MASK));
  p->dirty=0;
 }
}
static void mf_apply(FadeState *mf, uint32_t self){
 if(mf->owner!=self||mf->failed||mf->state.alpha>=1)return;
 mf->model_alpha=m_float(self+0x158);
 if(!isfinite(mf->model_alpha))goto fail;
 /* Preserve native disappearance (e.g. lifecycle) while overlaying source
  * transparency. Original enemy025B17F4 supplies the same source scalar. */
 mf->model_applied=fminf(mf->model_alpha,mf->state.alpha);mf->model_dirty=1;
 if(!fx_cpu_write(NULL,self+0x158,&mf->model_applied,4))goto fail;
 uint32_t count=m_word(self+0xfc),array=m_word(self+0xf8);
 if(!array||!count)return; /* Model not loaded yet. */
 if(count>MF_MAX_MATERIALS){mf->failed=1;mf_log(mf, "material_count_unsupported",0);return;}
 for(unsigned i=0;i<count;i++){
  uint32_t mat=m_word(array+4*i);if(!mat)continue;
  MFMaterial*p=mf->materials+i;float color[4];
  if(p->dirty||!mf_color(mat,color,0)||!isfinite(color[3]))goto fail;
  if(p->object!=mat)memset(p,0,sizeof *p);
  p->object=mat;p->alpha=color[3];p->flags=m_word(mat+0x14);
  color[3]=fminf(color[3],mf->state.alpha);p->applied=color[3];p->dirty=1;
  mf->materials_dirty=1;
  if(!mf_color(mat,color,1)||!m_put(mat+0x14,sf_material_flags(p->flags,mf->state.alpha)))goto fail;
 }
 /* Three first-fade snapshots reuse values already read above. No new guest
  * calls, flush, allocation, or steady-state per-frame trace. A smooth scalar
  * alone does not exclude first-use render/pipeline artifacts. */
 if(mf->first_started&&mf->first_samples<3&&
    (mf->first_samples==0||(mf->first_samples==1&&mf->state.alpha<=.5f)||mf->state.alpha==0)){
  if(m_log&&!m_checked.failed){
   MFMaterial*p=mf->materials;
   ll_printf(&m_checked,"{\"event\":\"first_fade_render_input\",\"sample\":%u,\"update\":%u,\"source_alpha\":%.9g,\"native_model_alpha\":%.9g,\"applied_model_alpha\":%.9g,\"native_material0_alpha\":%.9g,\"applied_material0_alpha\":%.9g,\"native_material0_flags\":%u,\"applied_material0_flags\":%u}\n",mf->first_samples,mf->updates,mf->state.alpha,mf->model_alpha,mf->model_applied,p->alpha,p->applied,p->flags,m_word(p->object+0x14));
  }
  mf->first_samples++;
 }
 return;
fail:
 mf->failed=1;mf_restore(mf,self);mf_log(mf, "material_call_failed_combat_continues",0);
}
static void mf_before(uint32_t self){
 FadeState *mf = mf_find(self);
 if(!mf)return;
 uint64_t began=m_clock();mf_restore(mf,self);mf->restore_cost=m_clock()-began;
}
static void mf_after(uint32_t self){
 FadeState *mf = mf_find(self);
 if(!mf)return;
 if(!m_scope(self)){mf_restore(mf,self);memset(mf,0,sizeof *mf);return;}
 uint64_t began=m_clock();mf_apply(mf,self);
 uint64_t elapsed=m_clock()-began+mf->restore_cost;mf->restore_cost=0;
 mf->cost+=elapsed;if(elapsed>mf->peak)mf->peak=elapsed;
 if(++mf->samples>=120){
  if(m_log&&!m_checked.failed)ll_printf(&m_checked,"{\"event\":\"fade_material_cost\",\"samples\":%u,\"mean_ms\":%.6f,\"max_ms\":%.6f,\"alpha\":%.9g,\"model_alpha\":%.9g}\n",mf->samples,1000.*mf->cost/m_frequency/mf->samples,1000.*mf->peak/m_frequency,mf->state.alpha,m_float(self+0x158));
  mf->samples=0;mf->cost=mf->peak=0;
 }
}
static void mf_forget(uint32_t self) {
 FadeState *mf = mf_find(self);
 if (mf) memset(mf, 0, sizeof *mf);
}
static void m_fade_set(Cpu*c){
 uint32_t self=c->r[0],active=c->r[1],caller=c->r[14];float duration=c->v.f[0];
 m_original(c,hook_pc[21]);
 FadeState *mf = mf_bind(self);
 if(!mf||!isfinite(duration))return;
 unsigned was=mf->state.active;
 if(active&&!mf->first_started)mf->first_started=1;
 sf_set(&mf->state,active,duration,m_byte(mf->record+0x518));mf_sync(mf);
 /* Native idle invokes stop repeatedly; keep real transitions in the log. */
 if(active||was)mf_log(mf, active?"source_start":"source_stop",caller-MB-4);
}
/* GU target-camera eligibility: 018E50 -> enemy vt+3C4 -> C0960.
 * Preserve every native gate, then supplement source 02569A9C (active^1).
 * Gate on the source activity flag, including the fade-in/out boundaries;
 * never change selection, target position, damage or the hunter camera. */
static void m_fade_camera(Cpu*c){
 uint32_t self=c->r[0];
 m_original(c,hook_pc[24]);
 FadeState *mf = mf_find(self);
 if(!mf||mf->record!=m_word(self+0x1428)||!m_scope(self))return;
 uint32_t native=c->r[0];
 if(mf->state.active)c->r[0]=0;
 uint32_t key=(native?1:0)|(mf->state.active?2:0);
 if(mf->camera_last!=key&&mf->camera_samples++<128&&m_log&&!m_checked.failed)
  ll_printf(&m_checked,"{\"event\":\"fade_camera\",\"update\":%u,\"native_allowed\":%u,\"allowed\":%u,\"active\":%u,\"alpha\":%.9g}\n",mf->updates,native,c->r[0],mf->state.active,mf->state.alpha);
 mf->camera_last=key;
 if(native&&mf->state.active)mf->camera_denied++;
}
/* Source02568C48: Lucent's opened-spike masks are independent of rage.
 * GU72D34 writes group bits at uModel+110 + 4*(group/32).
 * Native display first owns head/wings/stump/tip shell (15..18,101).
 * Only source spike groups13/14 and103/104 are overlaid afterwards. */
static void mf_spike_parts(uint32_t self){
 FadeState *mf = mf_find(self);
 if(!mf||mf->record!=m_word(self+0x1428)||!m_scope(self))return;
 unsigned opened=m_byte(mf->record+0x5df3)!=0;
 uint32_t a=m_word(self+0x110),b=m_word(self+0x11c);
 uint32_t na=(a&~0x6000u)|(opened?0x6000u:0),nb=(b&~0x180u)|(opened?0x180u:0);
 if(a!=na)m_put(self+0x110,na);
 if(b!=nb)m_put(self+0x11c,nb);
}
static void m_fade_display(Cpu*c){
 uint32_t self=c->r[0];
 FadeState *mf = mf_bind(self);
 if(mf){
  float dt=m_float(self+0x1c);
  if(isfinite(dt)&&dt>=0){
   unsigned was=mf->state.active;
   sf_update(&mf->state,dt,m_byte(self+0x73e0),m_byte(self+0x73e1));mf_sync(mf);mf->updates++;
   unsigned phase=mf->state.alpha==0?0:mf->state.alpha==1?3:mf->state.active?1:2;
   if(phase!=mf->phase||was!=mf->state.active){mf->phase=phase;mf_log(mf, was&&!mf->state.active?"source_restore":"source_alpha_phase",0);}
  }
 }
 m_original(c,hook_pc[22]);
 mf_spike_parts(self);
}
static void m_fade_request(Cpu*c){
 uint32_t self=c->r[0],cat=c->r[1];
 m_original(c,hook_pc[23]);
 FadeState *mf = cat == 10 ? mf_bind(self) : NULL;
 if(mf){
  float dt=m_float(self+0x1c);if(!isfinite(dt)||dt<0)return;
  sf_request(&mf->state,cat,dt);mf_sync(mf);mf_log(mf, "source_category10_request",0);
 }
}
