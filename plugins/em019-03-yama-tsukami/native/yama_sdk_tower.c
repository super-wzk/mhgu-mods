/* Tower quest scope and HUD map hooks. Music routing uses SDK mhgu::BattleBgmV1 (BBG1). */
EXPORT unsigned yama_bgm_quest(void){
 uint32_t q=read32(MAIN+0x1838d28);
 q=q?read32(q):0;
 return (unsigned)(q&&read32(q+0xe0)==YAMA_QUEST_ID);
}

static int yama_tower_map(uint32_t map){
 unsigned stage=read32(map+0x94);
 return (stage==YAMA_TOWER_CARRIER||stage==90u)&&yama_bgm_quest();
}

EXPORT unsigned yama_hide_delivery_cat(void){
 return yama_bgm_quest();
}

EXPORT const uint32_t*yama_whole_map_record(const uint32_t*source,uint32_t map){
 if(!source||!yama_tower_map(map))return source;
 static uint32_t record[17];
 const int32_t*dimensions=((const int32_t*(*)(void))(MAIN+0x50094c))();
 for(unsigned i=0;i<17;i++)record[i]=source[i];
 float*projection=(float*)(void*)(record+13);
 projection[0]=(float)dimensions[0]/43860.f;
 projection[1]=(float)dimensions[1]/43860.f;
 projection[2]=0.f;
 projection[3]=0.f;
 return record;
}

EXPORT const uint32_t*yama_area_map_record(const uint32_t*source,uint32_t map){
 if(!source||!yama_tower_map(map))return source;
 unsigned area=read32(map+0x98);
 if(area>=8)return source;
 // The converted per-area atlas still uses the original stage-1 projection.
 const uint32_t*const*retail=(const uint32_t*const*)(MAIN+0x1774dec);
 const uint32_t*projection=retail[14+area];
 static uint32_t records[8][13];
 uint32_t*record=records[area];
 for(unsigned i=0;i<11;i++)record[i]=source[i];
 record[11]=projection[11];
 record[12]=projection[12];
 return record;
}

EXPORT unsigned yama_map_layer(uint32_t map,unsigned view){
 if(!yama_tower_map(map))return 0;
 uint32_t manager=read32(MAIN+0x2126f48),player=manager?read32(manager+0x58):0;
 if(!player)return 0;
 unsigned area=byte(player+0x1054);
 if(area>=8)return 0;
 void(*show)(uint32_t,unsigned,unsigned,unsigned)=(void*)(MAIN+0x56e530);
 unsigned upper=area>2;
 show(map,view,read32(map+0xa4),upper);
 show(map,view,read32(map+0xa8),!upper);
 return 1;
}
