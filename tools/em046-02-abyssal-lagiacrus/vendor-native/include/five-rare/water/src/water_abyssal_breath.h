/* JP96 205D208 and 242F8B8: direction vector, not owner Euler angles. */
static uint16_t source_breath_pitch(const float direction[3]) {
    float horizontal=sqrtf(fmaf(direction[0],direction[0],direction[2]*direction[2]));
    float angle=atan2f(-direction[1],horizontal);
    float units=angle*65536.f;
    units=units/6.2831854820251465f;
    return (uint16_t)(int32_t)(units+.5f);
}
static bool source_breath_variant5(const float direction[3]) {
    uint32_t pitch=source_breath_pitch(direction);
    return (pitch-0x8000u)<0x6e39u;
}
