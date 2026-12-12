/* FU09ACC170,09AD2918 and09D1AB2C. Values from species58+12E.
 * Quantities are native tranquilizer buildup units, never HP damage.
 * Grounded non-capturable58 clears the pending bit without event5
 * (09AC81EC..8220); airborne mode2 produces event5 before that gate.
 */
#include <stdint.h>
typedef struct {
 int16_t threshold,amount,timer;
 uint8_t pending,count,cap;
} YamaTranq92Control;
static void tranq92_add(YamaTranq92Control*s,int amount){
 if(!amount||s->threshold<=0)return;
 if(!s->pending){s->amount=(int16_t)(s->amount+amount);s->timer=300;}
 if(s->amount>=s->threshold)s->pending=1;
}
static void tranq92_decay(YamaTranq92Control*s){
 if(s->pending||!s->amount)return;
 if(--s->timer<=0){s->timer=300;s->amount=(int16_t)(s->amount-5);
  if(s->amount<=0)s->amount=s->timer=0;
 }
}
static unsigned tranq92_event(YamaTranq92Control*s,unsigned mode){
 if(!s->pending)return 0;
 if(mode==2)return 5;
 s->pending=0;return 0;
}
static void tranq92_consume(YamaTranq92Control*s,unsigned minor){
 if(minor==14&&s->count<s->cap){s->count++;s->threshold=(int16_t)(s->threshold+80);}
 s->amount=s->timer=s->pending=0;
}
