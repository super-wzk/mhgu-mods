/* JP96 02a1f550..02a1f7a8: 128 depth intervals, 11-bit base and
 * signed 13-bit slope. Evaluate only the two enclosing table entries.
 * The existing GU shader still owns lighting, fog composition and alpha. */
static const char water_fog_glsl[]=
"float water_fog_exp(float native_log, float marker, float density, float k, float a, float b) {\n"
"  if(marker != -72033.0) return exp2(native_log);\n"
"  float x=clamp(gl_FragCoord.z,0.0,1.0)*128.0;\n"
"  float i=min(floor(x),127.0);\n"
"  precise float sa=2.0*a+1.0;\n"
"  precise float sb=2.0*b;\n"
"  vec2 z=vec2(i,i+1.0)/64.0-1.0;\n"
"  vec2 d=vec2(sb)/(z+vec2(sa));\n"
"  vec2 t=vec2(1.0)-density*clamp(vec2(1.0)-exp(-d*k),0.0,1.0);\n"
"  float base=min(floor(t.x*2048.0),2047.0);\n"
"  float slope=floor(clamp((t.y-t.x+2.0)*2048.0,0.0,8191.0))-4096.0;\n"
"  float trans=(base+slope*(x-i))/2048.0;\n"
"  return (trans-1.0+density)/density;\n"
"}\n";

/* Follow the actual decompiler register assignments from the fog coefficient
 * to exp2. Specular exp2 calls are unrelated and must remain untouched. */
static char *water_fog_rewrite(const char *src,unsigned *changed) {
    if(!strstr(src,"cb6[18][2]") || !strstr(src,"exp2(as_f(r"))return NULL;
    const char *names[]={"void hdr_guarded_main()","void hdr_game_main()","void main()"};
    const char *fn=NULL;
    for(unsigned i=0;i<3 && !fn;i++)fn=strstr(src,names[i]);
    if(!fn)return NULL;
    size_t n=strlen(src),head=(size_t)(fn-src),extra=strlen(water_fog_glsl);
    char *out=malloc(n*2+extra+1);if(!out)return NULL;
    memcpy(out,src,head);memcpy(out+head,water_fog_glsl,extra);
    char *w=out+head+extra;const char *p=fn;
    int taint[256]={0};unsigned hits=0;
    while(*p) {
        const char *e=strchr(p,'\n');if(!e)e=p+strlen(p);
        size_t len=(size_t)(e-p);char line[4096];
        if(len>=sizeof line) {free(out);return NULL;}
        memcpy(line,p,len);line[len]=0;
        unsigned dst,cb;int offset=0,slot=0;
        if(sscanf(line," r%u = %n",&dst,&offset)==1 && offset && dst<256) {
            const char *rhs=line+offset,*q=rhs;
            while((q=strstr(q,"as_f(r"))) {
                unsigned reg;if(sscanf(q,"as_f(r%u)",&reg)==1 && reg<256 && taint[reg])slot=taint[reg];
                q+=6;
            }
            q=strstr(rhs,"(-as_f(cb");
            int coefficient_end=0;
            if(q && sscanf(q,"(-as_f(cb%u[1][3]))%n",&cb,&coefficient_end)==1 && coefficient_end)slot=(int)cb+1;
            q=strstr(rhs,"exp2(as_f(r");
            if(q && slot) {
                const char *tail=strstr(q,"))");
                if(!tail) {free(out);return NULL;}
                size_t lead=(size_t)(q-line),expr=(size_t)(tail+1-(q+5));
                memcpy(w,line,lead);w+=lead;
                w+=sprintf(w,"water_fog_exp(%.*s,as_f(cb%d[1][2]),as_f(cb%d[0][3]),as_f(cb%d[1][3]),as_f(cb6[17][2]),as_f(cb6[18][2]))",
                    (int)expr,q+5,slot-1,slot-1,slot-1);
                memcpy(w,tail+2,len-(size_t)(tail+2-line));w+=len-(size_t)(tail+2-line);
                hits++;slot=0;
            } else {memcpy(w,line,len);w+=len;}
            taint[dst]=slot;
        } else {memcpy(w,line,len);w+=len;}
        if(*e)*w++='\n';p=*e?e+1:e;
    }
    *w=0;
    if(!hits) {free(out);return NULL;}
    *changed=hits;return out;
}
