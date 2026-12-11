/* Resolve the tower's battle STQR through the same native cache as Shen. */
static uint32_t yama_bgm_stqr;

static int yama_bgm_quest(void){
 uint32_t q=read32(MAIN+0x1838d28);
 q=q?read32(q):0;
 return q&&read32(q+0xe0)==YAMA_QUEST_ID;
}

static uint32_t yama_bgm_resource(void){
 if(!yama_bgm_quest())return 0;
 if(yama_bgm_stqr)return yama_bgm_stqr;
 uint32_t rm=read32(MAIN+0x2126a64);
 if(!rm)return 0;
 uint32_t lookup=read32(read32(rm)+0x38);
 yama_bgm_stqr=((uint32_t(*)(uint32_t,uint32_t,uint32_t,uint32_t))lookup)(rm,lookup,0x1c151e8cu,0x167dbbffu);
 return yama_bgm_stqr;
}

static void yama_bgm_release(void){
 if(!yama_bgm_stqr)return;
 ((void(*)(uint32_t))(MAIN+0x887660))(yama_bgm_stqr);
 yama_bgm_stqr=0;
}

EXPORT unsigned yama_bgm_select(uint32_t controller,const uint16_t*boss,uint8_t*has,unsigned*id){
 (void)controller;
 if(!boss||boss[0]!=0x0313||!has||!id||!yama_bgm_resource())return 0;
 *has=1;*id=0x9e0u;return 1;
}

EXPORT unsigned yama_bgm_default(unsigned id){
 return yama_bgm_resource()?0x9e1u:id;
}

EXPORT uint32_t yama_bgm_sequence(uint32_t resource,unsigned id){
 if(id!=0x9e0u&&id!=0x9e1u)return resource;
 uint32_t custom=yama_bgm_resource();
 return custom?custom:resource;
}

EXPORT unsigned yama_map_layer(uint32_t map,unsigned view){
 if(!yama_bgm_quest())return 0;
 unsigned stage=read32(map+0x94);
 if(stage!=2&&stage!=90)return 0;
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
