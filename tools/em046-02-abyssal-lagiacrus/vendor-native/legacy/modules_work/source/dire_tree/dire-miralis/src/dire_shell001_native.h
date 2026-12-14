/* Existing GU request constructor/factory and shell-owned attack slots.
 * Caller must scope the native4A1C84 resource override BEFORE virtual13C.
 * This adapter never writes the global class231 resource table. */
#ifndef DIRE_SHELL001_NATIVE_H
#define DIRE_SHELL001_NATIVE_H
#include "dire_shell001.h"
#include "dire_combat_native.h"
typedef struct {
    DireCombatNative *native;unsigned manager,owner,root,pending;
    DireShell001Launch pending_launch;
    DireShell005 pending_projectile;
    DireShell054Launch pending_meteor;
    unsigned pending_family;
    float pending_scale;
} DireShell001Factory;
static inline bool dire_shell001_native_arm(DireCombatNative *h,unsigned shell,unsigned kind,unsigned serial) {
    unsigned row=dire_shell001_row(kind);
    if(row==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={shell,0,row,UINT32_MAX,dire_shell001_hit_flags(kind),2,serial&65535},result;float scale=1;
    return h->call(h->context,0x4a2790,args,7,&scale,1,&result);
}
static inline bool dire_shell005_native_arm(DireCombatNative *h,unsigned shell,unsigned kind,unsigned serial) {
    unsigned row=dire_shell005_row(kind);
    if(row==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={shell,0,row,UINT32_MAX,0x1f,2,serial&65535},result;float scale=1;
    return h->call(h->context,0x4a2790,args,7,&scale,1,&result);
}
static inline bool dire_shell001_native_binding(DireShell001Factory *h,unsigned request,unsigned *resource) {
    if(!h->pending || request!=h->pending)return dmcap_false(__FILE__,__func__,__LINE__);
    *resource=h->root;return true;
}
/* Native Base01 request64B has no source area field. Its synchronous virtual13C
 * interceptor must take the original descriptor here before factory returns;
 * reading owner/current map instead would discard the parent's launch area. */
static inline bool dire_shell001_native_descriptor(DireShell001Factory *h,unsigned request,DireShell001Launch *launch) {
    if(!h->pending || request!=h->pending)return dmcap_false(__FILE__,__func__,__LINE__);
    *launch=h->pending_launch;return true;
}
/* Shared synchronous factory bridge: pending exists only around THIS native
 * factory invocation. Native constructor supplies vtable, owner defaults,
 * zero angles and FFFF serial; class231 uses64B Base01, not48B Base00. */
static inline bool dire_shell_native_submit(DireShell001Factory *h,const DireShell001Launch *launch,
                                          unsigned source_family,unsigned *object) {
    unsigned variant=dire_shell_carrier_row(source_family,launch->kind);
    if(variant==UINT32_MAX || launch->owner!=h->owner || !h->root || h->pending)return dmcap_false(__FILE__,__func__,__LINE__);
    DireCombatNative *n=h->native;unsigned request=0;
    if(!n->call(n->context,0x3fae68,NULL,0,NULL,0,&request))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned family=231;uint16_t serial=(uint16_t)launch->serial;
    if(!n->write(n->context,request+4,&family,4) || !n->write(n->context,request+8,&variant,4) ||
       !n->write(n->context,request+12,&launch->owner,4) || !n->write(n->context,request+16,launch->position,12) ||
       !n->write(n->context,request+60,&serial,2))return dmcap_false(__FILE__,__func__,__LINE__);
    h->pending_launch=*launch;h->pending_launch.serial&=65535;
    h->pending_family=source_family;
    h->pending=request;unsigned args[]={h->manager,request,0};
    bool ok=n->call(n->context,0x48c4f0,args,3,NULL,0,object);
    h->pending=0;h->pending_launch=(DireShell001Launch){0};
    h->pending_family=0;h->pending_projectile=(DireShell005){0};
    h->pending_meteor=(DireShell054Launch){0};
    h->pending_scale=0;
    return ok;
}
static inline bool dire_shell001_native_submit(DireShell001Factory *h,const DireShell001Launch *launch,unsigned *object) {
    return dire_shell_native_submit(h,launch,1,object);
}
typedef struct {
    DireShell001Factory *factory;void *context;DireShell054OperationCall next;
    unsigned area,serial,last_object;
} DireShell001NativeChildren;
/* Engine operation adapter:054 contact -> original001 descriptor -> real
 * request constructor/factory. Non-child events retain their original host.
 * The caller installs scoped bind/init/update handlers before using this. */
static inline bool dire_shell054_native_children_call(void *context,DireShell054Command *command) {
    DireShell001NativeChildren *h=context;
    if(command->op!=DS054_CHILD)return h->next(h->context,command);
    DireShell001Launch launch={h->factory->owner,command->arg,h->area,h->serial&65535,{0,0,0}};
    for(unsigned i=0;i<3;i++)launch.position[i]=command->point[i];
    h->last_object=0;
    return dire_shell001_native_submit(h->factory,&launch,&h->last_object);
}
#endif
