/* Development-only adapter for BOOT 08872FB8 and its 08872BFC call.
 * Input records are decoded from the registered context, not guessed defaults.
 * The task1218 flags bypass RNG. Other matched-record paths requiring RNG are
 * explicitly unresolved here; do not replace them with a zero delta.
 * No GU host fields, HP writes, task-size assumptions, or runtime installation.
 */
#include "fu_shen_parameters.c"
typedef struct { i32 present, match_id, index; } ShenParameterRecord;
typedef struct {
    u32 flags;
    i32 fallback;
    ShenParameterRecord records[2][5];
} ShenParameterContext;
typedef struct { u32 group; i32 match_id; } ShenParameterKey;
typedef struct { i32 index, from_record, slot; } ShenParameterSelection;
static i32 signed_half(u32 n) {
    n &= 65535u;
    return n < 32768u ? (i32)n : (i32)n - 65536;
}
/* 1 resolved; 0 requires the original RNG/service path. On 0, output unchanged.
 * The unresolved return is an adapter boundary, not a FU behavior branch.
 */
i32 shen_parameter_select(const ShenParameterContext *ctx,
                          const ShenParameterKey *key,
                          ShenParameterSelection *out) {
    u32 group = key->group & 65535u;
    if (group < 2u) {
        for (i32 slot = 0; slot < 5; ++slot) {
            const ShenParameterRecord *r = &ctx->records[group][slot];
            if (r->present && signed_half((u32)r->match_id) ==
                              signed_half((u32)key->match_id)) {
                if (!(ctx->flags & 0x4000u)) return 0;
                out->index = signed_byte((u32)r->index);
                out->from_record = 1;
                out->slot = slot;
                return 1;
            }
        }
    }
    out->index = signed_byte((u32)ctx->fallback);
    out->from_record = 0;
    out->slot = -1;
    return 1;
}
/* Resolve and feed the previously verified base-parameter table.
 * -1 = adapter-invalid index; 0 = unresolved RNG; 1 = resolved.
 * Both outputs remain unchanged on either non-success result.
 */
i32 shen_parameter_resolve(const ShenParameterContext *ctx,
                           const ShenParameterKey *key,
                           ShenParameterSelection *selection,
                           ShenParameterState *state) {
    ShenParameterSelection selected;
    if (!shen_parameter_select(ctx, key, &selected)) return 0;
    ShenParameterState next = *state;
    if (!shen_parameter_base(selected.index, &next)) return -1;
    *selection = selected;
    *state = next;
    return 1;
}
