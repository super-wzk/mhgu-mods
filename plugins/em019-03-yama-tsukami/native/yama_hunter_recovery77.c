/* FU09AA0828/08C4: phase0 resets414, phase1 increments it and returns
 * to common action1D at12 source ticks, independently of animation end.
 * GU2E7064 instead waits for animation8 then counts14 native units before
 * returning to1/4. Restrict the source path to an attributed ordinary hit,
 * using the same accepted-contact/ring identity as the guard adapter.
 * Suction's separate hunter flight contract is deliberately not involved.
 */
EXPORT unsigned m77_recovery_wait(uint32_t hunter){
 return guard75_owned(hunter)?0x41c00000u:0x41600000u; /*24 GU /14 GU*/
}
EXPORT unsigned m77_recovery_update(uint32_t hunter){
 if(!guard75_owned(hunter))return 0;
 float *remaining=(float*)(uintptr_t)(hunter+0x2528);
 /* The original GU53AA84 subtracts object+1C at multiplier1. This is
  * the native delta, including slow frames; 24 native units =12 FU ticks.
  * The counter starts on entry. Native27BCD0 is local-player identity,
  * not animation completion (which is950BCC on hunter+4B0). */
 float value=*remaining;
 if(value>0.f)value-=*(float*)(uintptr_t)(hunter+0x1c);
 if(value<0.f)value=0.f;
 *remaining=value;
 if(value<=0.f){
  /* Independently extracted FU1D -> GU1/18 quiet producer. Leave the
   * actual queued transition and animation dispatch to GU2B6E94. */
  typedef unsigned(*Request)(uint32_t,unsigned,unsigned,unsigned,unsigned);
  ((Request)(MAIN+0x2b6e94))(hunter,1,0x18,0,0);
 }
 return 1;
}
