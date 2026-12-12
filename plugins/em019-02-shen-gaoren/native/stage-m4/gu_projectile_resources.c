/* Private resource lease: two textures, three MRL/MOD/EFL triples, one PEL.
 * Same GU resource ABI as audited 4U/Lucent/tower transport. No source rules.
 * Release only our references and only after actual effect destruction.
 */
#ifndef SHEN_GAME_BASE
#define SHEN_GAME_BASE 0u
#endif
#define PR(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
#define PR_COUNT 12u
#define PR_TEXTURE_COUNT 2u
#define PR_MODEL_COUNT 3u
static const unsigned pr_dti[12]={0x21255d0,0x21255d0,
 0x21250f8,0x21251c8,0x21257b8,0x21250f8,0x21251c8,0x21257b8,
 0x21250f8,0x21251c8,0x21257b8,0x1889fdc};
static const unsigned pr_vt[12]={0x17936dc,0x17936dc,
 0x1792da4,0x1792f34,0x1793aa4,0x1792da4,0x1792f34,0x1793aa4,
 0x1792da4,0x1792f34,0x1793aa4,0x175261c};
static const char *pr_path[12]={
 "effect\\mod\\shen\\projectile_b0_t0","effect\\mod\\shen\\projectile_b1_t5",
 "effect\\mod\\shen\\projectile_0","effect\\mod\\shen\\projectile_0","effect\\efl\\shen\\projectile_0",
 "effect\\mod\\shen\\projectile_1","effect\\mod\\shen\\projectile_1","effect\\efl\\shen\\projectile_1",
 "effect\\mod\\shen\\projectile_2","effect\\mod\\shen\\projectile_2","effect\\efl\\shen\\projectile_2",
 "effect\\pel\\shen\\projectile"};
static const unsigned pr_texture[3]={0,0,1};
#include "gu_effect_resource_lease.inc"
#undef PR_COUNT
#undef PR_TEXTURE_COUNT
#undef PR_MODEL_COUNT
