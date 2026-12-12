/* Opt-in developer package only. Bind loaded native BDD, never manufacture a
 * resource object, edit its allocation, or replace its reference count.
 * Body damage adapter bypasses host per-part processing while bound; original
 * HP/status/death processing remains outside that loop.
 */
#include "body_resource.h"
#include "body_adapter.h"
#define BF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
ShenBodyResource shen_body_resource;
static int unavailable(void *obj,unsigned status) {
    if(shen_body_resource.owner==(unsigned)obj)shen_body_resource_release(obj);
    shen_body_resource.status=status;
    return 0;
}

void shen_body_resource_release(void *obj) {
    ShenBodyResource *s=&shen_body_resource;
    if(!s->owner || s->owner!=(unsigned)obj)return;
    /* The current owner is still alive at handback/destructor entry. Restore
     * only our seven pointers and only while the physical record matches. */
    if(BF(unsigned,obj,0x1428)==s->record)
        for(unsigned i=0;i<7;i++)
            if(BF(unsigned,s->record,0x418+4*i)==(unsigned)shen_body_meat_row(i))
                BF(unsigned,s->record,0x418+4*i)=s->saved[i];
    shen_body_reset(&shen_body_binding,(unsigned)obj);
    s->owner=s->record=s->resource=s->rows=s->camera=0;
    for(unsigned i=0;i<7;i++)s->saved[i]=0;
    s->restores++;s->status=0;
}

int shen_body_resource_apply(unsigned main,void *obj) {
    ShenBodyResource *s=&shen_body_resource;
    if(!obj || (s->owner && s->owner!=(unsigned)obj))return 0;
    unsigned resource=BF(unsigned,obj,0x75cc),record=BF(unsigned,obj,0x1428);
    if(!resource || !record)return unavailable(obj,0);
    if(BF(unsigned,resource,0)!=main+0x1732d3c)return unavailable(obj,0);
    unsigned header=BF(unsigned,resource,0x64);
    if(!header || BF(unsigned,header,0)!=0x444442 ||
       BF(unsigned,header,4)!=0x20110219 || BF(unsigned,header,8)!=51)return unavailable(obj,0);
    unsigned rows=((unsigned (*)(void *))(main+0x710b0))(obj);
    if(rows!=header+16 || BF(unsigned short,rows,51*44)!=65535)return unavailable(obj,2);
    unsigned camera=BF(unsigned,obj,0x75d0);
    /* Keep the existing independent camera BDD; do not silently fall back to
     * the much larger new hurt/push volumes. Its geometry remains unported. */
    if(!camera || camera==resource || !((unsigned (*)(void *))(main+0x710d0))(obj)){
        return unavailable(obj,3);
    }
    if(s->owner && s->record!=record)return unavailable(obj,4);
    /* A native reset may have refreshed some row pointers. Remember those
     * current native values, but never save our own pointers as the baseline. */
    for(unsigned i=0;i<7;i++)
        if(!BF(unsigned,record,0x418+4*i))return unavailable(obj,5);
    /* Loaded BDD rows are static. A new resource or binding needs the full
     * check. Native meat pointers can reset on the same binding. */
    if(s->resource!=resource || shen_body_binding.owner!=(unsigned)obj ||
       shen_body_binding.rows!=rows) {
        if(!shen_body_bind(&shen_body_binding,(unsigned)obj,(void *)rows,51))
            return unavailable(obj,6);
    }
    if(!s->owner)s->attaches++;
    s->owner=(unsigned)obj;s->record=record;s->resource=resource;s->rows=rows;s->camera=camera;
    for(unsigned i=0;i<7;i++) {
        unsigned own=(unsigned)shen_body_meat_row(i);
        unsigned current=BF(unsigned,record,0x418+4*i);
        if(current!=own){s->saved[i]=current;BF(unsigned,record,0x418+4*i)=own;}
    }
    /* Row7 is untouched; none of the new BDD records refers to it. */
    s->refreshes++;s->status=1;
    return 1;
}
