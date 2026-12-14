#include "WaterQuestAccess.c"
bool abyssal_quest_access_install(void) {
    MhguHost host={1,mhgu_guest_log,NULL,NULL,"Abyssal quest access"};
    MhguEngineModule result={0};
    return WaterQuestAccess_entry(&host,&result);
}
