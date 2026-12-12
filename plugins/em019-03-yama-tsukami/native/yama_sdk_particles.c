#include <stdint.h>

#define YSR_API __attribute__((visibility("default")))
#define YSR_CAPACITY 32u

extern unsigned yama_fx_emit(unsigned bank,unsigned route,unsigned token,unsigned index,const float *xyz);
extern unsigned yama_fx_live(unsigned index,unsigned unit,unsigned token);
extern unsigned yama_fx_publish(unsigned index,unsigned unit,unsigned token,const float *matrix,unsigned color,unsigned billboard);
extern void yama_fx_stop(unsigned unit);

typedef struct {
 uint32_t owner,generation,token,kind,unit;
} YamaStormRenderSlot;

static YamaStormRenderSlot ysr_slots[YSR_CAPACITY];
static uint32_t ysr_latest_token;

static int ysr_live(YamaStormRenderSlot*s){
 if(!s->token)return 0;
 if(yama_fx_live(s-ysr_slots,s->unit,s->token))return 1;
 *s=(YamaStormRenderSlot){0};
 return 0;
}

static YamaStormRenderSlot*ysr_token(uint32_t token){
 if(!token)return 0;
 for(unsigned k=0;k<YSR_CAPACITY;k++)
  if(ysr_slots[k].token==token&&ysr_live(&ysr_slots[k]))return &ysr_slots[k];
 return 0;
}

static uint32_t yama_storm_native_create(uint32_t owner,uint32_t generation,uint32_t token,uint32_t kind,uint32_t bank){
 if(!owner||!generation||token<=ysr_latest_token||kind>1)return 0;
 for(unsigned k=0;k<YSR_CAPACITY;k++)if(!ysr_live(&ysr_slots[k])){
  uint32_t unit=yama_fx_emit(bank,kind,token,k,(const float*)(uintptr_t)(owner+0x40));
  if(!unit)return 0;
  ysr_slots[k]=(YamaStormRenderSlot){.owner=owner,.generation=generation,.token=token,.kind=kind,.unit=unit};
  ysr_latest_token=token;
  return unit;
 }
 return 0;
}

static void yama_storm_native_stop(uint32_t token){
 YamaStormRenderSlot*s=ysr_token(token);
 if(!s)return;
 uint32_t unit=s->unit;
 *s=(YamaStormRenderSlot){0};
 yama_fx_stop(unit);
}

static uint32_t yama_storm_render_publish(uint32_t token,uint32_t generation,const float*matrix,uint32_t color){
 YamaStormRenderSlot*s=ysr_token(token);
 return s&&s->generation==generation&&yama_fx_publish(s-ysr_slots,s->unit,s->token,matrix,color,0);
}

static uint32_t yama_storm_render_publish_billboard(uint32_t token,uint32_t generation,const float*matrix,uint32_t color){
 YamaStormRenderSlot*s=ysr_token(token);
 return s&&s->generation==generation&&s->kind==1&&yama_fx_publish(s-ysr_slots,s->unit,s->token,matrix,color,1);
}

static uint32_t yama_storm_render_outstanding(uint32_t owner,uint32_t generation){
 uint32_t count=0;
 for(unsigned k=0;k<YSR_CAPACITY;k++)
  if(ysr_slots[k].owner==owner&&ysr_slots[k].generation==generation&&ysr_live(&ysr_slots[k]))count++;
 return count;
}

YSR_API uint32_t yama_fx_billboard(uint32_t camera,float*matrix){
 if(!camera||!(*(const uint32_t*)(uintptr_t)(camera+0xd7c)&~15u))return 0;
 float basis[16],local[16];
 for(unsigned k=0;k<16;k++)local[k]=matrix[k];
 ((void(*)(float*,uint32_t))(uintptr_t)(YSR_MAIN+0xa57e4cu))(basis,camera);
 for(unsigned col=0;col<3;col++)for(unsigned row=0;row<3;row++){
  float value=0.f;
  for(unsigned n=0;n<3;n++)value+=basis[n*4+row]*local[col*4+n];
  matrix[col*4+row]=value;
 }
 return 1;
}
