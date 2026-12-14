static char *tainted_sun_rewrite(const char *src,unsigned *kind){
    const char *names[]={"void hdr_guarded_main()","void hdr_game_main()","void main()"};
    const char *fn=NULL;
    for(unsigned i=0;i<3 && !fn;i++)fn=strstr(src,names[i]);
    if(!fn)return NULL;
    const char *begin=strchr(fn,'{'),*end=begin;
    if(!begin)return NULL;
    unsigned depth=0;
    do {if(*end=='{')depth++;else if(*end=='}')depth--;end++;}while(*end && depth);
    if(depth)return NULL;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(const char *p=begin;p<end;p++)hash=(hash^(unsigned char)*p)*UINT64_C(0x100000001b3);
    for(unsigned i=0;i<sizeof tainted_sun_programs/sizeof tainted_sun_programs[0];i++){
        if(hash!=tainted_sun_programs[i].hash)continue;
        char define[40];snprintf(define,sizeof define,"#define SUN_CB %s\n",tainted_sun_programs[i].cb);
        size_t n=strlen(src),nd=strlen(tainted_sun_decl),nc=strlen(tainted_sun_code),nf=strlen(define);
        size_t head=(size_t)(fn-src),mid=(size_t)(begin+1-fn);
        char *out=malloc(n+nd+nc+nf+1);if(!out)return NULL;
        memcpy(out,src,head);memcpy(out+head,define,nf);memcpy(out+head+nf,tainted_sun_decl,nd);
        memcpy(out+head+nf+nd,fn,mid);memcpy(out+head+nf+nd+mid,tainted_sun_code,nc);
        memcpy(out+head+nf+nd+mid+nc,begin+1,n-(size_t)(begin+1-src)+1);
        *kind=i;return out;
    }
    return NULL;
}
