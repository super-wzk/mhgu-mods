/* 21937B8 maps a scenario through the 14 pairs at 102068FC.
 * 218D06C sets the area mask and tells matching breakable objects.
 * 218D048 reads that same mask. The third argument is notification mode,
 * NOT the desired bit value. Restore has no new debris or one-shots. */
static const uint8_t ce_scene_slot[][2]={
    {12,0},{12,1},{4,1},{4,2},{6,3},{1,0},{1,0},
    {2,1},{2,2},{0,0},{0,1},{6,2},{3,0},{1,1}
};
static bool ce_scene_state(unsigned id){
    if(id>=sizeof ce_scene_slot/sizeof ce_scene_slot[0])return false;
    unsigned area=ce_scene_slot[id][0],slot=ce_scene_slot[id][1];
    return area<4 && (ce.wall_bits[area]&(1u<<slot))!=0;
}
static void ce_scene_set(unsigned id,bool present){
    unsigned area=ce_scene_slot[id][0],slot=ce_scene_slot[id][1];
    uint8_t bit=(uint8_t)(1u<<slot);
    if(ce.wall_bits[area]&bit)return;
    ce.wall_bits[area]|=bit;
    uint32_t stage=read32(MAIN+0x188ca48);
    if(present && stage && read8(stage+0x49)==area)
        ce.wall_pending[area]|=bit;
}
static void ce_restore_scenes(void){
    ce_scene_set(6,false);ce_scene_set(7,false);
    ce_scene_set(9,false);ce_scene_set(10,false);
}
