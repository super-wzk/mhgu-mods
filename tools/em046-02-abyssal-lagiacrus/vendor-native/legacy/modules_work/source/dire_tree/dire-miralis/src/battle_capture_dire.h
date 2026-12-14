
/* False returns include normal predicate misses. Only the blocked/error
 * consumer flushes this bounded history; entries alone are not failures. */
static void (*dmcap_log)(const char *,...);
typedef struct {const char *file,*function;unsigned line;} DmCapEntry;
static _Thread_local DmCapEntry dmcap_ring[64];
static _Thread_local unsigned dmcap_cursor;
static bool dmcap_false(const char *file,const char *function,unsigned line) {
    if(dmcap_log){dmcap_ring[dmcap_cursor%64]=(DmCapEntry){file,function,line};dmcap_cursor++;}
    return false;
}
static void dmcap_dump(void) {
    if(!dmcap_log)return;
    unsigned first=dmcap_cursor>64?dmcap_cursor-64:0;
    for(unsigned i=first;i<dmcap_cursor;i++) {
        DmCapEntry *e=dmcap_ring+i%64;
        dmcap_log("[DireFailureTrail] sequence=%u file=%s function=%s line=%u\n",i,e->file,e->function,e->line);
    }
}
