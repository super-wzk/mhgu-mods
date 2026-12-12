/* NRO arm_call_tramp reads exactly 16 words starting at frame.r[13],
 * copies them into its own ABI frame and calls frame.pc synchronously.
 * No writes below a caller's SP and no per-address lookup pool. A nested
 * GU callback owns a separate frame, including all floating arguments. */
static uint32_t guest_call(void *context,uint32_t rva,const uint32_t *args,
    uint32_t n,const float *fp,uint32_t nf,uint32_t *result) {
    (void)context;
    Cpu frame={0};
    _Alignas(16) uint32_t spill[16]={0};
    if(!rva || n>20 || nf>16 || !result)return 0;
    for(unsigned i=0;i<n;i++){
        if(i<4)frame.r[i]=args[i];
        else spill[i-4]=args[i];
    }
    if(nf)memcpy(frame.simd,fp,nf*4);
    frame.r[13]=(uintptr_t)spill;
    frame.pc=MAIN+rva;
    bool nested=in_call;in_call=true;
    runtime_dispatch(&frame);
    in_call=nested;
    *result=frame.r[0];
    return 1;
}
