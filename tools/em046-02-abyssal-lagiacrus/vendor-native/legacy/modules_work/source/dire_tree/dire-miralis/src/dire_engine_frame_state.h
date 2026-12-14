/* State owned by the3U common frame, distinct from the GU donor record. */
#ifndef DIRE_ENGINE_FRAME_STATE_H
#define DIRE_ENGINE_FRAME_STATE_H
typedef bool (*DireFrameAreaTransition)(void *);
typedef struct {
    uint32_t objects[3]; /*9E8..9F0; initialized toFFFFFFFF by25A64B4 */
    float timers[3],timer_cf0; /*9F4..9FC,CF0 */
    uint8_t field_a00,field_103,field_104,field_bab,current_area;
    uint8_t field_3fb,field_84d,field_9e2,draw_d21;
    float field_830,field_944;
    float field_860[3],field_870[4];
    bool ready;
    void *area_context;
    /*25ADF6C..25AE2E0, needed only when104 && area!=BAB. The map/area
     * transition owner must execute this source branch, never donor logic. */
    DireFrameAreaTransition area_transition;
} DireCommonFrame;
#endif
