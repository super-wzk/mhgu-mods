/* JP96 28670D4 /28602F4. Inputs are unmodified equipment and active
 * producers, never GU's already calculated raw/affinity properties. */
typedef struct {
 unsigned base,charm,talon,booster,up,down,challenger,peak,fortify,deaths,song;
 int buff1,buff2,hp,maxhp;
 unsigned heroics,worry,adrenaline;
} WaterSaRaw;
static unsigned water_sa_raw_value(const WaterSaRaw *x) {
 float v=(float)x->base;
 if(x->charm)v+=6;
 if(x->talon)v+=9;
 v+=x->buff1;v+=x->buff2;
 if(x->booster)v+=3;
 v+=x->up;v-=x->down;
 if(x->challenger)v+=x->challenger==1?10:25;
 if(x->peak)v+=20;
 if(x->fortify && x->deaths)v*=x->deaths>=2?1.2f:1.1f;
 if(x->song==1)v*=1.1f;
 else if(x->song==2 || x->song==5)v*=1.15f;
 else if(x->song==6)v*=1.2f;
 if(x->hp<=10 && x->heroics)v*=1.35f;
 else if((float)x->hp/(float)x->maxhp<=.4f) {
  if(x->worry)v*=.7f;
  else if(x->adrenaline)v*=1.3f;
 }
 if(v<=0)v=1;
 /* Actual constant1007D720 is3F666666 (.9), not GU's truncation or .5. */
 v+=.9f;
 if(v>=750)v=750;
 return (uint16_t)(int)v;
}
static int16_t water_sa_affinity_value(int16_t base,int eye,unsigned song,
 unsigned challenger,unsigned latent) {
 int16_t v=(int16_t)(base+eye);
 if(song)v=(int16_t)(v+(song==2?20:15));
 if(challenger)v=(int16_t)(v+(challenger==1?10:20));
 if(latent)v=(int16_t)(v+(latent==1?30:50));
 return v;
}
