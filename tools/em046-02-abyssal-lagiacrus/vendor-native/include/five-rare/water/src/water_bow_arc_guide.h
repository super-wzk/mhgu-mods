/* The player requested removal of the unaccepted arc volume preview.
 * Keep its tags separate from charge, arrows, hits and the ordinary guide.
 * Source prediction/rotation rules remain archived; no replacement marker. */
static void water_bow_arc_guide_stop(uint32_t actor) {
    for(unsigned tag=10;tag<=13;tag++)water_bow_fx_stop(actor,tag);
}
static void water_bow_arc_guide_tick(uint32_t actor) {
    water_bow_arc_guide_stop(actor);
}
