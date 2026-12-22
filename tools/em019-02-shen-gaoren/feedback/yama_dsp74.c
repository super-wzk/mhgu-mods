/* Mono Nintendo DSP ADPCM encoder. Fixed predictive pairs; frame-local SSE
 * search over all five predictors/scales. Histories use decoded samples. */
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
static const int coef[5][2]={{0,0},{3840,0},{7360,-3328},{6272,-3520},{7808,-3840}};
/* PSX pairs above are /128 here, DSP uses /2048: correct to /2048 below. */
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
__declspec(dllexport) void yama_dsp_coefficients(int16_t*out){
 for(int k=0;k<8;k++){out[2*k]=k<5?coef[k][0]/2:0;out[2*k+1]=k<5?coef[k][1]/2:0;}
}
__declspec(dllexport) void yama_dsp_encode(const int16_t*pcm,unsigned n,uint8_t*out){
 int h1=0,h2=0;
 for(unsigned pos=0;pos<n;pos+=14){
  uint64_t best=UINT64_MAX;int bn[14]={0},bh1=0,bh2=0,bp=0,bs=0;
  for(int p=0;p<5;p++)for(int scale=0;scale<=12;scale++){
   int a=h1,b=h2,q[14]={0};uint64_t error=0;int div=1<<scale,c1=coef[p][0]/2,c2=coef[p][1]/2;
   for(int k=0;k<14;k++){
    int target=pos+k<n?pcm[pos+k]:0;
    int prediction=(c1*a+c2*b+1024)>>11;
    int delta=target-prediction;
    int nibble=clamp(delta>=0?(delta+div/2)/div:-((-delta+div/2)/div),-8,7);
    int decoded=clamp(((nibble*div<<11)+1024+c1*a+c2*b)>>11,-32768,32767);
    int diff=decoded-target;error+=(uint64_t)((int64_t)diff*diff);q[k]=nibble&15;b=a;a=decoded;
   }
   if(error<best){best=error;bh1=a;bh2=b;bp=p;bs=scale;for(int k=0;k<14;k++)bn[k]=q[k];}
  }
  *out++=(uint8_t)((bp<<4)|bs);for(int k=0;k<14;k+=2)*out++=(uint8_t)((bn[k]<<4)|bn[k+1]);h1=bh1;h2=bh2;
 }
}
