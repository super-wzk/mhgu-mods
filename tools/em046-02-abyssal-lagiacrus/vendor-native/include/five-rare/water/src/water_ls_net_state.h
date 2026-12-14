/* Existing GU hunter record, pack/schema/receive/send ABI. No new transport.
 * 38: marker15, source owner12..14, source request/motion0..11.
 * 3A: native play generation. 3C: gauge0..6,level7..8,draw9,
 * segment10..11,strike cursor12..15. C retains the source playhead.
 * Receivers derive motions/contacts from the same source recipes. */
static void water_ls_net_reset(void);
static bool water_ls_net_remote(uint32_t actor);
static bool water_ls_net_play(uint32_t actor,unsigned motion);
static unsigned water_ls_net_motion(uint32_t actor);
static bool water_ls_net_hit(Cpu *c);
static void water_ls_net_tick(void);
static void water_ls_net_peer_tick(uint32_t actor);
static void water_ls_net_forget(uint32_t actor);
