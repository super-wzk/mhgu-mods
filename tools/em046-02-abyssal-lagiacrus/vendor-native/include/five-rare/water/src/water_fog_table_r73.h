/* Keep GU's accepted table-fog selection and draw preparation. Replace the
 * scalar table lookup only, retaining native material lighting and alpha.
 * T002: JP96 game camera 227E060 -> 227D008 uses near16/far750000.
 * 227D7F0 supplies its raw projection to 2A1EF80; no 2A+1/2B conversion.
 * GX2 viewport is (-1,1) with HalfZ enabled, hence window Z equals clip Z/W.
 * The source fog-enabled PS203 indexes the table with window Z*127.999.
 * Cafe upload 2BBD7A8 decodes base /2047, slope via 2BBD0C0.
 * Do not treat CPU-packed words as already-decoded shader constants. */
static const char water_fog_table_glsl[]=
"float water_source_table(float native_fog, float depth, float marker, float density, float a, float b) {\n"
"  if(marker != -72033.0) return native_fog;\n"
"  precise float sa=-750000.0/(750000.0-16.0);\n"
"  precise float sb=sa*16.0;\n"
"  float source_depth=(sb/b)*(depth+a)-sa;\n"
"  float x=clamp(source_depth,0.0,1.0)*127.999;\n"
"  float i=min(floor(x),127.0);\n"
"  vec2 z=vec2(i,i+1.0)/64.0-1.0;\n"
"  vec2 d=vec2(sb)/(z+vec2(sa));\n"
"  vec2 t=vec2(1.0)-density*clamp(vec2(1.0)-exp(-d*(1.0/160000.0)),0.0,1.0);\n"
"  float base=min(floor(t.x*2048.0),2047.0);\n"
"  float delta=t.y-t.x;\n"
"  float encoded_slope=delta==0.0?0.0:float(uint(clamp((delta+2.0)*2048.0,0.0,8191.0))^4096u);\n"
"  float slope=encoded_slope<=4096.0?encoded_slope/2048.0:mod(encoded_slope+2048.0,4096.0)/2048.0-1.0;\n"
"  return 1.0-(base/2047.0+slope*(x-i));\n"
"}\n";

static char *water_fog_table_rewrite(const char *src,unsigned *changed) {
    if(!strstr(src,"sampler1D") || !strstr(src,"cb6[18][2]"))return NULL;
    const char *names[]={"void hdr_guarded_main()","void hdr_game_main()","void main()"};
    const char *fn=NULL;
    for(unsigned i=0;i<3 && !fn;i++)fn=strstr(src,names[i]);
    if(!fn)return NULL;
    size_t n=strlen(src),head=(size_t)(fn-src),extra=strlen(water_fog_table_glsl);
    char *out=malloc(n*2+extra+1);if(!out)return NULL;
    memcpy(out,src,head);memcpy(out+head,water_fog_table_glsl,extra);
    char *w=out+head+extra;const char *p=fn;
    int taint[256]={0};unsigned hits=0;int table_slot=0;
    while(*p) {
        const char *e=strchr(p,'\n');if(!e)e=p+strlen(p);
        size_t len=(size_t)(e-p);char line[4096];
        if(len>=sizeof line) {free(out);return NULL;}
        memcpy(line,p,len);line[len]=0;
        const char *lookup=strstr(line,"texture(");unsigned sampler,coord;
        if(lookup && sscanf(lookup,"texture(t%u, as_f(r%u))",&sampler,&coord)==2 && coord<256)
            table_slot=taint[coord];
        unsigned dst,cb;int offset=0,slot=0;
        if(sscanf(line," r%u = %n",&dst,&offset)==1 && offset && dst<256) {
            const char *rhs=line+offset,*q=rhs;
            while((q=strstr(q,"as_f(r"))) {
                unsigned reg;if(sscanf(q,"as_f(r%u)",&reg)==1 && reg<256 && taint[reg])slot=taint[reg];
                q+=6;
            }
            q=strstr(rhs,"as_f(cb");
            while(q) {
                int end=0;
                if(sscanf(q,"as_f(cb%u[1][3])%n",&cb,&end)==1 && end)slot=(int)cb+1;
                q=strstr(q+6,"as_f(cb");
            }
            if(table_slot && !strcmp(rhs,"as_u(t[3]);")) {
                w+=sprintf(w,"    r%u = as_u(water_source_table(t[3],gl_FragCoord.z,as_f(cb%d[1][2]),as_f(cb%d[0][3]),as_f(cb6[17][2]),as_f(cb6[18][2])));",
                    dst,table_slot-1,table_slot-1);
                hits++;table_slot=0;slot=0;
            } else {memcpy(w,line,len);w+=len;}
            taint[dst]=slot;
        } else {memcpy(w,line,len);w+=len;}
        if(*e)*w++='\n';p=*e?e+1:e;
    }
    *w=0;
    if(!hits) {free(out);return NULL;}
    *changed=hits;return out;
}

/* Cached map-layout permutations also contain FDistanceFogLinear. A program
 * actually bound to our tagged fog must not interpret -72033 as a distance.
 * Replace only its final fog scalar with the source table; an untagged fog
 * keeps the native result. Cache presence alone does not identify a water
 * draw or prove the cause of its reported whiteness. */
static char *water_fog_linear_rewrite(const char *src,unsigned *changed) {
    if(strstr(src,"sampler1D") || !strstr(src,"cb6[18][2]"))return NULL;
    const char *fn=strstr(src,"void hdr_guarded_main()");
    if(!fn)fn=strstr(src,"void hdr_game_main()");
    if(!fn)fn=strstr(src,"void main()");
    if(!fn)return NULL;
    size_t n=strlen(src),head=(size_t)(fn-src),extra=strlen(water_fog_table_glsl);
    char *out=malloc(n*2+extra+1);if(!out)return NULL;
    memcpy(out,src,head);memcpy(out+head,water_fog_table_glsl,extra);
    char *w=out+head+extra;const char *p=fn;
    unsigned fog_cb=0,hits=0;int fog_reg=-1;
    while(*p){
        const char *e=strchr(p,'\n');if(!e)e=p+strlen(p);
        size_t len=(size_t)(e-p);char line[4096];
        if(len>=sizeof line){free(out);return NULL;}
        memcpy(line,p,len);line[len]=0;
        unsigned dst,lhs,rhs,cb;int end=0;
        if(sscanf(line," r%u = as_u(fma(as_f(r%u), as_f(r%u), (-as_f(cb%u[1][2]))));%n",
                  &dst,&lhs,&rhs,&cb,&end)==4 && end){fog_cb=cb;fog_reg=(int)dst;}
        end=0;
        if(fog_reg>=0 && sscanf(line," r%u = as_u(saturate((as_f(r%u) * as_f(cb%u[1][3]))));%n",
                  &dst,&lhs,&cb,&end)==3 && end && (int)lhs==fog_reg && cb==fog_cb)fog_reg=(int)dst;
        end=0;
        int finish=fog_reg>=0 && sscanf(line," r%u = as_u((as_f(r%u) * as_f(cb%u[0][3])));%n",
                  &dst,&lhs,&cb,&end)==3 && end && (int)lhs==fog_reg && cb==fog_cb;
        memcpy(w,line,len);w+=len;
        if(finish){
            w+=sprintf(w,"\n    r%u=as_u(water_source_table(as_f(r%u),gl_FragCoord.z,as_f(cb%u[1][2]),as_f(cb%u[0][3]),as_f(cb6[17][2]),as_f(cb6[18][2])));",
                       dst,dst,cb,cb);
            hits++;fog_reg=-1;
        }
        if(*e)*w++='\n';p=*e?e+1:e;
    }
    *w=0;if(!hits){free(out);return NULL;}
    *changed=hits;return out;
}

