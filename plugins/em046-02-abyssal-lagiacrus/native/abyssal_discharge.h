/* JP v96 242B0DC -> 24250A4. The host can rewrite the EMC request
 * before the controller sees it (242F1EC, GU EA2E2C). */
static inline int ab_area208_parameter(unsigned category, unsigned action) {
    if (category != 7) return -1;
    switch (action) {
    case 7:  return 0;
    case 15: return 1;
    case 24: return 2;
    case 83: return 3;
    default: return -1;
    }
}

/* Source009 27DCEB4, 211AD48, 27DBA9C. The seed advances independently
 * of the hit serial. These calls use zero rotation and a byte multiplier. */
static inline uint16_t ab_discharge_product(unsigned seed, uint8_t multiplier) {
    return (uint16_t)(seed * multiplier);
}

static inline float ab_discharge_scatter(ABArea208 *s, ABArea208Emission *e) {
    unsigned n = e->generated;
    unsigned seed = ((s->seed ? s->seed : 1u) * 176u) % 0xff53u;
    s->seed = (uint16_t)seed;
    e->pitch = (int32_t)(ab_discharge_product(seed, n + 1u) & 0x7fffu) - 0x4000;
    e->yaw = (int32_t)((uint32_t)s->cached_yaw + ab_discharge_product(seed, 10u * n + 1u));
    e->interval = s->subtype == 4 ? 2.5f : 1.0f;
    float fraction = (float)ab_discharge_product(seed, 100u * n + 1u) / 65535.0f;
    return fmaf(s->subtype == 4 ? 600.0f : 2000.0f, fraction, 500.0f);
}
