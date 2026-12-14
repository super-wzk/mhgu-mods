/* JP96 2321544, ordinary map14/area1 exploration (no scripted event).
 * Actor vtable1007D184: +11C ->2848808 (ground record),
 * +12C ->28487FC (record+12C, ground/water query height).
 * Shared pure decision code is checked against the original PPC routine. */
typedef struct {
    float anchor[3][3],phase;
    unsigned alpha;
} TaintedSceneFrame;
static TaintedSceneFrame tainted_scene_frame(const float eye[3],const float target[3],
                                            float height,bool ground_flag,float phase,float dt){
    TaintedSceneFrame f={0};float direction[3],length2=0;
    for(unsigned i=0;i<3;i++){direction[i]=target[i]-eye[i];length2+=direction[i]*direction[i];}
    if(length2>.0001f){float inverse=1.f/sqrtf(length2);for(unsigned i=0;i<3;i++)direction[i]*=inverse;}
    for(unsigned j=0;j<3;j++)for(unsigned i=0;i<3;i++)f.anchor[j][i]=eye[i]+direction[i]*150.f;
    if(eye[1]+1.f>=height){
        f.anchor[0][0]=eye[0]+(target[0]-eye[0])*(height-eye[1]);
        f.anchor[0][2]=eye[2]+(target[2]-eye[2])*(height-eye[1]);
    }else{
        f.anchor[0][0]=target[0];f.anchor[0][2]=target[2];
    }
    f.anchor[0][1]=height-3.f;
    f.phase=fminf(10.f,fmaxf(0.f,phase+(ground_flag?dt:-dt)));
    /* Original byte ramp10253E88: (0,80),(5,255), then constant255. */
    unsigned integer=(unsigned)f.phase;
    f.alpha=integer<=5?80u+35u*integer:255u;
    return f;
}
