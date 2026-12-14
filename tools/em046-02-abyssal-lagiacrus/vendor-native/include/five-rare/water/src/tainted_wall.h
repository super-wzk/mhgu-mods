/* JP96 28A2450: preserve the source action's wall exclusion bits.
 * Common swim/entry/exit handlers set40/C0/180 (28C7078,28C72D8,
 * 28C7840,28C7990,28C80D8,28C8518,28C86A4,28C8AC0,28C8EF0,
 * 28C9108,28C92CC). Their nonzero action group selects1C2.
 * Land idle0:0 and roll0:15 select142. Water evade0:123 selects1C2;
 * vertical evade0:102 clears100, selectingC2. */
static unsigned tainted_common_wall_mask(bool swimming,unsigned group,
                                       unsigned slot,bool evading,unsigned clip) {
    if(swimming)return evading && clip==3?0xc2:0x1c2;
    return group==1 && (slot==0 || slot==6)?0x142:0x1c2;
}
