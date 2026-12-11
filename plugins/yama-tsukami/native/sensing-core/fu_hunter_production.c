/* FU task09AD2C18 parameter selection and 09AD2EC0 priority update.
 * Player services are explicit inputs, never FU offsets applied to GU.
 * Table rows are extracted at build time from species55's original pointer.
 * No assumption that a call equals a display frame or a fixed number of ms. */
#include "fu_hunter_priority.c"
typedef struct {
    unsigned category, skill16, skill15, player_species, monster_species;
    unsigned service_88d27f4, service_9ad2df0;
} FuPriorityCategory;
unsigned shen_hunter_priority_category(const FuPriorityCategory *in) {
    unsigned c=(unsigned char)in->category;
    if(c==1) {
        if((unsigned char)in->skill16==1 ||
           ((unsigned char)in->player_species==12 && (unsigned char)in->monster_species==79))return (c+8)&255u;
        if((unsigned char)in->service_88d27f4==1)return 18;
    } else if(c>=3 && c<=6) {
        if((unsigned char)in->skill16==1 ||
           ((unsigned char)in->player_species==12 && (unsigned char)in->monster_species==79))return (c+7)&255u;
        if((unsigned char)in->skill15==1 && !(unsigned char)in->service_9ad2df0)return (c+11)&255u;
    }
    return c;
}
typedef struct {int increment,cap;} FuPriorityParameter;
typedef struct {
    unsigned present,flags,stage,action,status1138,status10000;
} FuPriorityPlayer;
typedef struct {
    unsigned stage,selected,target_kind,near_mask,field542,mask,species,map;
    int priority[4],timer[4],decay[4],table_timer;
    FuPriorityParameter category2,category8;
    FuPriorityPlayer players[4];
} FuPriorityUpdate;
static int priority_decrease(int value,int decrement) {
    return value>decrement?(int)((unsigned)value-(unsigned)decrement):0;
}
static void priority_event(FuPriorityUpdate *s,unsigned i,FuPriorityParameter p) {
    FuPriorityPlayer *h=&s->players[i];
    FuHunterPriorityInput in={h->present,h->flags,h->action,s->stage,h->stage,i,s->mask,
        s->priority[i],p.increment,p.cap,s->timer[i],s->table_timer};
    FuHunterPriorityOutput out;shen_hunter_priority_add(&in,&out);
    s->priority[i]=out.priority;s->timer[i]=out.timer;s->mask=out.mask;
}
void shen_hunter_priority_update(FuPriorityUpdate *s) {
    unsigned selected=(unsigned char)s->selected;
    if(selected<4 && (unsigned char)s->target_kind==1) {
        const FuPriorityPlayer *h=&s->players[selected];
        if(h->present) {
            unsigned same=(unsigned short)s->stage==(unsigned short)h->stage && (h->flags&1u);
            s->priority[selected]=priority_decrease(s->priority[selected],s->decay[same?0:2]);
        }
    }
    for(unsigned i=0;i<4;i++) {
        const FuPriorityPlayer *h=&s->players[i];
        if(!h->present || !(h->flags&1u))continue;
        unsigned same=(unsigned short)s->stage==(unsigned short)h->stage;
        if(!((s->near_mask&(1u<<i)) && (s->priority[i]<30000 || (unsigned char)s->field542==i)))
            s->priority[i]=priority_decrease(s->priority[i],s->decay[same?1:3]);
        if((unsigned short)h->status1138 && !(s->map==12 &&
            (s->species==54 || s->species==60 || s->species==64 || s->species==65)))
            priority_event(s,i,s->category2);
        if(h->status10000 && same) {
            priority_event(s,i,s->category8);
            /* This write depends on the parameter increment, even if the add
             * itself was rejected by the player's action or strict cap. */
            if(s->category8.increment) {
                s->mask=(unsigned char)(s->mask|(1u<<i));s->timer[i]=(short)s->table_timer;
            }
        }
    }
}
