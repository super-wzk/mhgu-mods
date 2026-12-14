/* JP96 pixel-package programs 515/634: the authored corrector is a packed
 * six-stage TEV program, not GU's unbounded floating-point matrix.
 * Tag only the draw-owned matrix copy. No material or filter field is used
 * for metadata; the native matrix shader never reads its fourth column. */
static _Thread_local uint32_t tainted_corrector_context;
static bool tainted_corrector_source(uint32_t p){
    if(env_u32(p+0x34)!=26000)return false;
    for(unsigned i=0;i<16;i++){
        uint32_t slot=p+0x50+0x40*i;
        if(i>=2){if(env_u32(slot))return false;continue;}
        if(env_u32(slot)!=1 || env_u32(slot+4)!=(i?5u:2u))return false;
        for(unsigned j=0;j<3;j++)if(env_f32(slot+0x10+4*j)!=(i?.55f:.52f))return false;
    }
    return env_f32(p+0x850)==1.f && env_f32(p+0x854)==1.f && env_f32(p+0x858)==1.f;
}
static void tainted_corrector_draw(Cpu *c){
    uint32_t previous=tainted_corrector_context;
    tainted_corrector_context=env_private() && tainted_corrector_source(c->r[0])?c->r[1]:0;
    original(c,MAIN+0x8c7058);
    tainted_corrector_context=previous;
}
static void tainted_corrector_pass(Cpu *c){
    if(c->r[0]!=tainted_corrector_context || !tainted_corrector_context || c->r[14]!=MAIN+0x8c8c04)return;
    /* 8C8AB8..8C8B34 copies all sixteen matrix words into this native
     * per-draw allocation. The source object and other passes stay intact. */
    uint32_t matrix=env_u32(c->r[0]+0x1794);
    /* +1798 is the native binding's offset/flags word, not its byte size.
     * 8C8AB8..8C8B34 has just written sixteen words to +1794. */
    if(matrix){
        env_putf(matrix+60,quest_id()==11584u?-72043.f:-72042.f);
        static bool logged;
        if(!logged && host_log){logged=true;host_log("[TaintedCorrector] source_pixel_package=515/634 packed_tev=1 draw_matrix_only=1 revision=T002-r42\n");}
    }
}
static char *tainted_corrector_rewrite(const char *src){
    const char *names[]={"void hdr_guarded_main()","void hdr_game_main()","void main()"};
    const char *fn=NULL;
    for(unsigned i=0;i<3 && !fn;i++)fn=strstr(src,names[i]);
    if(!fn)return NULL;
    const char *begin=strchr(fn,'{'),*end=begin;
    if(!begin)return NULL;
    unsigned depth=0;
    do{if(*end=='{')depth++;else if(*end=='}')depth--;end++;}while(*end && depth);
    if(depth)return NULL;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(const char *p=begin;p<end;p++)hash=(hash^(unsigned char)*p)*UINT64_C(0x100000001b3);
    if(hash!=UINT64_C(0x442f65f6a19e0f5a))return NULL;
    const char *at=strstr(begin,"    r5 = as_u((as_f(r1) * as_f(cb4[1][0])));");
    if(!at)return NULL;
    const char *code=
        "    if(as_f(cb4[3][3]) == -72042.0f || as_f(cb4[3][3]) == -72043.0f) {\n"
        "      vec3 q=clamp(vec3(as_f(r0),as_f(r1),as_f(r2))*(89.0f/255.0f)+vec3(127.0f/255.0f),0.0f,1.0f)-vec3(0.5f);\n"
        "      float rb=q.y*(122.0f/255.0f-0.5f);\n"
        "      float bz=q.z*(126.0f/255.0f-0.5f);\n"
        "      float gr=q.x*(124.0f/255.0f-0.5f);\n"
        "      vec3 s=clamp(4.0f*vec3(fma(q.x,226.0f/255.0f-0.5f,rb)+bz, fma(q.y,224.0f/255.0f-0.5f,gr)+bz, fma(q.z,228.0f/255.0f-0.5f,rb+gr)),0.0f,1.0f);\n"
        "      s=clamp(2.0f*clamp(s-vec3(2.0f/255.0f),0.0f,1.0f),0.0f,1.0f);\n"
#if defined(TAINTED_NO_BLOOM_BRIGHT_R48) || defined(TAINTED_LOW_BLOOM_R49)
        /* Optional user-requested variant only. One neutral gain after the
         * source corrector, no blur, alpha/HDR changes or material edits. */
        "      if(as_f(cb4[3][3]) == -72042.0f) s=clamp(s*1.12f,0.0f,1.0f);\n"
#endif
        "      r0=as_u(s.x);r1=as_u(s.y);r2=as_u(s.z);\n"
        "      exit_now=true;break;\n"
        "    }\n";
    size_t n=strlen(src),k=strlen(code),head=(size_t)(at-src);
    char *out=malloc(n+k+1);if(!out)return NULL;
    memcpy(out,src,head);memcpy(out+head,code,k);memcpy(out+head+k,at,n-head+1);
    return out;
}
