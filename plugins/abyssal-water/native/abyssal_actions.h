/* The interpreter, the host's pre-request adapter, and immediate attack
 * successors all arrive here. Classify the final pair once per update. */
enum WaterRoute {
    WATER_UNKNOWN, WATER_REST, WATER_IDLE, WATER_MELEE, WATER_TURN,
    WATER_APPROACH, WATER_LOOK, WATER_PREPARE, WATER_SWIM_TURN,
    WATER_MOVE_EVENT, WATER_TURN_ATTACK, WATER_SPECIAL, WATER_DISCHARGE,
    WATER_MOUTH, WATER_ADVANCE, WATER_CLOSE, WATER_PULSE, WATER_CHARGE,
    WATER_EXPANDED
};

static enum WaterRoute water_route(unsigned category, unsigned action,
                                   uint32_t *parameter) {
    if (category == 0 && (action == 4 || action == 5)) return WATER_REST;
    if (category == 5) {
        switch (action) {
        case 0: return WATER_IDLE;
        case 1: case 4: case 28: return WATER_TURN;
        case 2: case 10: case 13: case 14: case 24: case 31: case 32:
            return WATER_APPROACH;
        case 3: return WATER_EXPANDED;
        case 5: case 6: case 7: case 8: case 22: case 23: case 34: case 35:
            return WATER_SWIM_TURN;
        case 9: case 19: case 30: return WATER_MOVE_EVENT;
        case 17: case 44: return WATER_PREPARE;
        case 20: return WATER_LOOK;
        }
    }
    if (category != 7) return WATER_UNKNOWN;
    if (ab_special220_parameter(category, action, parameter)) return WATER_SPECIAL;
    int discharge = ab_area208_parameter(category, action);
    if (discharge >= 0) {
        *parameter = (unsigned)discharge;
        return WATER_DISCHARGE;
    }
    switch (action) {
    case 0: return WATER_MELEE;
    case 1: case 2: case 3: case 9: case 10: case 27: return WATER_EXPANDED;
    case 4: case 8: case 29: return WATER_CHARGE;
    case 6: case 23: return WATER_PULSE;
    case 11: case 39: case 41: case 42: case 43: case 44: return WATER_CLOSE;
    case 17: case 18: case 19: case 20: case 21: case 22:
    case 28: case 38: case 45: case 46: case 47: return WATER_ADVANCE;
    case 31: case 32: case 37: case 89: case 90: return WATER_TURN_ATTACK;
    case 66: case 67: case 68: case 69: case 70: case 71: case 72: case 73:
        return WATER_MOUTH;
    default: return WATER_UNKNOWN;
    }
}

/* Called only after the native request/reaction and death checks. */
static void water_execute(enum WaterRoute route, uint32_t parameter) {
    switch (route) {
    case WATER_REST: source_rest(); break;
    case WATER_TURN: source_turn(); break;
    case WATER_APPROACH: source_approach(); break;
    case WATER_LOOK: source_water_look_around(); break;
    case WATER_PREPARE: source_swim_prepare(); break;
    case WATER_SWIM_TURN: source_swim_turn(); break;
    case WATER_MOVE_EVENT: source_movement_event(); break;
    case WATER_TURN_ATTACK: source_turn_attack(); break;
    case WATER_SPECIAL: source_special220_attack(parameter); break;
    case WATER_DISCHARGE: source_area208_attack((int)parameter); break;
    case WATER_MOUTH: source_mouth_attack(); break;
    case WATER_ADVANCE: source_approach_attack(); break;
    case WATER_CLOSE: source_close_attack(); break;
    case WATER_PULSE: source_pulse206(); break;
    case WATER_CHARGE: source_charge_attack(); break;
    case WATER_EXPANDED: source_expanded_attack(); break;
    default: break; /* Idle and melee retain the original inline code. */
    }
}
