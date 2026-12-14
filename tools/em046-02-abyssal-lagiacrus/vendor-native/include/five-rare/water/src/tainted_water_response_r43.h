/* Authored m14 main water: source TEV and Fresnel, before fog/HDR. */
static char *tainted_water_response_rewrite(const char *src){
  const char *fn=strstr(src,"void main() {");
  if(!fn)return NULL;
  const char *begin=strchr(fn,'{'),*end=begin;unsigned depth=0;
  do{if(*end=='{')depth++;else if(*end=='}')depth--;end++;}while(*end && depth);
  if(depth)return NULL;
  uint64_t hash=UINT64_C(0xcbf29ce484222325);
  for(const char*p=begin;p<end;p++)hash=(hash^(unsigned char)*p)*UINT64_C(0x100000001b3);
  if(hash!=UINT64_C(0xcf003936306a12cf))return NULL;
  static const char *before[]={"void main() {","  bool p0 = false;","    { vec4 t = texture(t1, vec2(as_f(r0), as_f(r1)));","    r7 = as_u(fma(as_f(r7), (-as_f(r9)), as_f(r7)));"};
  static const char *after[]={"layout(location = 8) in vec4 water_primary;\n\nvec4 tainted_water_tev(vec4 primary,vec4 diffuse,vec4 secondary,vec4 albedo){\n  vec4 s0=vec4(clamp(albedo.rgb*vec3(178.0/255.0),0.0,1.0),clamp(albedo.a,0.0,1.0));\n  vec4 s1=vec4(clamp(secondary.aaa,0.0,1.0)*primary.rgb,clamp(s0.a*secondary.a,0.0,1.0));\n  s1.rgb=clamp(s1.rgb,0.0,1.0);\n  vec4 s2=vec4(clamp(clamp(s1.rgb+diffuse.rgb,0.0,1.0)*s0.rgb,0.0,1.0),s1.a);\n  vec4 s3=vec4(clamp(s2.aaa*albedo.rgb,0.0,1.0),clamp(albedo.a*primary.a,0.0,1.0));\n  vec4 s4=vec4(clamp(s3.rgb*secondary.rgb,0.0,1.0),1.0);\n  return vec4(clamp(s4.rgb+s2.rgb,0.0,1.0),s3.a);\n}\n\nconst float tainted_water_lut[256]=float[256](\n1.0,0.980814517,0.961927652,0.943335891,0.925035775,0.907023847,0.889296651,0.871850848,\n0.854683042,0.837789953,0.821168184,0.804814517,0.788725674,0.772898436,0.757329643,0.742016017,\n0.72695446,0.712141871,0.697575152,0.683251143,0.669166923,0.655319333,0.641705513,0.628322423,\n0.615167081,0.602236629,0.589528143,0.577038825,0.564765692,0.552706063,0.540857017,0.529215872,\n0.517779827,0.506546199,0.495512307,0.484675407,0.474032909,0.463582128,0.453320533,0.443245471,\n0.433354437,0.4236449,0.414114326,0.404760212,0.395580173,0.386571676,0.377732366,0.369059801,\n0.360551685,0.352205604,0.344019234,0.33599031,0.328116506,0.320395589,0.312825352,0.305403501,\n0.298127919,0.290996403,0.284006774,0.277156979,0.27044481,0.263868272,0.257425249,0.251113713,\n0.244931638,0.238877028,0.232947901,0.227142274,0.221458241,0.215893865,0.210447252,0.20511651,\n0.199899793,0.194795251,0.189801082,0.184915483,0.180136651,0.175462857,0.170892343,0.166423395,\n0.1620543,0.157783389,0.153608978,0.149529457,0.145543158,0.141648501,0.137843892,0.134127751,\n0.130498543,0.126954719,0.123494759,0.12011718,0.116820499,0.113603257,0.110463992,0.107401296,\n0.104413755,0.101499982,0.0986585841,0.0958882272,0.0931875557,0.0905552506,0.0879900083,0.0854905397,\n0.0830555633,0.0806838349,0.0783741102,0.0761251599,0.0739357769,0.0718047768,0.0697309822,0.0677132308,\n0.0657503828,0.0638413057,0.0619848855,0.0601800308,0.0584256612,0.0567207038,0.0550641119,0.0534548461,\n0.0518918857,0.0503742248,0.0489008725,0.0474708527,0.046083197,0.0447369628,0.0434312113,0.0421650261,\n0.0409374982,0.0397477411,0.038594868,0.0374780186,0.0363963433,0.035349004,0.0343351774,0.0333540514,\n0.0324048288,0.0314867236,0.0305989645,0.0297407974,0.0289114714,0.0281102546,0.0273364279,0.0265892819,\n0.0258681197,0.0251722597,0.0245010275,0.0238537658,0.0232298262,0.0226285718,0.0220493805,0.0214916356,\n0.0209547393,0.0204381011,0.01994114,0.0194632914,0.0190039966,0.0185627118,0.0181389004,0.0177320391,\n0.0173416138,0.0169671215,0.0166080706,0.0162639767,0.0159343686,0.0156187834,0.0153167704,0.0150278853,\n0.014751697,0.0144877806,0.0142357238,0.0139951212,0.0137655791,0.0135467108,0.0133381402,0.0131394994,\n0.0129504297,0.0127705811,0.0125996107,0.0124371871,0.0122829862,0.0121366903,0.0119979931,0.0118665928,\n0.0117421988,0.0116245272,0.0115133021,0.0114082536,0.0113091208,0.0112156523,0.0111275995,0.0110447248,\n0.0109667964,0.0108935898,0.0108248852,0.010760474,0.0107001504,0.0106437178,0.0105909836,0.0105417632,\n0.0104958788,0.0104531571,0.0104134316,0.0103765428,0.0103423353,0.0103106601,0.0102813747,0.0102543402,\n0.0102294255,0.0102065019,0.0101854485,0.0101661487,0.0101484898,0.0101323659,0.0101176742,0.0101043163,\n0.0100922007,0.0100812372,0.0100713428,0.0100624375,0.010054444,0.0100472905,0.01004091,0.0100352373,\n0.0100302119,0.0100257779,0.0100218793,0.0100184679,0.0100154961,0.0100129191,0.0100106979,0.0100087924,\n0.0100071691,0.0100057954,0.0100046406,0.0100036766,0.0100028813,0.0100022294,0.0100017013,0.0100012785,\n0.0100009441,0.0100006834,0.0100004841,0.0100003341,0.0100002242,0.0100001451,0.0100000901,0.0100000529,\n0.0100000296,0.0100000147,0.0100000072,0.0100000026,0.0100000007,0.00999999978,0.00999999978,0.00999999978);\n\nfloat tainted_water_fresnel(float nv){\n  float x=clamp(nv*256.0-0.5,0.0,255.0);\n  int i=int(floor(x));\n  return mix(tainted_water_lut[i],tainted_water_lut[min(i+1,255)],fract(x));\n}\n\nvoid main() {","  bool p0 = false;\n  vec4 water_albedo=vec4(0);\n  float water_nv=0.0;","    { vec4 t = texture(t1, vec2(as_f(r0), as_f(r1)));\n      water_albedo=t;","    if (as_f(cb8[0][1])==178.0/255.0 && as_f(cb8[0][2])==178.0/255.0 && as_f(cb8[0][3])==178.0/255.0 && as_f(cb8[7][0])==0.2 && as_f(cb8[7][1])==0.2 && as_f(cb8[7][2])==0.2 && as_f(cb8[10][0])==0.01 && all(equal(cb7[1].xyz,uvec3(0u)))) {\n      // Original light selection has no matching fragment RGB lamp.\n      // The dummy final slot retains the Fresnel alpha calculation.\n      vec4 primary=water_primary;\n      water_nv=clamp(dot(normalize(v2.xyz),normalize(vec3(as_f(cb6[4][0]),as_f(cb6[4][1]),as_f(cb6[4][2]))-v3.xyz)),0.0,1.0);\n      vec4 secondary=vec4(0.0,0.0,0.0,tainted_water_fresnel(water_nv));\n      vec4 result=tainted_water_tev(primary,vec4(0.0),secondary,water_albedo);\n      r0=as_u(result.r);r7=as_u(result.g);r4=as_u(result.b);r12=as_u(primary.a);\n    }\n    r7 = as_u(fma(as_f(r7), (-as_f(r9)), as_f(r7)));"};
  char *out=malloc(strlen(src)+1);if(!out)return NULL;strcpy(out,src);
  for(unsigned i=0;i<sizeof before/sizeof before[0];i++){
    char *at=strstr(out,before[i]);if(!at){free(out);return NULL;}
    size_t n=strlen(out),a=strlen(before[i]),b=strlen(after[i]),pos=(size_t)(at-out);
    char *next=malloc(n-a+b+1);if(!next){free(out);return NULL;}
    memcpy(next,out,pos);memcpy(next+pos,after[i],b);strcpy(next+pos+b,at+a);
    free(out);out=next;
  }
  return out;
}

static char *tainted_water_vertex_rewrite(const char *src){
  const char *fn=strstr(src,"void main() {");
  if(!fn)return NULL;
  const char *begin=strchr(fn,'{'),*end=begin;unsigned depth=0;
  do{if(*end=='{')depth++;else if(*end=='}')depth--;end++;}while(*end && depth);
  if(depth)return NULL;
  uint64_t hash=UINT64_C(0xcbf29ce484222325);
  for(const char*p=begin;p<end;p++)hash=(hash^(unsigned char)*p)*UINT64_C(0x100000001b3);
  if(hash!=UINT64_C(0x0197b0085bd3f341))return NULL;
  static const char *before[]={"void main() {","    r15 = 0x3f800000u;"};
  static const char *after[]={"layout(location = 8) out vec4 water_primary;\nvoid main() {","    vec3 source_c=a3.rgb*(255.0*0.003921);\n    water_primary=vec4(source_c/(vec3(1.001)-source_c)*0.2,a3.a*(255.0*0.003921));\n    r15 = 0x3f800000u;"};
  char *out=malloc(strlen(src)+1);if(!out)return NULL;strcpy(out,src);
  for(unsigned i=0;i<sizeof before/sizeof before[0];i++){
    char *at=strstr(out,before[i]);if(!at){free(out);return NULL;}
    size_t n=strlen(out),a=strlen(before[i]),b=strlen(after[i]),pos=(size_t)(at-out);
    char *next=malloc(n-a+b+1);if(!next){free(out);return NULL;}
    memcpy(next,out,pos);memcpy(next+pos,after[i],b);strcpy(next+pos+b,at+a);
    free(out);out=next;
  }
  return out;
}
