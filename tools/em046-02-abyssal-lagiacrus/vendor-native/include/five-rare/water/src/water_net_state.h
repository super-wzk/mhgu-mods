/* Native GU action-record extension. All room participants use this module.
 * Only private group16 records use the extension; native actions retain ABI. */
enum { WATER_NET_GS_HIT=1,WATER_NET_GL_HIT,WATER_NET_CLEAR,
 WATER_NET_GL_FX,WATER_NET_GL_FX_STOP,WATER_NET_GS_FX,
 WATER_NET_GS_FX_STOP,WATER_NET_SHELL };
static void water_net_reset(void);
static void water_net_forget_actor(uint32_t actor);
static bool water_net_remote(uint32_t actor);
static bool water_net_remote_gl(uint32_t actor);
static bool water_net_remote_play(uint32_t actor,unsigned motion);
static void water_net_remote_heat(uint32_t actor);
static bool water_net_charge_policy(Cpu *c);
static void water_net_effect_released(uint32_t unit);
static void water_net_event(unsigned kind,int value,unsigned flags);
static void water_net_tick(void);
static void water_net_remote_tick(uint32_t actor);
