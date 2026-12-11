/* Private visual children, independently owned from native damage shells.
 * Positive shell updates are the current explicit DEBUG cadence, not a FU Hz
 * measurement. The caller supplies positions in converted GU world units.
 * Scale/RNG are explicit inputs; this never moves the monster or its shell.
 */
#define SHEN_GAME_BASE shen_game_base
extern unsigned shen_game_base;
#include "fu_projectile_children.c"
#include "fu_projectile_draw.c"

extern unsigned shen_fx_emit(unsigned bank, unsigned route, const float *position);
extern int shen_fx_publish(unsigned unit, const float *matrix, unsigned color,
                           const float *uv, unsigned billboard);
extern void shen_fx_stop(unsigned unit);

typedef struct {
 unsigned count,tokens[4],active,pitch,yaw;
 unsigned char children[4*96] __attribute__((aligned(4)));
} ShenProjectileVisual;
unsigned shen_projectile_visual_errors;
typedef float (__attribute__((pcs("aapcs-vfp"))) *PvTrig)(float);

static void sample_draw_rotation(const ShenProjectileDraw *draw, float trig[6]) {
    /* The matrix uses only X for rotation 1 and only Z for rotation 3. */
    unsigned first = draw->rotation == 3 ? 2 : 0;
    unsigned end = draw->rotation == 1 ? 1 : 3;
    for (unsigned axis = first; axis < end; ++axis) {
        trig[2 * axis] = ((PvTrig)(SHEN_GAME_BASE + 0x13efde8))(draw->angles[axis]);
        trig[2 * axis + 1] = ((PvTrig)(SHEN_GAME_BASE + 0x13efdf4))(draw->angles[axis]);
    }
}

static int ysr_finite(float value) { return __builtin_isfinite(value); }
static unsigned ysr_read(unsigned address) { return *(const unsigned *)address; }

static void pv_stop(unsigned token) { shen_fx_stop(token); }

static void shen_projectile_visual_stop(ShenProjectileVisual*s) {if(!s)return;
 for(unsigned k=0;k<4;k++)if(s->tokens[k]){pv_stop(s->tokens[k]);s->tokens[k]=0;}
 s->active=0;
}
static void shen_projectile_visual_begin(ShenProjectileVisual *s, unsigned subtype,
 const float *landing, unsigned pitch, unsigned yaw) {
 *s=(ShenProjectileVisual){.pitch=pitch,.yaw=yaw};
 ShenVisualSeed seed={.subtype=subtype,.owner_scale=1.f};
 for(unsigned k=0;k<3;k++){seed.landing[k]=landing[k];seed.random[k]=0x1234;}
 s->count=shen_projectile_children_init(s->children,&seed);
 s->active=s->count!=0;
}
static void shen_projectile_visual_step(ShenProjectileVisual*s,const float *position,
 unsigned subtype,int visible) {
 if(!s->active)return;
 ShenVisualStep in={.pitch=s->pitch,.yaw=s->yaw};
 for(unsigned k=0;k<4;k++)in.position[k]=position[k];
 unsigned mask=shen_projectile_children_step(s->children,s->count,&in);
 for(unsigned k=0;k<s->count;k++) {
  if(!visible || !(mask&(1u<<k))){if(s->tokens[k])pv_stop(s->tokens[k]);s->tokens[k]=0;continue;}
  const unsigned char*child=s->children+96*k;
  ShenProjectileDraw p;ShenProjectileTransform t={0};float matrix[16];
  shen_projectile_draw_parameters(child,subtype,&p);
  /* Every init of this source family sets5A=1: no depth write. Do not silently
   * render an unsupported depth-writing branch with the shared material. */
  if(!p.supported||p.depth_write)goto failed;
  for(unsigned j=0;j<3;j++) t.position[j]=PD_AT(float,child,0x10+4*j);
  sample_draw_rotation(&p,t.trig);
  for(unsigned j=0;j<4;j++)t.camera[5*j]=1;
  /* Store camera-free local matrix; render_prepare uses the real draw camera
   * afresh, including camera changes between two source updates. */
  shen_projectile_draw_matrix(&p,&t,matrix);
  if(s->tokens[k] && !shen_fx_publish(s->tokens[k],matrix,p.color,p.uv,p.billboard))
   s->tokens[k]=0;
  if(!s->tokens[k]) {
   s->tokens[k]=shen_fx_emit(0,child[0],t.position);
   if(s->tokens[k])shen_fx_publish(s->tokens[k],matrix,p.color,p.uv,p.billboard);
  }
 }
 return;
failed:
 shen_projectile_visual_errors++;shen_projectile_visual_stop(s);
}

#include "projectile_secondary_runtime.c"
#include "projectile_secondary_manager.c"
