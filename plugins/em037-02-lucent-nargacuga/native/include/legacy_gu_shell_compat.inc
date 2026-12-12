/* Preserve the established native shell/attack implementation. Select the
 * source73 resource row for source81 before native attack construction;
 * source-final power/window/amount still arrive through ls_attack_sync. */
#define ls_shell_open ls_shell_open_base
#include "legacy_gu_shell.inc"
#undef ls_shell_open
extern int lucent_projectile_row(uint32_t object,uint32_t generation);
LS_API GuShell *ls_shell_open(const GuShellHost*h,uint32_t owner,uint32_t hts,
 const uint8_t row[56],uint32_t object,uint32_t generation,uint32_t bound){
 if(!row)return NULL;
 int source_row=lucent_projectile_row(object,generation);
 if(source_row!=71&&source_row!=73)return NULL;
 uint8_t selected[56];memcpy(selected,row,56);
 if(source_row==73){
  /* Only these three fields differ in original32-byte rows71/73.
   * HDS conversion parity is recorded in hit-row-verification.json. */
  selected[0]=14;selected[1]=0; /* original start delay */
  selected[4]=20;selected[5]=0; /* unscaled power */
  selected[11]=20;
 }
 return ls_shell_open_base(h,owner,hts,selected,object,generation,bound);
}
