/* Private lease for source trail/contact effects; no host PEL IDs overwritten. */
#ifndef SHEN_GAME_BASE
#define SHEN_GAME_BASE 0u
#endif
#ifndef PR
#define PR(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
#endif
#define ShenProjectileResources ShenSecondaryResources
#define shen_projectile_resources shen_secondary_resources
#define shen_projectile_resources_poll shen_secondary_resources_poll
#define shen_projectile_resources_close shen_secondary_resources_close
#define pr_dti sr_dti
#define pr_vt sr_vt
#define pr_path sr_path
#define pr_texture sr_texture
#define pr_error sr_error
#define pr_stable sr_stable
#define pr_registry sr_registry
#define PR_COUNT 23u
#define PR_TEXTURE_COUNT 4u
#define PR_MODEL_COUNT 6u
static const unsigned pr_dti[PR_COUNT]={0x21255d0u,0x21255d0u,0x21255d0u,0x21255d0u,0x21250f8u,0x21251c8u,0x21257b8u,0x21250f8u,0x21251c8u,0x21257b8u,0x21250f8u,0x21251c8u,0x21257b8u,0x21250f8u,0x21251c8u,0x21257b8u,0x21250f8u,0x21251c8u,0x21257b8u,0x21250f8u,0x21251c8u,0x21257b8u,0x1889fdcu};
static const unsigned pr_vt[PR_COUNT]={0x17936dcu,0x17936dcu,0x17936dcu,0x17936dcu,0x1792da4u,0x1792f34u,0x1793aa4u,0x1792da4u,0x1792f34u,0x1793aa4u,0x1792da4u,0x1792f34u,0x1793aa4u,0x1792da4u,0x1792f34u,0x1793aa4u,0x1792da4u,0x1792f34u,0x1793aa4u,0x1792da4u,0x1792f34u,0x1793aa4u,0x175261cu};
static const char*pr_path[PR_COUNT]={
"effect\\mod\\shen\\secondary_b0_t0",
"effect\\mod\\shen\\secondary_b0_t3",
"effect\\mod\\shen\\secondary_b0_t5",
"effect\\mod\\shen\\secondary_b1_t0",
"effect\\mod\\shen\\secondary_b0_m35",
"effect\\mod\\shen\\secondary_b0_m35",
"effect\\efl\\shen\\secondary_b0_m35",
"effect\\mod\\shen\\secondary_b0_m59",
"effect\\mod\\shen\\secondary_b0_m59",
"effect\\efl\\shen\\secondary_b0_m59",
"effect\\mod\\shen\\secondary_b0_m74",
"effect\\mod\\shen\\secondary_b0_m74",
"effect\\efl\\shen\\secondary_b0_m74",
"effect\\mod\\shen\\secondary_b0_m78",
"effect\\mod\\shen\\secondary_b0_m78",
"effect\\efl\\shen\\secondary_b0_m78",
"effect\\mod\\shen\\secondary_b0_m81",
"effect\\mod\\shen\\secondary_b0_m81",
"effect\\efl\\shen\\secondary_b0_m81",
"effect\\mod\\shen\\secondary_b1_m2",
"effect\\mod\\shen\\secondary_b1_m2",
"effect\\efl\\shen\\secondary_b1_m2",
"effect\\pel\\shen\\secondary"};
static const unsigned pr_texture[PR_MODEL_COUNT]={2,2,2,0,1,3};
#include "gu_effect_resource_lease.inc"
#undef ShenProjectileResources
#undef shen_projectile_resources
#undef shen_projectile_resources_poll
#undef shen_projectile_resources_close
#undef pr_dti
#undef pr_vt
#undef pr_path
#undef pr_texture
#undef pr_error
#undef pr_stable
#undef pr_registry
#undef PR_COUNT
#undef PR_TEXTURE_COUNT
#undef PR_MODEL_COUNT
