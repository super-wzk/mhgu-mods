#include "legacy_math.h"
#include "legacy_string.h"
#include "legacy_gu_segment.h"
LS_API int ls_segment_at_manager(GuSegmentHost *h,uint32_t manager,const GuSegmentQuery *q,GuSegmentResult *out){
    if(!h||!q||!out||h->version!=1||!h->read||!h->write||!h->call||h->busy||
       h->base>0xfd000000u||h->scratch<4096||(h->scratch&15)||
       h->scratch_bytes<128||h->scratch>0xffffff80u||q->area>=32||!q->mask||
       manager<4096||(manager&3))return 0;
    for(unsigned i=0;i<3;i++)if(!isfinite(q->start[i])||!isfinite(q->end[i]))return 0;
    uint32_t r=0;
    uint8_t input[128]={0};
    memcpy(input,q->start,12);memcpy(input+16,q->end,12);
    GuSegmentResult next={0};
    uint32_t args[8]={manager,h->scratch,h->scratch+16,q->area,
                     h->scratch+32,h->scratch+48,q->mask,q->flags};
    h->busy=1;
    int ok=h->write(h->context,h->scratch,input,sizeof input)&&
           h->call(h->context,h->base+0x1838fc,args,8,&r);
    if(ok&&r){
        ok=h->read(h->context,args[4],next.point,sizeof next.point)&&
           h->read(h->context,args[5],next.info,sizeof next.info);
        for(unsigned i=0;i<4;i++)if(!isfinite(next.point[i]))ok=0;
    }
    h->busy=0;
    if(!ok)return 0;
    next.object_mask=r;*out=next;return 1;
}
LS_API int ls_segment(GuSegmentHost *h,const GuSegmentQuery *q,GuSegmentResult *out){
    uint32_t manager=0;
    if(!h||h->version!=1||h->busy||!h->read||h->base>0xfd000000u||
       !h->read(h->context,h->base+0x21270e0,&manager,4))return 0;
    return ls_segment_at_manager(h,manager,q,out);
}
