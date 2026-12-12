/* FU em55 main5 sub0/sub1, ULUS 09D1D430/09D1D598.
 * Ordered service requests. The adapter MUST implement or explicitly reject
 * each service; emitting a request is not proof of GU death/results.
 * step99 is source cleanup/reset (HP=0x3415), not normal corpse completion.
 * No host AI, clock, damage or lifecycle state is changed here.
 */
typedef struct {
    unsigned step,pose,flags;
    int timer,hp;
    unsigned status;
} FuDeath;
enum { FD_DISABLE=1,FD_PLAY,FD_REGISTER,FD_CAMERA,FD_CARVE_CREATE,
       FD_CARVE_UPDATE,FD_CARVE_REMOVE,FD_FINISH };
typedef struct {unsigned kind,a,b,c;} FuDeathCall;
typedef struct {unsigned count,supported;FuDeathCall calls[5];} FuDeathOutput;
static void death_emit(FuDeathOutput *o,unsigned k,unsigned a,unsigned b,unsigned c) {
    o->calls[o->count++]=(FuDeathCall){k,a,b,c};
}
void shen_fu_death(FuDeath *s,unsigned play_flags,unsigned sub,FuDeathOutput *o) {
    o->count=0;o->supported=sub<=1;
    if(!o->supported)return;
    s->status=5;death_emit(o,FD_DISABLE,0,0,0);
    if(s->step==0) {
        s->step=1;
        if(sub==0) {
            death_emit(o,FD_PLAY,25,0,0);
            s->timer=0;s->flags&=~2u;s->pose=1;
        } else {
            s->pose=0;death_emit(o,FD_PLAY,59,0,0);
        }
        death_emit(o,FD_REGISTER,0,0,0);death_emit(o,FD_CAMERA,0,0,0);
    } else if(s->step==1 && sub==0) {
        if(!(play_flags&1u)) {s->step=2;death_emit(o,FD_PLAY,59,0,200);}
    } else if(s->step==(sub==0?2u:1u)) {
        if(!(play_flags&1u)) {
            s->step++;s->pose=3;death_emit(o,FD_CARVE_CREATE,0,0,0);s->flags&=~1u;
        }
    } else if(s->step==(sub==0?3u:2u)) {
        death_emit(o,FD_CARVE_UPDATE,0,0,0);
    } else if(s->step==99) {
        s->step=100;
        /* The two original branches write HP on different sides of cleanup.
         * Record this ordering as an event argument for a live adapter. */
        if(sub==1)s->hp=0x3415;
        death_emit(o,FD_CARVE_REMOVE,sub==1,0,0);
        if(sub==0)s->hp=0x3415;
        death_emit(o,FD_FINISH,0,0,0);
    }
}
