/* Fixed source equipment correspondence, never inferred from GU panel stats.
 * AW12 type10 ID108 is built from JP96 record85 at101B84B8. Source raw260
 * is intentionally not restored over the approved test equipment's raw370.
 * GU supplies effective raw/element/affinity through equipment_capture.
 * Other GU bow IDs remain unmapped until an explicit source correspondence.
 */
#ifndef WATER_BOW_SOURCE_EQUIPMENT_H
#define WATER_BOW_SOURCE_EQUIPMENT_H
typedef struct {
    unsigned native_id,source_index;
    uint8_t record7,arc,shot[4];
    uint32_t flags;
} WaterBowSourceEquipment;
static const WaterBowSourceEquipment water_bow_source_equipment[]={
    {108,85,3,2,{9,0,14,1},0xe8}
};
static inline const WaterBowSourceEquipment *water_bow_equipment_source(uint32_t actor) {
    uint32_t equipment=read32(actor+0x13c4),record=0;
    /* PLAY-ACCESS consumer3BCC48 passes equipment+4 toDF814(slot0).
     * 13F03C and3BCC64 read ID fromrecord+6 and category fromrecord+4.
     * The wrapped equipment category is17 for Bow. DE21C returns25 on
     * this record, not actor weapon type10; it is not a type accessor. */
    if(!equipment || !invoke(0xdf814,equipment+4,0,0,0,&record) || !record ||
       (u16(record+4)&31)!=17)return NULL;
    unsigned id=u16(record+6);
    for(unsigned i=0;i<sizeof water_bow_source_equipment/sizeof water_bow_source_equipment[0];i++)
        if(water_bow_source_equipment[i].native_id==id)return &water_bow_source_equipment[i];
    return NULL;
}
static unsigned water_bow_current_arc(uint32_t actor) {
    const WaterBowSourceEquipment *record=water_bow_equipment_source(actor);
    return record?record->arc:~0u;
}
#endif
