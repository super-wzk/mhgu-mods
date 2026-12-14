/* Generated from actual source em075 virtual134=2599758.
 * selector, native PEL record ID, EFL GROUP MASK, scale policy and multiplier.
 * Group masks are not layer numbers or bit indices. This table does not own
 * controller attachment, native bank handles, emission or lifetime. */
#ifndef DIRE_EFFECT_SELECTORS_H
#define DIRE_EFFECT_SELECTORS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint16_t selector,record_id;uint32_t group_mask,scale_kind,policy;
    float scale;const char *path;
} DireEffectSelector;
static const DireEffectSelector dire_effect_selectors[]={
    {0,1,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_efe7334f26d21b77"},
    {1,2,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_6e63e7dc7133bf07"},
    {3,3,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_322625aa392d2455"},
    {5,4,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_cecd001223692097"},
    {6,5,1u,65535u,0u,1.0f,"miralis\\fx\\e_5165ab2709d66152"},
    {7,6,1u,2u,0u,1.0f,"miralis\\fx\\e_5e939e8102c6c4b4"},
    {8,7,1u,65535u,0u,1.0f,"miralis\\fx\\e_ad7d09e92b3daafd"},
    {16,8,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_29b7b0e01fe94a66"},
    {17,9,1u,1u,0u,1.0f,"miralis\\fx\\e_960482a72a45692a"},
    {18,10,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_72de5f6f63431583"},
    {19,11,1u,65535u,0u,1.0f,"miralis\\fx\\e_ae6f408efac50af2"},
    {20,12,1u,1u,0u,1.0f,"miralis\\fx\\e_81fea7255ab198f6"},
    {21,13,1u,65535u,0u,1.0f,"miralis\\fx\\e_a841e9dd1f8b4561"},
    {22,14,1u,65535u,0u,1.0f,"miralis\\fx\\e_7ef46172600d1f00"},
    {23,15,1u,65535u,0u,1.0f,"miralis\\fx\\e_f0d25af26079d5cc"},
    {24,16,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_275be38a63fde928"},
    {25,17,1u,2u,0u,1.0f,"miralis\\fx\\e_dddf577a7923399e"},
    {32,18,4294967295u,65535u,0u,1.0f,"miralis\\fx\\e_a5e1d1d48fb33b3d"},
    {33,19,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_124eaeebec872224"},
    {34,20,1u,65535u,0u,1.0f,"miralis\\fx\\e_fe20f522c36762f3"},
    {35,21,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_42cae34de3a1ac24"},
    {36,22,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_92aefb2fb89a0069"},
    {37,23,1u,1u,0u,1.0f,"miralis\\fx\\e_d18ac33f1e20ff45"},
    {38,24,1u,65535u,0u,1.0f,"miralis\\fx\\e_01a6dfd73c43d631"},
    {39,25,4294967295u,2u,0u,1.0f,"miralis\\fx\\e_73c3fa1b6335c0e9"},
    {40,26,1u,1u,0u,1.0f,"miralis\\fx\\e_fd4d44183c2d868c"},
    {41,27,1u,2u,0u,1.0f,"miralis\\fx\\e_97d72481f63e073c"},
    {48,28,1u,2u,0u,1.0f,"miralis\\fx\\e_46b37c208cfd5c0b"},
    {64,29,2u,1u,0u,1.0f,"miralis\\fx\\e_81fea7255ab198f6"},
    {65,30,4u,2u,0u,1.0f,"miralis\\fx\\e_81fea7255ab198f6"},
    {66,31,8u,2u,0u,1.0f,"miralis\\fx\\e_81fea7255ab198f6"},
    {85,32,2u,2u,0u,1.0f,"miralis\\fx\\e_5e939e8102c6c4b4"},
    {96,33,2u,65535u,0u,1.0f,"miralis\\fx\\e_ad7d09e92b3daafd"},
    {97,34,4u,65535u,0u,1.0f,"miralis\\fx\\e_ad7d09e92b3daafd"},
    {98,35,8u,65535u,0u,1.0f,"miralis\\fx\\e_ad7d09e92b3daafd"},
    {101,36,2u,2u,0u,1.0f,"miralis\\fx\\e_fd4d44183c2d868c"},
    {102,37,4u,2u,0u,1.0f,"miralis\\fx\\e_fd4d44183c2d868c"},
    {112,38,2u,2u,0u,1.0f,"miralis\\fx\\e_d18ac33f1e20ff45"},
    {117,39,2u,2u,0u,1.0f,"miralis\\fx\\e_960482a72a45692a"},
    {128,40,2u,2u,0u,1.0f,"miralis\\fx\\e_97d72481f63e073c"},
    {129,41,4u,1u,0u,1.0f,"miralis\\fx\\e_97d72481f63e073c"},
    {133,42,2u,2u,0u,1.0f,"miralis\\fx\\e_dddf577a7923399e"},
    {134,43,4u,1u,0u,1.0f,"miralis\\fx\\e_dddf577a7923399e"},
    {262,44,2u,65535u,0u,1.0f,"miralis\\fx\\e_5165ab2709d66152"},
    {275,45,2u,65535u,0u,1.0f,"miralis\\fx\\e_ae6f408efac50af2"},
    {277,46,2u,65535u,0u,1.0f,"miralis\\fx\\e_a841e9dd1f8b4561"},
    {278,47,2u,65535u,0u,1.0f,"miralis\\fx\\e_7ef46172600d1f00"},
    {279,48,2u,65535u,0u,1.0f,"miralis\\fx\\e_f0d25af26079d5cc"},
    {290,49,2u,65535u,0u,1.0f,"miralis\\fx\\e_fe20f522c36762f3"},
    {294,50,2u,65535u,0u,1.0f,"miralis\\fx\\e_01a6dfd73c43d631"},
    {304,51,2u,1u,0u,1.0f,"miralis\\fx\\e_46b37c208cfd5c0b"},
    {518,52,4u,65535u,0u,1.0f,"miralis\\fx\\e_5165ab2709d66152"},
    {531,53,4u,65535u,0u,1.0f,"miralis\\fx\\e_ae6f408efac50af2"},
    {546,54,4u,65535u,0u,1.0f,"miralis\\fx\\e_fe20f522c36762f3"},
    {560,55,4u,2u,0u,1.0f,"miralis\\fx\\e_46b37c208cfd5c0b"},
    {774,56,8u,65535u,0u,1.0f,"miralis\\fx\\e_5165ab2709d66152"},
    {802,57,8u,65535u,0u,1.0f,"miralis\\fx\\e_fe20f522c36762f3"},
    {1030,58,16u,65535u,0u,1.0f,"miralis\\fx\\e_5165ab2709d66152"},
    {1058,59,16u,65535u,0u,1.0f,"miralis\\fx\\e_fe20f522c36762f3"},
};
static inline const DireEffectSelector *dire_effect_selector(unsigned selector) {
    for(unsigned i=0;i<sizeof dire_effect_selectors/sizeof *dire_effect_selectors;i++)
        if(dire_effect_selectors[i].selector==selector)return dire_effect_selectors+i;
    return 0;
}
#endif
