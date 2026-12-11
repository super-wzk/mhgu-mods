/* Scoped numerical adapter. Source088655f8/0886555c converts a low16
 * angle to float32 radians, then float32 quarter-turns before vrot.
 * This evaluates that quarter-turn input in double precision and rounds the
 * result once, matching the existing host-float32 VFPU oracle contract.
 * It is NOT a PSP hardware LUT/rounding claim. No runtime/source trace table.
 */
#include <stdint.h>
static void suction_root_rotation(uint32_t yaw,float*ss,float*cc){
 float radians=(float)(yaw&65535u)*0x1.921fb6p-14f;
 float quarters=radians*0x1.45f306p-1f;
 int quadrant=(int)((double)quarters+.5);
 double x=((double)quarters-(double)quadrant)*1.57079632679489661923;
 double z=x*x;
 double si=x*(1.+z*(-1./6.+z*(1./120.+z*(-1./5040.+z*(1./362880.+
              z*(-1./39916800.+z*(1./6227020800.+z*(-1./1307674368000.+z*(1./355687428096000.)))))))));
 double co=1.+z*(-1./2.+z*(1./24.+z*(-1./720.+z*(1./40320.+
              z*(-1./3628800.+z*(1./479001600.+z*(-1./87178291200.+z*(1./20922789888000.))))))));
 switch(quadrant&3){
  case 0:*ss=(float)si;*cc=(float)co;break;
  case 1:*ss=(float)co;*cc=(float)-si;break;
  case 2:*ss=(float)-si;*cc=(float)-co;break;
  default:*ss=(float)-co;*cc=(float)si;break;
 }
}
/*08865cec signed16 start - signed16 abs(blend), then store the word.
 * A negative floating-point value must not be cast directly to uint32_t. */
static uint32_t suction_action_elapsed(int start,int blend){
 int b=(int16_t)blend;if(b<0)b=(int16_t)-b;
 return (uint32_t)((int16_t)start-b);
}
