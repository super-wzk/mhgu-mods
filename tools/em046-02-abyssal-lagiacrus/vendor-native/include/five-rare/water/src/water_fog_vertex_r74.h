/* Vertex fog uses clip.w as distance. Keep native outputs and interpolate the
 * same source depth table as fragment fog; only tagged underwater fog changes. */
static const char water_fog_vertex_glsl[]=
"float water_source_vertex(float native_fog,float distance,float marker,float density,float a,float b) {\n"
"  if(marker != -72033.0 || distance <= 0.0) return native_fog;\n"
"  return water_source_table(native_fog,b/distance-a,marker,density,a,b);\n"
"}\n"
"vec2 water_projection(uvec4 p0,uvec4 p1,uvec4 p2,uvec4 camera) {\n"
"  vec3 z=vec3(as_f(p0.z),as_f(p1.z),as_f(p2.z));\n"
"  vec3 w=vec3(as_f(p0.w),as_f(p1.w),as_f(p2.w));\n"
"  int axis=abs(w.x)>abs(w.y)?0:1;\n"
"  if(abs(w.z)>abs(w[axis]))axis=2;\n"
"  float a=-z[axis]/w[axis];\n"
"  return vec2(a,a*as_f(camera.w));\n"
"}\n";

static char *water_fog_vertex_rewrite(const char *src,unsigned *changed) {
    if(!strstr(src,"sampler1D") || !strstr(src,"textureLod("))return NULL;
    const char *fn=strstr(src,"void main()");if(!fn)return NULL;
    size_t n=strlen(src),head=(size_t)(fn-src);
    size_t a=strlen(water_fog_table_glsl),b=strlen(water_fog_vertex_glsl);
    char *out=malloc(n*2+a+b+2048);if(!out)return NULL;
    memcpy(out,src,head);memcpy(out+head,water_fog_table_glsl,a);
    memcpy(out+head+a,water_fog_vertex_glsl,b);
    char *w=out+head+a+b;const char *p=fn;
    unsigned cb=0,hits=0;bool lookup=false;
    while(*p) {
        const char *e=strchr(p,'\n');if(!e)e=p+strlen(p);
        size_t len=(size_t)(e-p);char line[4096];
        if(len>=sizeof line) {free(out);return NULL;}
        memcpy(line,p,len);line[len]=0;
        unsigned dst,reg,slot;int end=0;
        if(sscanf(line," r%u = as_u((as_f(r%u) + (-as_f(cb%u[1][2]))));%n",&dst,&reg,&slot,&end)==3 && end) {
            cb=slot;
            w+=sprintf(w,"    float water_fog_distance=as_f(r%u);\n",reg);
        }
        if(cb && strstr(line,"textureLod("))lookup=true;
        end=0;
        if(lookup && sscanf(line," r%u = as_u(t[3]);%n",&dst,&end)==1 && end) {
            if(cb==4)
                w+=sprintf(w,"    vec2 water_ab=vec2(as_f(cb3[17][2]),as_f(cb3[18][2]));\n");
            else if(cb==5)
                w+=sprintf(w,"    vec2 water_ab=water_projection(cb4[0],cb4[1],cb4[2],cb4[4]);\n");
            else {free(out);return NULL;}
            w+=sprintf(w,"    r%u=as_u(water_source_vertex(t[3],water_fog_distance,as_f(cb%u[1][2]),as_f(cb%u[0][3]),water_ab.x,water_ab.y));",dst,cb,cb);
            hits++;lookup=false;cb=0;
        } else {memcpy(w,line,len);w+=len;}
        if(*e)*w++='\n';p=*e?e+1:e;
    }
    *w=0;if(!hits){free(out);return NULL;}
    *changed=hits;return out;
}
