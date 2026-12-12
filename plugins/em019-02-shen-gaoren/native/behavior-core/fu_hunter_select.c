/* FU task 09ABA4B0 (opcode 53), pure translation for developer validation.
 * Registry lookup is supplied as four records. This does not produce the
 * candidate mask, priority, or distance cache and does not set navigation.
 * +554 is signed priority, not proven raw damage. +658 is cached 3D distance
 * to the point returned by 09ABA0C8 (writer 09ACCBF8).
 * Player +4 bit0 is an eligibility flag; no weapon-state meaning assumed. */
typedef unsigned int HunterU32;
typedef struct {
    HunterU32 present, stage, flags;
    int priority;
    float cached_distance;
} FuHunterCandidate;
typedef struct {
    HunterU32 candidate_mask, stage, sequence;
    FuHunterCandidate hunters[4];
} FuHunterSelection;

HunterU32 shen_hunter_select(const FuHunterSelection *in) {
    HunterU32 eligible[4], count=0, i, pass, chosen, n;
    if (!(in->candidate_mask & 255u)) return 255;
    for(i=0;i<4;i++) {
        const FuHunterCandidate *h=&in->hunters[i];
        if(h->present && (in->candidate_mask & (1u<<i)) &&
           (unsigned short)h->stage==(unsigned short)in->stage && (h->flags&1u))
            eligible[count++]=i;
    }
    if(!count)return 255;
    for(pass=0;pass<2;pass++) {
        int threshold=pass?30000:50000;
        chosen=255;
        for(i=0;i<count;i++) {
            HunterU32 slot=eligible[i];
            if(in->hunters[slot].priority<threshold)continue;
            if(chosen==255 || in->hunters[chosen].cached_distance<in->hunters[slot].cached_distance)
                chosen=slot;
        }
        if(chosen!=255)return chosen;
    }
    chosen=eligible[0];
    if(count==1)return chosen;
    {
        int zero_first=in->hunters[chosen].priority==0;
        for(i=1;i<count;i++) {
            HunterU32 slot=eligible[i];
            if(in->hunters[chosen].priority<in->hunters[slot].priority) {
                chosen=slot;zero_first=0;
            }
        }
        /* The source tests zero_first, NOT whether all priorities are zero. */
        if(!zero_first)return chosen;
    }
    n=(unsigned short)in->sequence;
    /* Constant divisors avoid a freestanding ARM division runtime dependency. */
    return eligible[count==2?n%2u:count==3?n%3u:n%4u];
}
