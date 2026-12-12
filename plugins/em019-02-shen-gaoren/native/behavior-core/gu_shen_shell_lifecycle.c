/* Developer-only GU lifecycle bridge. Not a FU lifetime or scheduling rule.
 * The custom kill override must latch terminal BEFORE calling GU base kill.
 * GU flag 0x2000 can leave state bits active after kill; flags alone are unsafe.
 * Terminal is cleared only when constructing a genuinely new managed object.
 * No global busy, owner HP edits, movement, attack data or resource allocation.
 */
struct shen_shell_guard { unsigned terminal; };
unsigned shen_shell_continue(struct shen_shell_guard *g, unsigned gu_flags,
                             unsigned kill_requested) {
    unsigned state=gu_flags & 7u;
    if (kill_requested || (state != 1u && state != 2u)) g->terminal=1u;
    return !g->terminal;
}
