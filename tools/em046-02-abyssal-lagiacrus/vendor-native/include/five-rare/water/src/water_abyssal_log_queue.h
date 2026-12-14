/* Same producer/worker separation as WaterFxTrace. The existing ready
 * worker flushes these messages; no file write / host logger in combat. */
static SRWLOCK abyssal_log_lock=SRWLOCK_INIT;
static char abyssal_log_pending[256][1024];
static unsigned abyssal_log_head,abyssal_log_tail,abyssal_log_count;
static unsigned abyssal_log_queued,abyssal_log_dropped;
static void queue_abyssal_log(const char *fmt,...) {
    char line[1024];va_list ap;va_start(ap,fmt);
    vsnprintf(line,sizeof line,fmt,ap);va_end(ap);
    AcquireSRWLockExclusive(&abyssal_log_lock);
    if(abyssal_log_count<256) {
        memcpy(abyssal_log_pending[abyssal_log_tail],line,strlen(line)+1);
        abyssal_log_tail=(abyssal_log_tail+1)%256;abyssal_log_count++;abyssal_log_queued++;
    } else abyssal_log_dropped++;
    ReleaseSRWLockExclusive(&abyssal_log_lock);
}
static void flush_mouth_flight(void);
static void flush_abyssal_log(void) {
    if(!host_log)return;
    flush_mouth_flight();
    for(unsigned i=0;i<256;i++) {
        char line[1024];AcquireSRWLockExclusive(&abyssal_log_lock);
        if(!abyssal_log_count){ReleaseSRWLockExclusive(&abyssal_log_lock);break;}
        memcpy(line,abyssal_log_pending[abyssal_log_head],sizeof line);
        abyssal_log_head=(abyssal_log_head+1)%256;abyssal_log_count--;
        ReleaseSRWLockExclusive(&abyssal_log_lock);
        if(host_log)host_log("%s",line);
    }
}

/* The first twelve flight snapshots were formatted on the game thread.
 * Publish the same bounded samples; the existing worker formats them.
 * These slots are written once and never recycled while a reader uses them. */
typedef struct {
    uint32_t object; float dt,velocity[3],delta[3],remaining;
} MouthFlightLog;
static MouthFlightLog mouth_flight_log[12];
static volatile LONG mouth_flight_published;
static unsigned mouth_flight_flushed;
static inline void queue_mouth_flight(uint32_t object,float dt,const float velocity[3],
                               const float delta[3],float remaining) {
    if(!host_log)return;
    LONG i=mouth_flight_published;if(i>=12)return;
    MouthFlightLog *s=&mouth_flight_log[i];
    s->object=object;s->dt=dt;s->remaining=remaining;
    memcpy(s->velocity,velocity,12);memcpy(s->delta,delta,12);
    InterlockedExchange(&mouth_flight_published,i+1);
}
static void flush_mouth_flight(void) {
    unsigned count=(unsigned)InterlockedCompareExchange(&mouth_flight_published,0,0);
    while(mouth_flight_flushed<count) {
        const MouthFlightLog *s=&mouth_flight_log[mouth_flight_flushed++];
        if(host_log)host_log("[WaterShell] flight object=%08x dt=%.3f velocity=(%.2f,%.2f,%.2f) delta=(%.2f,%.2f,%.2f) remaining=%.2f deferred=1\n",
            s->object,s->dt,s->velocity[0],s->velocity[1],s->velocity[2],
            s->delta[0],s->delta[1],s->delta[2],s->remaining);
    }
}
