/* Bounded observation only. Never changes object fields, checks or outcomes.
 * Capture the first rejected predicate before restoration/native fallback.
 * Raw float bits are retained; the external reader performs decoding. */
#ifndef SHEN_MOTION_DIAGNOSTIC_H
#define SHEN_MOTION_DIAGNOSTIC_H
#define SD_U(o,n) (*(volatile unsigned *)((unsigned char *)(o)+(n)))
typedef struct {
    unsigned stage, code, bone_index, parent, bone_flags, callback;
    unsigned object[39], channels[4][16];
} ShenMotionSnapshot;
typedef struct {
    unsigned version, generation, count, failed;
    unsigned context[16];
    ShenMotionSnapshot history[8], failure;
} ShenMotionDiagnostic;
volatile ShenMotionDiagnostic shen_m1_diagnostic;
static inline void shen_diag_snapshot(void *obj, unsigned stage, unsigned code,
                                     unsigned index, unsigned parent, unsigned flags, unsigned callback) {
    if(shen_m1_diagnostic.failed || !obj)return;
    unsigned n=shen_m1_diagnostic.count;
    if(!code && n>=8)return;
    volatile ShenMotionSnapshot *s=code?&shen_m1_diagnostic.failure:&shen_m1_diagnostic.history[n];
    static const unsigned offsets[32]={0x30,0xf0,0x490,0x494,0x498,0x49c,0x4a4,0x4a8,
        0x4ac,0x13a8,0x13c0,0x1428,0x73e0,0x1c,0x40,0x44,0x48,0x50,0x54,0x58,
        0x60,0x64,0x68,0x4b0,0x4c0,0x4c4,0x4cc,0x4d0,0x4e0,0x4e4,0x4e8,0x4ec};
    static const unsigned channel_offsets[16]={0x4b4,0x4b8,0x4bc,0x4c8,0x4f0,0x4f4,
        0x4f8,0x4fc,0x500,0x504,0x50c,0x510,0x514,0x518,0x5e0,0x5e4};
    s->stage=stage;s->code=code;s->bone_index=index;s->parent=parent;s->bone_flags=flags;s->callback=callback;
    for(unsigned i=0;i<32;i++)s->object[i]=SD_U(obj,offsets[i]);
    s->object[32]=*((volatile unsigned char *)obj+0xf49);
    s->object[33]=*((volatile unsigned char *)obj+0xfbe);
    unsigned rec=SD_U(obj,0x1428);
    s->object[34]=rec?SD_U(rec,0x370):0;s->object[35]=rec?SD_U(rec,0x54):0;
    for(unsigned i=0;i<3;i++)s->object[36+i]=rec?SD_U(rec,0x40+4*i):0;
    unsigned count=SD_U(obj,0x4a4);if(count>4)count=4;
    for(unsigned c=0;c<4;c++)for(unsigned j=0;j<16;j++)
        s->channels[c][j]=c<count?SD_U(obj,channel_offsets[j]+c*0x140):0;
    if(code)shen_m1_diagnostic.failed=code;else shen_m1_diagnostic.count=n+1;
}
static inline int shen_diag_bad(void *obj,unsigned code) {
    shen_diag_snapshot(obj,code/100,code,~0u,0,0,0);return 1;
}
static inline void shen_diag_mark(void *obj,unsigned stage) {
    shen_diag_snapshot(obj,stage,0,~0u,0,0,0);
}
#define SHEN_BAD(obj,condition,code) ((condition)?shen_diag_bad((obj),(code)):0)
#endif
