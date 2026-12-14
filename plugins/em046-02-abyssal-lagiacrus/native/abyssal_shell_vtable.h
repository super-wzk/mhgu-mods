/* WR05-B: Private instance vtable for Abyssal Lagiacrus class230 shells
 * (0x017CB9F0: mouth orbs 47/48 and moving vortices 49/4F/4E/family-50).
 *
 * Replaces ONLY two virtual slots on a 93-slot (+2-word RTTI prefix) clone of
 * 0x017CB9F0:
 *   - slot 84 (+0x150, 0x017CBB40): 0x00EAD998 -> mixed_shell_mouth_contact_hook
 *   - slot 88 (+0x160, 0x017CBB50): 0x003FA560 -> mixed_shell_source_motion_hook
 *
 * Blast 53 (source_mouth_blast) and all class231 objects (resident family 1,
 * area208, static shells) keep their native vtables untouched.
 * Native slot 0/1 destructors (0x3F978C / 0xEADBA8) overwrite [object+0] back
 * to the base class vtable before freeing, so reused heap memory can never
 * retain ab_shell230_vtable_addr. */
#ifndef ABYSSAL_SHELL_VTABLE_H
#define ABYSSAL_SHELL_VTABLE_H

static uint32_t ab_shell230_vtable_buf[95];
static uint32_t ab_shell230_vtable_addr;

static inline bool ab_shell230_vtable_is_private(uint32_t vt) {
    return ab_shell230_vtable_addr != 0u && vt == ab_shell230_vtable_addr;
}

static inline bool ab_shell230_bind(uint32_t object) {
    if (!object || !ab_shell230_vtable_addr) return false;
    if (read32(object) != MAIN + 0x017cb9f0u) return false;
    put32(object, ab_shell230_vtable_addr);
    return true;
}

#endif
