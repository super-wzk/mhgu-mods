/* FU09AC8BF0: horizontal normalization, VFPU ratio/asin construction,
 * and asymmetric word rounding. Scalar host float32 math approximates
 * VFPU transcendental instructions; this is not a PSP LUT emulator.
 * Equal horizontal positions produce49152, independently of actor yaw.
 * at()/sq()/word() are the module's freestanding finite-input helpers.
 */
static float sense78_asin(float value){
 float square=value*value;
 float rest=1.f-square;
 if(rest<0.f)rest=0.f;
 return atanxy(value,sq(rest));
}
static float sense78_angle(float y,float x){
 const float pi=3.14159265358979323846f,half=1.5707963267948966f;
 if(y==0.f)return x>=0.f?0.f:pi;
 float ratio=y*(1.f/x),square=ratio*ratio,unit;
 /* FU handles non-finite ratio/square before its reciprocal branches. */
 union{float f;uint32_t u;} bits={ratio},sbits={square};
 if((bits.u&0x7f800000u)==0x7f800000u)unit=y<0.f?-1.f:1.f;
 else if((sbits.u&0x7f800000u)==0x7f800000u)return y<0.f?-half:half;
 else if(ab(ratio)<1.f){
  float value=ratio*(1.f/sq(square+1.f));
  unit=sense78_asin(value)*(2.f/pi);
 }else{
  float value=square*(1.f/(square+1.f));
  value=1.f-value;if(value<0.f)value=0.f;if(value>1.f)value=1.f;
  unit=1.f-sense78_asin(sq(value))*(2.f/pi);
 }
 if(x<0.f)unit=2.f-ab(unit);
 return (ab(unit)*(y<0.f?-1.f:1.f))*half;
}
EXPORT unsigned yama_source_sense_heading(float dx,float dz){
 float total=(dx*dx+0.f)+dz*dz;
 float inverse=total==0.f?0.f:1.f/sq(total);
 float x=dx*inverse,z=dz*inverse;
 if(x>1.f)x=1.f;if(x< -1.f)x= -1.f;
 if(z>1.f)z=1.f;if(z< -1.f)z= -1.f;
 return (word(sense78_angle(-z,x))-16384u)&65535u;
}
