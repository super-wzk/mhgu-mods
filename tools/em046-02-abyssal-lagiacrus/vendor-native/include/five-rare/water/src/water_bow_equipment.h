/* GU supplies equipped effective states, JP96 supplies the arithmetic.
 * Skill IDs are matched against skillData names. The native arrow distance
 * consumer4794AC uses virtual1B0(low4000), corresponding to JP REC708:4000.
 * GU4794AC supplies the same effective critical-distance flag. GU11B8548..
 * 11B85E0 tests Silver Bullet310 for all three shot families, corresponding
 * to JP skill256. Native compound skills below supply those same effects. */
#include "water_bow_flags.h"
#include "water_bow_values.h"
/* JP2853E44 tests39..44 in this order, then writes REC608. GU supplies
 * effective Reload Speed skills98/97/96/99/100/101 by semantic identity.
 * GU+2/+3 auto-loading is not the source rule for this body handler. */
static inline float water_bow_loading_rate(uint32_t actor) {
    static const unsigned skills[]={98,97,96,99,100,101};
    static const float rates[]={1.1764705181121826f,1.3333333730697632f,
        1.5384615659713745f,.9090908765792847f,.8333333134651184f,.7692307829856873f};
    for(unsigned i=0;i<6;i++)if(water_db_element_skill(actor,skills[i]))return rates[i];
    return 1;
}
static inline bool water_bow_equipment_flags(uint32_t actor,unsigned family,uint32_t *flags) {
    uint32_t result=0,fn=read32(read32(actor)+0x1b0),args[]={actor,0,0x4000,0};
    if(!fn || !call(fn,args,4,NULL,0,&result))return false;
    WaterBowFlagInput in={0};
    in.critical_distance=result!=0;
    in.status_up1=water_db_element_skill(actor,79);
    in.status_up2=water_db_element_skill(actor,78);
    in.status_up2|=water_db_element_skill(actor,270) || water_db_element_skill(actor,288);
    in.status_down=water_db_element_skill(actor,80);
    in.bombardier=water_db_element_skill(actor,178);
    in.bombardier|=water_db_element_skill(actor,305) || water_db_element_skill(actor,295);
    in.normal_up=water_db_element_skill(actor,112);
    in.normal_up|=water_db_element_skill(actor,282) || water_db_element_skill(actor,300);
    in.pierce_up=water_db_element_skill(actor,113);
    in.spread_up=water_db_element_skill(actor,114);
    in.combined_shot_up=water_db_element_skill(actor,310);
    in.knockout=water_db_element_skill(actor,172);
    in.knockout|=water_db_element_skill(actor,265) || water_db_element_skill(actor,306);
    in.temper=water_db_element_food(actor,30);
    in.specialist=water_db_element_food(actor,6);
    in.slugger=water_db_element_food(actor,40);
    in.pyro=water_db_element_food(actor,5);
    in.element_song=water_db_element_song(actor,0x2000);
    in.element_song_high=water_db_element_song(actor,0x10000000);
    in.status_song=water_db_element_song(actor,0x200000);
    in.status_song_high=water_db_element_song(actor,0x8000000);
    *flags=water_bow_flags(&in,family);return true;
}
/* Source7278 refreshes natural element, food and affinity at contact rebuild.
 * Raw488, charge48D, coating48C and request flags494 belong to the shot and
 * remain fixed. Source record30+34 is supplied by the source equipment map;
 * GU coating-eligibility bits are not interchangeable with these boost bits.
 * The synchronized host actor random query is the one used by2B7C44 for its
 * ordinary contacts, not a new PRNG or a per-arrow random advance. */
static inline bool water_bow_equipment_refresh(uint32_t actor,WaterBowDamageInput *input) {
    uint32_t property=read32(read32(actor)+0x15c),result=0;
    uint32_t args[]={actor,17};
    if(!property || !call(property,args,2,NULL,0,&result))return false;
    unsigned type=result;
    args[1]=2;
    if(!call(property,args,2,NULL,0,&result))return false;
    int strength=(int32_t)result;
    uint32_t random=0;
    if(!invoke(0x3021f4,u16(actor+0x2522),u8(actor+0x2524),0,0,&random))return false;
    WaterBowDamageInput next=*input;
    next.random=(uint16_t)random;
    water_bow_natural(type,strength,next.random,&next.produced_element_flags,&next.produced_element);
    args[1]=1;
    if(!call(property,args,2,NULL,0,&result))return false;
    next.affinity=(int32_t)result;
    next.food30=water_db_element_food(actor,30);
    *input=next;return true;
}
static inline bool water_bow_equipment_capture(uint32_t actor,unsigned family,unsigned shot,
        unsigned charge,unsigned coating,uint32_t source_record_boost,WaterBowDamageInput *input) {
    if(family>4 || shot>=15 || charge>=4 || coating>=9)return false;
    uint32_t property=read32(read32(actor)+0x15c),raw=0,args[]={actor,0};
    if(!property || !call(property,args,2,NULL,0,&raw) || (int32_t)raw<0)return false;
    WaterBowDamageInput next={.arrow_power=water_bow_raw_scalar((uint16_t)raw),
        .equipment_flags=source_record_boost,.shot_index=shot,.charge=charge,
        .coating=coating,.equipment_present=true};
    if(!water_bow_equipment_flags(actor,family,&next.flags) ||
       !water_bow_equipment_refresh(actor,&next))return false;
    *input=next;return true;
}
