/* Source2484A2C ->215D36C consumes the Dragonator slot, not a private
 * zero-initialized scene flag. The sealed CE004 WaterSwim already owns
 * this native manager: map init/expired cooldown write5, accepted fire3.
 * Observe only; no second timer, facility state machine or hook owner. */
static bool ce_stage_slot_busy(uint32_t *busy) {
    uint32_t manager=read32(MAIN+0x18977a0);
    if(!manager)return false;
    uint32_t phase=read32(manager+0x36c);
    if(phase!=3 && phase!=5)return false;
    *busy=phase==3;return true;
}
