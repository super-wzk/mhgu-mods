static bool jhen_render_context(void) {
    uint32_t stage=read32(MAIN+0x188ca48u);
    return is_jhen_quest() && stage;
}
static bool jhen_bloom_host_filter(uint32_t p) {
    /* Recorded GU global host bloom filter (water-combat r55 / D044):
     * runs native HDR-alpha-dividing bloom on top of the 3U scene bloom. */
    return jhen_render_context() && read32(p+52)==27000 && readf32(p+116)==.9f &&
        fabsf(readf32(p+96)-.56f)<.000001f &&
        fabsf(readf32(p+100)-.635528f)<.000001f &&
        fabsf(readf32(p+104)-.64f)<.000001f;
}

// GU owns its matrix and threshold fields on SDK builds. Do not inject
// compiler tags consumed only by the old Windows shader translator.
static void hook_jhen_bloom_draw(Cpu *c) {
    if (!jhen_bloom_host_filter(c->r[0])) call_prev_or_orig(c,53u);
}
