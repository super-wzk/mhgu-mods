/* gu_camera_event.h: Verified event-camera / intro ownership state machine for GU 1.4.
 *
 * Encodes CE004 lessons:
 * 1. WAITING never locks the hunter or swallows WaterSwim updates (0x29B8E8).
 * 2. Ownership starts ONLY after real 0x162A8 acceptance.
 * 3. Single-consume per frame prevents 0x254A0 + 0x1DE34 double-consuming 0x149C0.
 * 4. Ownership is released on natural end, stack loss, camera replacement, or 0x1E954 reset.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum Mh3uCamState {
    MH3U_CAM_IDLE = 0,
    MH3U_CAM_WAITING = 1,
    MH3U_CAM_PLAYING = 2,
    MH3U_CAM_ENDED = 3
} Mh3uCamState;

typedef struct Mh3uCameraOwnership {
    Mh3uCamState state;
    uint32_t camera_ptr;
    uint32_t stack_ptr;
    uint32_t hunter_ptr;
    uint32_t last_consumed_frame;
    bool consumed_this_frame;
} Mh3uCameraOwnership;

static inline void mh3u_cam_begin_wait(Mh3uCameraOwnership *c, uint32_t hunter_ptr) {
    if (!c) return;
    c->state = MH3U_CAM_WAITING;
    c->camera_ptr = 0u;
    c->stack_ptr = 0u;
    c->hunter_ptr = hunter_ptr;
    c->consumed_this_frame = false;
}

static inline bool mh3u_cam_on_accept(
    Mh3uCameraOwnership *c,
    uint32_t camera_ptr,
    uint32_t stack_ptr,
    bool native_push_accepted
) {
    if (!c || c->state != MH3U_CAM_WAITING) return false;
    if (!native_push_accepted || !camera_ptr || !stack_ptr) {
        /* Refused by native 0x162A8 (e.g. stack full): stay WAITING, do NOT lock hunter */
        return false;
    }
    c->camera_ptr = camera_ptr;
    c->stack_ptr = stack_ptr;
    c->state = MH3U_CAM_PLAYING;
    c->consumed_this_frame = false;
    return true;
}

static inline bool mh3u_cam_should_lock_hunter(const Mh3uCameraOwnership *c, uint32_t hunter_ptr) {
    /* CRITICAL: only lock when PLAYING and matching the owned local hunter */
    return c && c->state == MH3U_CAM_PLAYING && hunter_ptr && hunter_ptr == c->hunter_ptr;
}

static inline bool mh3u_cam_try_consume_frame(Mh3uCameraOwnership *c, uint32_t frame_id, uint32_t stack_ptr) {
    if (!c || c->state != MH3U_CAM_PLAYING || stack_ptr != c->stack_ptr) return false;
    if (c->consumed_this_frame && c->last_consumed_frame == frame_id) return false;
    c->last_consumed_frame = frame_id;
    c->consumed_this_frame = true;
    return true;
}

static inline bool mh3u_cam_release(Mh3uCameraOwnership *c) {
    if (!c) return false;
    bool was_playing = (c->state == MH3U_CAM_PLAYING);
    c->state = MH3U_CAM_ENDED;
    c->camera_ptr = 0u;
    c->stack_ptr = 0u;
    c->consumed_this_frame = false;
    return was_playing;
}

static inline bool mh3u_cam_check_ownership_lost(
    Mh3uCameraOwnership *c,
    uint32_t current_camera_ptr,
    bool stack_still_present
) {
    if (!c || c->state != MH3U_CAM_PLAYING) return false;
    if (current_camera_ptr != c->camera_ptr || !stack_still_present) {
        mh3u_cam_release(c);
        return true;
    }
    return false;
}
