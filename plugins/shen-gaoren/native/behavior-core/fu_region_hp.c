/* Narrow translation of task 09AC7F8C..8008 for Shen (species55).
 * Input hp is the signed halfword AFTER original damage accumulation.
 * Call only on the normal branch (+4C0 == 0). This is not damage calculation,
 * the separate species7/50 floor, general death suppression, or death dispatch.
 * Map normalization uses the caller's original map-table result. */
typedef struct { unsigned int species,stage,map; int hp; } FuRegionHp;
int shen_region_hp_floor(const FuRegionHp *in) {
    int hp=(short)in->hp;
    if((unsigned char)in->species==55 && (unsigned short)in->stage!=12 &&
       (unsigned short)in->map==1 && hp<1000)return 1000;
    return hp;
}
