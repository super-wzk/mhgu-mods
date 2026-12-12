/* GU presentation transport only. Shared tower interface code, no Yama rules.
 * The caller supplies FU child matrices/colors/UV and owns the source clock.
 * CAF17C outputs four texture-offset pairs followed by a count at +20.
 * Neutral carriers skip that helper. Hook model submissions A96FA4/A95D0C,
 * with particle in r9 and UV output in r6, before their original C90380 call.
 * Only this transport's live model-particle receives an override; foreign
 * particles continue through the original helper. No shared MRL mutation.
 */
#ifndef SHEN_GAME_BASE
#define SHEN_GAME_BASE 0u
#endif
#define YSR_MAIN SHEN_GAME_BASE
/* Three simultaneous fortress projectiles can overlap trails and four impact
 * families. This private pool is separate from tower's default32 slots. */
#define YSR_CAPACITY 128u
#define yama_storm_render_open shen_projectile_render_open
#define yama_storm_render_parent shen_projectile_render_parent
#define yama_storm_render_ready shen_projectile_render_ready
#define yama_storm_render_publish shen_projectile_render_publish
#define yama_storm_render_publish_billboard shen_projectile_render_publish_billboard
#define yama_storm_render_prepare shen_projectile_render_prepare
#define yama_storm_render_matrix shen_projectile_render_matrix
#define yama_storm_render_stop shen_projectile_render_stop
#define yama_storm_render_retired shen_projectile_render_retired
#define yama_storm_render_outstanding shen_projectile_render_outstanding
#include "../../tower/yama_gu_storm_render.c"
static float shen_projectile_uv[YSR_CAPACITY][2];
YSR_API unsigned shen_projectile_render_packet(unsigned token,unsigned generation,
 const float *matrix,unsigned color,const float *uv,unsigned billboard) {
 YamaStormRenderSlot *s=ysr_token(token);
 if(!s || !uv || !ysr_finite(uv[0]) || !ysr_finite(uv[1]))return 0;
 unsigned ok=billboard?shen_projectile_render_publish_billboard(token,generation,matrix,color):
  shen_projectile_render_publish(token,generation,matrix,color);
 if(!ok)return 0;
 shen_projectile_uv[s-ysr_slots][0]=uv[0];shen_projectile_uv[s-ysr_slots][1]=uv[1];return 1;
}
YSR_API unsigned shen_projectile_render_uv(unsigned particle,void *output) {
 if(!particle || !output)return 0;
 for(unsigned k=0;k<YSR_CAPACITY;k++) {
  YamaStormRenderSlot *s=&ysr_slots[k];
  if(!ysr_generator(s->generator) || ysr_read(s->generator+0xb0)!=particle)continue;
  float *v=output;
  for(unsigned j=0;j<8;j++)v[j]=j<2?shen_projectile_uv[k][j]:0.f;
  ((unsigned*)output)[8]=4;return 1;
 }
 return 0;
}
