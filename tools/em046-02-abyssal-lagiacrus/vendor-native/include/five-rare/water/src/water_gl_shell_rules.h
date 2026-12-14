/* JP96 27F61CC: keep each single-precision store's order. The native
 * object's signed-H boundary remains the host's final representation. */
#ifndef WATER_GL_SHELL_RULES_H
#define WATER_GL_SHELL_RULES_H
static void water_gl_shell_scale(float power,float element,unsigned kind,
 unsigned type,unsigned sharp,unsigned skill,bool food,float out[2]) {
 if(kind==1)power*=type==1?1.45f:1.2f;
 else if(kind==2) {static const float burst[]={1.1f,.9f,1.f};power*=burst[type];}
 else if(kind==3 && type==2)power*=1.2f;
 if(skill==215)power*=1.1f;
 else if(skill==216)power*=1.2f;
 if(food)power*=1.1f;
 if(kind!=3 && sharp<=1){power*=.75f;element*=.75f;}
 out[0]=power;out[1]=element;
}
#endif
