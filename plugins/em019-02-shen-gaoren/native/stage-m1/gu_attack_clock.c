/* GU adapter for a FU-owned descriptor window, not a FU timer replacement.
 * Install only on the dedicated shell's attack update dispatch. The caller
 * supplies its currently owned shell; all other attacks use the original tick.
 * Original native source-slot restrictions, hit cooldowns and disabled states
 * remain authoritative. We never arm here or write HP/attack serials.
 */
typedef unsigned int ACU32;
#define ACF(t,p,o) (*(volatile t *)((unsigned char *)(p)+(o)))
enum { AC_NATIVE, AC_OPEN, AC_CLOSED, AC_INTERRUPTED, AC_BAD_DELAY };
ACU32 shen_gu_owned_attack_tick(void *attack, ACU32 main_base,
    void *owned_shell, ACU32 fu_phase, ACU32 terminal) {
    void (*tick)(void *)=(void (*)(void *))(main_base+0x16919c);
    void (*disarm)(void *)=(void (*)(void *))(main_base+0x4a2a50);
    if(!owned_shell || (ACU32)attack!=(ACU32)owned_shell+0x13a8u
       || ACF(ACU32,attack,0x0c)!=(ACU32)owned_shell) {
        tick(attack);return AC_NATIVE;
    }
    ACU32 state=ACF(ACU32,owned_shell,0xc)&7u;
    if(terminal || fu_phase!=2u || (state!=1u && state!=2u)) {
        disarm(owned_shell);tick(attack);return AC_CLOSED;
    }
    /* An engine interruption must not be turned into a fresh arm request. */
    if(!ACF(unsigned char,attack,5)) {tick(attack);return AC_INTERRUPTED;}
    if(ACF(float,attack,0x5c)!=0) {
        disarm(owned_shell);tick(attack);return AC_BAD_DELAY;
    }
    float duration=ACF(float,attack,0x60);
    /* 16929C checks positive duration BEFORE subtracting GU elapsed time;
     * 169328 then checks enabled/delay, not the new duration. A one-update
     * positive duration lets FU phase own this window without rearming or
     * changing global time. Restore the resource duration after the tick;
     * do NOT restore enabled if native source validation turned it off.
     * Original cooldowns at +64/+68 still run with the native GU step.
     */
    ACF(float,attack,0x60)=1.0f;
    tick(attack);
    ACF(float,attack,0x60)=duration;
    return ACF(unsigned char,attack,5)?AC_OPEN:AC_INTERRUPTED;
}
