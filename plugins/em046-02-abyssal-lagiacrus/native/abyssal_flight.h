/* GU keeps the class-230 carrier for movement, terrain and presentation.
 * Only the returned SDK id owns hunter/monster contact during flight. */
typedef struct {
    float previous[3], current[3], radius, duration;
    uint16_t power, amount;
    uint32_t status_flags;
} AbyssalSweep;
_Static_assert(sizeof(AbyssalSweep) == 40, "WorldCapsuleSweep ABI");

extern uint32_t abyssal_attack_spawn(uint32_t, uint32_t, const void *, unsigned, uint16_t, uint8_t);
extern bool abyssal_attack_sweep(uint32_t, uint32_t, const AbyssalSweep *, unsigned);
extern int abyssal_attack_contact(uint32_t, uint32_t);
extern void abyssal_attack_cancel(uint32_t, uint32_t);
extern void abyssal_vortex_track(uint32_t, const float *);
extern void abyssal_vortex_forget(uint32_t);

typedef struct {
    uint32_t carrier, request, owner, attack, row, count, emitter;
    uint16_t serial, power, amount;
    uint8_t targets;
    uint32_t status;
} AbyssalFlight;

/* 48C568 counts at most 144 live shells across the entire scene. */
static AbyssalFlight flights[144];

static void flight_cancel(AbyssalFlight *flight) {
    if (flight->attack) abyssal_attack_cancel(flight->owner, flight->attack);
    flight->attack = 0;
}

static void flight_release(AbyssalFlight *flight) {
    flight_cancel(flight);
    if (flight->emitter) abyssal_vortex_forget(flight->emitter);
    *flight = (AbyssalFlight){0};
}

static void flight_end(uint32_t object) {
    for (unsigned i = 0; i < 144; i++) {
        if (flights[i].carrier != object) continue;
        flight_release(&flights[i]);
        return;
    }
}

void abyssal_shell_retire(uint32_t owner) {
    for (unsigned i = 0; i < 144; i++) {
        if (flights[i].owner != owner) continue;
        flight_release(&flights[i]);
    }
}

static AbyssalFlight *flight_for(uint32_t object) {
    for (unsigned i = 0; i < 144; i++) {
        AbyssalFlight *flight = &flights[i];
        if (flight->carrier == object && flight->request == read32(object+4972) &&
            flight->owner == ab.actor) return flight;
    }
    return NULL;
}

static void flight_begin(uint32_t object, unsigned row, unsigned count, uint16_t serial) {
    flight_end(object);
    for (unsigned i = 0; i < 144; i++) {
        if (flights[i].carrier) continue;
        /* 4A2790 has applied the owner's attack multiplier and target mask. */
        flights[i] = (AbyssalFlight){
            .carrier=object, .request=read32(object+4972), .owner=ab.actor,
            .row=row, .count=count, .serial=serial, .targets=u8(object+5040),
            .emitter=count==2 ? read32(object+5668) : 0,
            .power=u16(object+5088), .amount=u16(object+5112), .status=u32(object+5104),
        };
        ((void (*)(uint32_t))(MAIN+0x4a2a50))(object);
        /* 3FA758 uses this native row to rearm a carrier on activation. */
        put32(object+5592,UINT32_MAX);
        return;
    }
    block("GU flight capacity exhausted");
}

static bool flight_hit(uint32_t object) {
    AbyssalFlight *flight = flight_for(object);
    return flight && flight->attack && abyssal_attack_contact(flight->owner,flight->attack)==2;
}

static void flight_sweep(uint32_t object) {
    AbyssalFlight *flight = flight_for(object);
    if (!flight) return;
    if (flight->emitter) abyssal_vortex_track(flight->emitter,(const float *)(GB+object+64));
    if (!(f32(object+28)>0) || !u8(flight->owner+0x7420)) return;
    if (!flight->attack) {
        uint32_t root = read32(object+4996);
        if (!root) return;
        uint32_t hds = ((uint32_t (*)(uint32_t))(MAIN+0x48aa10))(root);
        uint32_t hts = ((uint32_t (*)(uint32_t))(MAIN+0x48aa60))(root);
        if (!hds || !hts || (u32(hds+80)&0x51)!=1 || (u32(hts+80)&0x51)!=1) return;
        typedef const void *(*GetRow)(uint32_t, unsigned);
        const void *row = ((GetRow)(uintptr_t)read32(read32(hds)+68))(hds,flight->row);
        if (!row) return;
        flight->attack = abyssal_attack_spawn(flight->owner,hts,row,flight->count,
                                              flight->serial,flight->targets);
        if (!flight->attack) { block("SDK flight creation failed"); return; }
        if (fault_host_log && ab.electrical_shells<=12)
            fault_host_log("[WaterAbyssal] SDK flight id=%u row=%u shapes=%u power=%u\n",
                           flight->attack,flight->row,flight->count,flight->power);
    }
    /* em046_02_00_hitsize groups 1/2 and 3..6, checked during packaging. */
    AbyssalSweep shapes[2] = {{.radius=flight->count==1?270.f:300.f, .duration=100.f,
                               .power=flight->power, .amount=flight->amount, .status_flags=flight->status}};
    memcpy(shapes[0].previous,(void *)(GB+object+4096),12);
    memcpy(shapes[0].current,(void *)(GB+object+64),12);
    if (flight->count==2) {
        shapes[1]=shapes[0];
        shapes[1].radius=400.f;
        shapes[1].previous[1]+=400.f;
        shapes[1].current[1]+=400.f;
    }
    if (!abyssal_attack_sweep(flight->owner,flight->attack,shapes,flight->count)) {
        flight_cancel(flight);
        block("SDK flight submission rejected");
    }
}
