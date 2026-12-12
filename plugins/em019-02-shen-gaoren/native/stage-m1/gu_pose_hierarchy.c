/* Restricted native hierarchy adapter. Include after gu_pose_consumer.c.
 * Native local pose -> object transform -> parent/child bone matrices.
 * Does NOT load a model, advance clocks, move an entity, or run collision/AI.
 * Supports the observed scale mode/base enemy callbacks, not arbitrary modes.
 */
static int shen_gu_hierarchy_valid(void *workspace,PoseU32 main_base) {
    PoseU32 count=POSE_FIELD(PoseU32,workspace,0x490);
    unsigned char *bones=(unsigned char *)POSE_FIELD(PoseU32,workspace,0x494);
    unsigned char *order=(unsigned char *)POSE_FIELD(PoseU32,workspace,0x49c);
    /* Support the observed native scale path and base enemy joint controller.
     * Other hierarchy modes, foreign callbacks and mixed channels stay outside
     * this adapter. Original 94E250 performs the callbacks; never erase them. */
    if(SHEN_BAD(workspace,POSE_FIELD(PoseU32,workspace,0x30),201)
       /* Bit29: cache ready; bit24: callbacks; bit6: native scaled pose.
        * 951954 -> 955C84 and 94E2A4's bit6 branch are preserved together. */
       || SHEN_BAD(workspace,(POSE_FIELD(PoseU32,workspace,0x4a8)&~0x21000045u),202)
       || SHEN_BAD(workspace,(POSE_FIELD(unsigned short,workspace,0x4b6)&0x100),203)
       || SHEN_BAD(workspace,POSE_FIELD(float,workspace,0x4f4)!=0,204)
       || SHEN_BAD(workspace,POSE_FIELD(float,workspace,0x510)!=0,205)
       || SHEN_BAD(workspace,POSE_FIELD(unsigned char,workspace,0xf49),206)
       || SHEN_BAD(workspace,POSE_FIELD(unsigned char,workspace,0xfbe),207)
       || SHEN_BAD(workspace,!count || count>255 || !bones || !order,208))return 0;
    volatile unsigned char seen[256];
    for(PoseU32 i=0;i<256;i++)seen[i]=0;
    for(PoseU32 i=0;i<count;i++) {
        unsigned index=order[i];
        if(index>=count || seen[index]) {
            shen_diag_snapshot(workspace,2,209,index,0,0,0);return 0;
        }
        unsigned char *bone=bones+index*0xa0;
        unsigned parent=bone[0x91];
        PoseU32 callback=POSE_FIELD(PoseU32,bone,4);
        unsigned code=(bone[0x90]&~1u)?210:0;
        if(!code && callback) {
            if(!(POSE_FIELD(PoseU32,workspace,0x4a8)&0x01000000u))code=211;
            else {
                PoseU32 vt=POSE_FIELD(PoseU32,callback,0);
                if(!vt || POSE_FIELD(PoseU32,vt,0x18)!=main_base+0xab1a0u)code=211;
            }
        }
        if(!code && parent!=255 && (parent>=count || !seen[parent]))code=212;
        if(code) {
            shen_diag_snapshot(workspace,2,code,index,parent,bone[0x90],POSE_FIELD(PoseU32,bone,4));return 0;
        }
        seen[index]=1;
    }
    return 1;
}
int shen_gu_pose_hierarchy(void *workspace, PoseU32 main_base,
                           const FuPoseClock *clock, float ticks_per_frame,
                           GuPoseReceipt *receipt) {
    if(!shen_gu_hierarchy_valid(workspace,main_base))return 0;
    if(!shen_gu_pose_consume(workspace,main_base,clock,ticks_per_frame,receipt))return 0;
    ((void (*)(void *))(main_base+0x94e224))(workspace);
    ((void (*)(void *))(main_base+0x94e250))(workspace);
    return 1;
}
