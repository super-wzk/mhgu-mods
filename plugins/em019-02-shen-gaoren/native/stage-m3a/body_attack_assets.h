/* Retained FU foot-attack windows from the formal controller. */
#define SHEN_FOOT_HDE_KEY 0x5d0fe464u
#define SHEN_FOOT_HTS_KEY 0x073c336du
typedef struct {unsigned id, delay, remaining;} ShenAttackSource;
static const ShenAttackSource shen_attack_sources[] = {
    {1, 0, 30},
    {2, 0, 25},
    {3, 0, 25},
    {4, 0, 25},
    {5, 0, 8},
    {6, 0, 8},
    {7, 0, 10},
    {8, 0, 10},
    {9, 0, 10},
    {10, 0, 15},
    {11, 0, 15},
    {18, 0, 5},
    {19, 0, 5},
    {20, 0, 5},
    {21, 0, 5},
    {24, 0, 30},
    {25, 0, 30},
    /* Generic FU 9, lead 0, duration 10 / 2. */
    {26,0,5},{27,0,5},{28,0,5},{29,0,5},{30,0,5},{31,0,5},
};
