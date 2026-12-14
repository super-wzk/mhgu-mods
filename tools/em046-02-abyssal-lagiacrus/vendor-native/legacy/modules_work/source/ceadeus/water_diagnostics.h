#ifndef WATER_DIAGNOSTICS_H
#define WATER_DIAGNOSTICS_H
/* Read once at module entry; combat callbacks never query the environment. */
static inline bool water_diagnostics_enabled(void) {
    char value[2];
    return GetEnvironmentVariableA("MHGU_WATER_DIAGNOSTICS",value,sizeof value)==1
        && value[0]=='1';
}
#endif
