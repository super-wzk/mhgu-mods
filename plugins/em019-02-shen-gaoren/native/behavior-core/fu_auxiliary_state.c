/* FU em55 auxiliary record boundary, not a GU interactive-object implementation.
 * Original manager allocation, player modifiers and weighted result selection
 * remain services. No fabricated object ID, host effect or entity-Y update. */
typedef unsigned int AuxU32;
typedef struct { int category; AuxU32 manager_flags; int remaining; AuxU32 stage; } FuAuxInput;
typedef struct { float radius; AuxU32 descriptor,count,kind,stage,flag,extra; } FuAuxDescriptor;
void shen_aux_descriptor(const FuAuxInput *in,FuAuxDescriptor *out) {
    int category=(in->manager_flags&0x00400000u)?6:(int)(signed char)in->category;
    out->radius=460.f;
    out->descriptor=category==5?0x423u:category==4?0x410u:category==2?0x3f3u:0x407u;
    out->count=(unsigned short)(short)(signed char)in->remaining;
    out->kind=2;out->stage=(unsigned short)in->stage;out->flag=1;out->extra=0;
}
typedef struct { int index,remaining; } FuAuxState;
/* Called after the actual manager query. Removal must be consumed by the
 * adapter; this function does not pretend to remove a GU engine object. */
int shen_aux_observe(FuAuxState *s,AuxU32 manager_count) {
    if(s->index==-1)return 0;
    s->remaining=(int)(signed char)manager_count;
    if(s->remaining>0)return 0;
    s->index=-1;return 1;
}
/* Player input tail 09AA73AC..748C after the original spatial query.
 * Returns the requested player action ID, 0 when this tail requests none.
 * 'mode' retains its raw caller value; no guessed button/posture name.
 * This is not the preceding input logic, action execution or item award. */
AuxU32 shen_aux_player_request(AuxU32 mode,AuxU32 player_flags,AuxU32 kind) {
    mode&=255u;kind&=65535u;
    if(mode==2 || kind==65535u || (player_flags&0x100u))return 0;
    if(mode==0)return kind==2?0x4au:0x7cu;
    return kind==2?0x60u:0x7du;
}
/* Original off-area branch 09C3EF18..EF88. Same-area ground query is required
 * and intentionally not replaced by the off-area table fallback. */
typedef struct { AuxU32 stage,loaded_stage,species,kind,flags;float table18,table1c; } FuEnvInput;
typedef struct { AuxU32 flags,attributes,secondary;float height;int result; } FuEnvOutput;
int shen_environment_off_area(const FuEnvInput *in,FuEnvOutput *out) {
    if((unsigned short)in->stage==(unsigned short)in->loaded_stage)return 0;
    out->flags=in->flags&~0x60u;out->attributes=0;out->secondary=0;
    out->height=((unsigned char)in->kind==1 &&
        ((unsigned char)in->species==0x15 || (unsigned char)in->species==0x2e))?in->table1c:in->table18;
    out->result=-1;return 1;
}
