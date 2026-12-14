/* Source289CC00 /2899010; retain original row order and unbounded hi=0.
 * Buffers belong to action installation, even when the table is unchanged. */
#ifndef WATER_BOW_COMMANDS_H
#define WATER_BOW_COMMANDS_H
#include <stdbool.h>
#include <stddef.h>
#include "../build/weapon-bow/body/water_bow_body_data.h"
typedef struct {
    uint32_t tokens,previous_tokens,common[3],previous_common[3];
    unsigned magnitude;
    float frame;
} WaterBowCommandInput;
typedef enum {BOW_EXTRA_CLEAR,BOW_EXTRA_ACCEPT,BOW_EXTRA_KEEP_OWNER,BOW_EXTRA_SKIP} WaterBowExtraResult;
typedef WaterBowExtraResult (*WaterBowExtra)(void *,const WaterBowCommand *,unsigned);
static inline bool water_bow_command_common(const WaterBowCommandInput *in,unsigned token) {
    return token<96 && ((in->common[token/32]|in->previous_common[token/32])&(1u<<(token%32)));
}
static inline const WaterBowCommand *water_bow_command_select(uint32_t table,uint8_t *buffered,
        const WaterBowCommandInput *in,WaterBowExtra extra,void *ctx,bool *handled) {
    if(handled)*handled=false;
    for(unsigned i=0;i<sizeof water_bow_commands/sizeof water_bow_commands[0];i++) {
        const WaterBowCommand *c=&water_bow_commands[i];
        if(c->table!=table || (c->hi>0 && in->frame>c->hi) || in->frame<c->lo-c->buffer)continue;
        /*289D074..D08C: a zero buffer window clears prior matches each tick.
         * The cached-condition branch itself is unconditional at289D0C4. */
        if(c->buffer<1)buffered[i]=0;
        unsigned condition=c->condition&0x3fff;bool match=false;
        switch(condition) {
            case 0:match=true;break;
            case 8:match=in->magnitude>=12000;break;
            case 9:match=in->magnitude>=25000;break;
            case 12:match=in->magnitude<12000;break;
            case 22:case 23:case 28:
                match=water_bow_command_common(in,c->token) &&
                    (condition!=23 || in->magnitude>=12000) &&
                    (condition!=28 || in->magnitude<12000);break;
            case 25:case 29:
                match=c->token<32 && ((in->tokens|in->previous_tokens)&(1u<<c->token)) &&
                    (condition!=29 || in->magnitude>=12000);break;
        }
        if(match)buffered[i]=1;
        if(in->frame<c->lo)continue;
        match=match || buffered[i];
        if(!match)continue;
        WaterBowExtraResult result=(c->condition&0x8000)?extra(ctx,c,i):BOW_EXTRA_ACCEPT;
        if(result==BOW_EXTRA_CLEAR){buffered[i]=0;continue;}
        if(result==BOW_EXTRA_SKIP)continue;
        if(handled)*handled=true;
        return result==BOW_EXTRA_KEEP_OWNER?NULL:c;
    }
    return NULL;
}
static inline const WaterBowCommand *water_bow_command_choose(uint32_t table,uint8_t *buffered,
        const WaterBowCommandInput *in,WaterBowExtra extra,void *ctx) {
    return water_bow_command_select(table,buffered,in,extra,ctx,NULL);
}
#endif
