/* FU09ACD0F8: species58 alert accumulation. Data:09BC81C0, shared
 * threshold09BC8060. Inputs are audited activity categories, not GU action IDs.
 * This updates the source counter; alert-consumer/interrupt dispatch remains
 * a separate contract. No animation, damage or acquisition weight is changed. */
static const int yama_alert_threshold79[4]={50000,30000,20000,20000};
static const int yama_alert_base79[4]={33,20,6,3};
static const int yama_alert_modifier79[4][5][4]={
 {{167,-20,-6,-3},{167,0,-6,-3},{29967,13,0,0},{29967,320,94,3},{29967,14967,194,5}},
 {{167,-20,-6,-3},{167,-10,-6,-3},{29967,13,0,0},{29967,230,94,3},{29967,320,194,5}},
 {{167,-20,-6,-3},{167,-20,-6,-3},{29967,13,0,0},{29967,230,94,3},{29967,320,194,5}},
 {{167,-20,-6,-3},{167,-20,-6,-3},{29967,-20,-6,-3},{29967,13,0,0},{29967,230,94,3}}
};
/* Return0: gated/no update;1: applied;2: unresolved input. Source arithmetic
 * uses wrapping addu, with no post-add saturation at the threshold. */
EXPORT unsigned yama_source_alert79(int *counter,unsigned setting,unsigned control,
 unsigned mode,unsigned present,int category,unsigned sneak,unsigned band,unsigned sector){
 if(!present)return 0;
 if(setting>=4)return 2;
 if(*counter>=yama_alert_threshold79[setting]||(control&0xf0u)||mode)return 0;
 if(category<0||category>4||band>=4||sector>4)return 2;
 if(sneak&&category!=4)return 0;
 if(sector>0&&sector<4&&(unsigned)category<sector)return 0;
 unsigned row=sector==4?0:sector;
 *counter=(int)((uint32_t)*counter+(uint32_t)yama_alert_base79[band]+
   (uint32_t)yama_alert_modifier79[row][category][band]);
 return 1;
}
