#include "legacy_hit_resources.h"
#include "legacy_hit_assets.h"
#include "legacy_stdlib.h"
#include "legacy_string.h"
struct LucentHitResources {GuSegmentHost h;uint32_t manager,res[2],state,error,acquired,ready,gets,releases,busy,uncertain;uint8_t row[56];};
static const uint32_t dti[2]={0x1892448,0x1857810},vt[2]={0x176327c,0x173ebb8};
static const char *paths[2]={"shell\\lucent\\lb030_tail71_hitdata","shell\\lucent\\lb030_tail71_hitsize"};
static int fail(LucentHitResources*s,uint32_t e){s->error=e;s->state=3;return -1;}
static int rd(LucentHitResources*s,uint32_t a,void*p,uint32_t n){
    if(a<4096||a>UINT32_MAX-n||!s->h.read(s->h.context,a,p,n)){fail(s,1);return 0;}return 1;
}
static int word(LucentHitResources*s,uint32_t a,uint32_t*p){return rd(s,a,p,4);}
static int invoke(LucentHitResources*s,uint32_t fn,uint32_t*a,uint32_t n,uint32_t*out){
    if(!s->h.call(s->h.context,fn,a,n,out)){s->uncertain=1;fail(s,2);return 0;}return 1;
}
LS_API LucentHitResources *ls_hitres_open(const GuSegmentHost*h){
    if(!h||h->version!=1||h->busy||!h->read||!h->write||!h->call||h->scratch<4096||
       h->scratch_bytes<128||h->scratch>UINT32_MAX-128||h->base>UINT32_MAX-0x2130000)return NULL;
    LucentHitResources*s=calloc(1,sizeof*s);if(s)s->h=*h;return s;
}
LS_API int ls_hitres_poll(LucentHitResources*s){
    if(!s||s->busy||s->state==3||s->state==4)return -1;
    if(s->state==2)return 1;s->busy=1;int result=-1;uint32_t manager,v,fn,a[4],r;
    if(!word(s,s->h.base+0x2126a64,&manager))goto done;
    if(!manager){result=0;goto done;}
    if(s->manager&&s->manager!=manager){fail(s,3);goto done;}s->manager=manager;
    if(!word(s,manager,&v)||!word(s,v+0x30,&fn))goto done;
    for(unsigned i=0;i<2;i++)if(!(s->acquired&(1u<<i))){
        if(!s->h.write(s->h.context,s->h.scratch,paths[i],(uint32_t)strlen(paths[i])+1)){fail(s,1);goto done;}
        a[0]=manager;a[1]=s->h.base+dti[i];a[2]=s->h.scratch;a[3]=1;
        if(!invoke(s,fn,a,4,&r))goto done;s->gets++;
        if(!r){fail(s,4);goto done;}s->res[i]=r;s->acquired|=1u<<i;
    }
    s->state=1;s->ready=0;
    for(unsigned i=0;i<2;i++){uint8_t flags;
        if(!word(s,s->res[i],&v)||!rd(s,s->res[i]+0x50,&flags,1))goto done;
        if(v!=s->h.base+vt[i]||(flags&0x50)){fail(s,5);goto done;}
        if(flags&1)s->ready|=1u<<i;
    }
    if(s->ready!=3){result=0;goto done;}
    /* Check the exact packaged source-converted bytes AND postloaded table.
     * Readiness bits alone did not protect the earlier visual resource path. */
    for(unsigned i=0;i<2;i++){
        uint32_t file;uint8_t raw[72];
        if(!word(s,s->res[i]+0x64,&file)||!rd(s,file,raw,72))goto done;
        if(memcmp(raw,i?LUCENT_HIT_HTS:LUCENT_HIT_HDS,72)){fail(s,6);goto done;}
    }
    uint32_t table,group,count,entries,shape;uint8_t descriptor[48];
    if(!word(s,s->res[1]+0x68,&table)||!word(s,table,&group)||
       !word(s,group+4,&count)||!word(s,group+8,&entries)||
       !word(s,entries,&shape)||!rd(s,shape,descriptor,48))goto done;
    if(count!=1||memcmp(descriptor,LUCENT_HIT_HTS+24,48)){fail(s,7);goto done;}
    /* Use the actual native typed HDS row accessor, not another parser. */
    if(!word(s,s->res[0],&v)||!word(s,v+0x44,&fn))goto done;
    a[0]=s->res[0];a[1]=0;if(!invoke(s,fn,a,2,&r)||!rd(s,r,s->row,56))goto done;
    if(memcmp(s->row,LUCENT_HIT_HDS+16,56)){fail(s,8);goto done;}
    s->state=2;result=1;
done:s->busy=0;return result;
}
LS_API int ls_hitres_get(LucentHitResources*s,uint32_t*hts,uint8_t row[56]){
    if(!s||s->busy||s->state!=2||!hts||!row)return 0;*hts=s->res[1];memcpy(row,s->row,56);return 1;
}
LS_API int ls_hitres_close(LucentHitResources*s,uint32_t live){
    if(!s)return 1;if(s->busy||s->uncertain||live)return 0;if(s->state==4)return 1;
    uint32_t manager,r;if(s->manager&&(!word(s,s->h.base+0x2126a64,&manager)||manager!=s->manager))return 0;
    s->busy=1;
    for(int i=1;i>=0;i--)if(s->acquired&(1u<<i)){
        if(!invoke(s,s->h.base+0x887660,s->res+i,1,&r)){s->busy=0;return 0;}
        s->res[i]=0;s->acquired&=~(1u<<i);s->releases++;
    }
    s->state=4;s->busy=0;return 1;
}
LS_API int ls_hitres_destroy(LucentHitResources*s){if(!s)return 1;if(s->busy||s->state!=4)return 0;free(s);return 1;}
LS_API int ls_hitres_state(LucentHitResources*s,uint32_t out[6]){
    if(!s||!out||s->busy)return 0;uint32_t v[6]={s->state,s->error,s->acquired,s->ready,s->gets,s->releases};memcpy(out,v,sizeof v);return 1;
}
