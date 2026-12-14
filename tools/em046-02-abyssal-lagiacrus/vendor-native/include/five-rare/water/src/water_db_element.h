/* JP96 285F280, called after signed16 truncation at28EB8B4/28EB8E8.
 * Query GU's actual equipment/food/song producers; apply the JP arithmetic.
 * GU skill IDs below are matched by skillData names, not source numeric IDs.
 * Source Shakalaka effects17/21 have no GU producer; no synthetic buff is used.
 */
static bool water_db_element_skill(uint32_t a,unsigned skill) {
    uint32_t result=0;
    return invoke(0x2864c4,a,skill,0,0,&result) && result;
}
static bool water_db_element_food(uint32_t a,unsigned skill) {
    uint32_t result=0;
    /* GU2864D4 ->26FE10: active food flag +504 bit2, native food object+510.
     * It calls4D3A08, the same consumer used by native element calculation. */
    return invoke(0x2864d4,a,skill,0,0,&result) && result;
}
static bool water_db_element_song(uint32_t a,unsigned mask) {
    uint32_t fn=read32(read32(a)+0x208),args[]={a,mask},result=0;
    /* Native virtual208 ->26941C reads actor+2858, not action flags+2510. */
    return fn && call(fn,args,2,NULL,0,&result) && result;
}
static float water_db_element_second(uint32_t a,uint32_t element,int16_t input) {
    float value=input,multiplier=1,adjust=0;
    if(element&0x20007) {
        bool blast=(element&0x20000)!=0;
        if(!blast) {
            if(water_db_element_skill(a,79)){multiplier=1.1f;adjust=1;}
            else if(water_db_element_skill(a,78)){multiplier=1.2f;adjust=1;}
            else if(water_db_element_skill(a,80))multiplier=.9f;
        }
        if(blast) {
            if(water_db_element_skill(a,178))multiplier*=1.2f;
            if(water_db_element_food(a,5))multiplier*=1.1f;
        } else {
            if(water_db_element_food(a,6))multiplier*=1.125f;
            if(water_db_element_song(a,0x200000))
                multiplier*=water_db_element_song(a,0x8000000)?1.15f:1.1f;
        }
        value*=multiplier;
        value=value>=0?value+adjust:value-adjust;
    }
    if(element&0x2f0) {
        multiplier=1;
        if(water_db_element_skill(a,76))multiplier=1.2f;
        else if(water_db_element_skill(a,77))multiplier=.9f;
        if(water_db_element_song(a,0x2000))
            value*=water_db_element_song(a,0x10000000)?1.2f:1.15f;
        static const struct {unsigned flag,low,high,down;} skills[]={
            {16,62,61,63},{32,65,64,66},{64,68,67,69},
            {512,74,73,75},{128,71,70,72}
        };
        for(unsigned i=0;i<sizeof skills/sizeof skills[0];i++) {
            if(!(element&skills[i].flag))continue;
            if(water_db_element_skill(a,skills[i].low))multiplier*=1.1f;
            else if(water_db_element_skill(a,skills[i].high))multiplier*=1.2f;
            else if(water_db_element_skill(a,skills[i].down))multiplier*=.75f;
        }
        if(multiplier>1.2f)multiplier=1.2f;
        value*=multiplier;
    }
    return value;
}
