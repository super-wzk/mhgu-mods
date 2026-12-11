/* FU species56 policy slices, PRIVATE source actor bytes only.
 * Init tail09B4E7BC; expiry09B504E8. Expiry is not the explosion attack.
 * The action request is an explicit boundary; registration, AI, collision,
 * visual effects and native GU ownership must be supplied by an adapter. */
#include <stdint.h>
typedef struct {uint32_t requested,major,minor,priority;} YamaBugRequest;
__attribute__((visibility("default"))) void yama_bug_lifetime_init(uint8_t*s,YamaBugRequest*q){
 *q=(YamaBugRequest){1,0,1,0};
 if(s[0x492]&1){s[0x280]=2;*(int16_t*)(s+0x796)=1800;s[0x4b5]=0;q->major=2;q->minor=10;}
 else{s[0x280]=0;*(int16_t*)(s+0x796)=-1;}
}
__attribute__((visibility("default"))) void yama_bug_lifetime_tick(uint8_t*s,YamaBugRequest*q){
 *q=(YamaBugRequest){0};int16_t*t=(int16_t*)(s+0x796);
 if(*t>0)--*t;
 if(!*t&&s[0x298]<3){*q=(YamaBugRequest){1,5,0,2};s[0x4b5]=0;}
}
