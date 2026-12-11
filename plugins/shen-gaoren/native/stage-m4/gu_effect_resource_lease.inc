/* Shared GU lease implementation; per-family paths/layout/names supplied by includer. */
typedef struct {
 unsigned state,error,manager,effects,materials,res[PR_COUNT],acquired,handle;
 unsigned gets,releases,polls,detail;
} ShenProjectileResources;
ShenProjectileResources shen_projectile_resources;
static int pr_error(unsigned code,unsigned detail) {
 shen_projectile_resources.state=3;shen_projectile_resources.error=code;
 shen_projectile_resources.detail=detail;return -1;
}
static int pr_stable(void) {
 ShenProjectileResources*s=&shen_projectile_resources;
 return s->manager==PR(unsigned,SHEN_GAME_BASE+0x2126a64,0)&&
 s->effects==PR(unsigned,SHEN_GAME_BASE+0x188a0d4,0)&&s->materials==PR(unsigned,SHEN_GAME_BASE+0x2126554,0);
}
static int pr_registry(void) {
 ShenProjectileResources*s=&shen_projectile_resources;unsigned i=PR(unsigned,s->handle,4);
 unsigned cap=PR(unsigned,s->effects,0x5c),tab=PR(unsigned,s->effects,0x60);
 unsigned handles=PR(unsigned,s->effects,0x64),refs=PR(unsigned,s->effects,0x68);
 return i<cap && tab && handles && refs && i<(0xffffffffu-handles)/8 &&
 s->handle==handles+8*i && PR(unsigned,tab,4*i)==s->res[PR_COUNT-1] && PR(unsigned,refs,4*i);
}
int shen_projectile_resources_poll(void) {
 ShenProjectileResources*s=&shen_projectile_resources;s->polls++;
 if(s->state==3)return -1;
 if(!s->manager) {
  s->manager=PR(unsigned,SHEN_GAME_BASE+0x2126a64,0);
  s->effects=PR(unsigned,SHEN_GAME_BASE+0x188a0d4,0);s->materials=PR(unsigned,SHEN_GAME_BASE+0x2126554,0);
  if(!s->manager||!s->effects||!s->materials){s->manager=s->effects=s->materials=0;return 0;}
 }
 if(!pr_stable())return pr_error(1,0);
 unsigned vt=PR(unsigned,s->manager,0),fn=PR(unsigned,vt,0x30);
 if(!fn)return pr_error(2,0);
 for(unsigned k=0;k<PR_COUNT;k++)if(!(s->acquired&(1u<<k))) {
  s->res[k]=((unsigned(*)(unsigned,unsigned,const char*,unsigned))fn)(s->manager,SHEN_GAME_BASE+pr_dti[k],pr_path[k],1);
  s->gets++;if(!s->res[k])return pr_error(3,k);s->acquired|=1u<<k;
 }
 s->state=1;
 for(unsigned k=0;k<PR_COUNT;k++) {
  unsigned p=s->res[k],f=PR(unsigned char,p,0x50);
  if(PR(unsigned,p,0)!=SHEN_GAME_BASE+pr_vt[k] || (f&0x50))return pr_error(4,k);
  if(!(f&1))return 0;
 }
 for(unsigned k=0;k<PR_MODEL_COUNT;k++) {
  unsigned tex=s->res[pr_texture[k]],mrl=s->res[PR_TEXTURE_COUNT+3*k],mod=s->res[PR_TEXTURE_COUNT+1+3*k],efl=s->res[PR_TEXTURE_COUNT+2+3*k];
  if(!PR(unsigned,tex,0xd0)||!PR(unsigned,tex,0xdc)||!PR(unsigned,tex,0xe0))return 0;
  unsigned data=PR(unsigned,mrl,0x64),cache=PR(unsigned,mrl,0x68);
  if(!data || PR(unsigned,data,8)!=1 || PR(unsigned,data,12)!=1)return pr_error(5,k);
  unsigned tt=PR(unsigned,data,0x14);
  if(!tt||PR(unsigned,tt,4)!=tex||!cache)return pr_error(6,k);
  unsigned material=PR(unsigned,cache,0);if(!material)return 0;
  unsigned mats=PR(unsigned,mod,0x214);
  if(PR(unsigned,mod,0x210)!=mrl||PR(unsigned,mod,0x84)!=1||!mats||PR(unsigned,mats,0)!=material)return pr_error(7,k);
  unsigned mf=PR(unsigned,PR(unsigned,s->materials,0),0x6c);if(!mf)return pr_error(8,k);
  if(!((unsigned(*)(unsigned,unsigned))mf)(s->materials,material)||!PR(unsigned,mod,0xa0)||!PR(unsigned,mod,0xa4))return 0;
  unsigned entry=PR(unsigned,efl,0x70);
  if(!entry||PR(unsigned short,efl,0x74)!=1||(PR(unsigned,entry,0)&0x10)||PR(unsigned,entry,0x18)!=mod)return pr_error(9,k);
 }
 unsigned pel=s->res[PR_COUNT-1],table=PR(unsigned,pel,0x9c);
 if(PR(unsigned,pel,0x68)||PR(unsigned,pel,0x7c)||PR(unsigned,pel,0x90)!=PR_MODEL_COUNT||!table)return pr_error(10,0);
 for(unsigned k=0;k<PR_MODEL_COUNT;k++) {
  unsigned e=PR(unsigned,table,4*k);if(!e||PR(unsigned short,e,0x50)!=k)return pr_error(11,k);
  unsigned name=PR(unsigned,e,0x14),cached=PR(unsigned,e,12);
  if(!name||(cached&&cached!=s->res[PR_TEXTURE_COUNT+2+3*k]))return pr_error(12,k);
  const char *expected=pr_path[PR_TEXTURE_COUNT+2+3*k];unsigned n=0;
  do{if(PR(unsigned char,name,8+n)!=(unsigned char)expected[n])return pr_error(13,k);}while(expected[n++]);
 }
 if(!s->handle)s->handle=((unsigned(*)(unsigned,unsigned))(SHEN_GAME_BASE+0x3268d8))(s->effects,pel);
 if(!s->handle||!pr_registry())return pr_error(14,0);
 s->state=2;return 1;
}
unsigned shen_projectile_resources_close(unsigned outstanding) {
 ShenProjectileResources*s=&shen_projectile_resources;
 if(outstanding)return 0;
 if(s->manager&&!pr_stable())return 0;
 if(s->handle) {
  if(!pr_registry())return 0;
  ((void(*)(unsigned,unsigned))(SHEN_GAME_BASE+0x326c78))(s->effects,s->handle);s->handle=0;
 }
 for(int k=PR_COUNT-1;k>=0;k--)if(s->acquired&(1u<<k)) {
  ((void(*)(unsigned))(SHEN_GAME_BASE+0x887660))(s->res[k]);s->res[k]=0;
  s->acquired&=~(1u<<k);s->releases++;
 }
 s->state=0;s->error=0;s->manager=s->effects=s->materials=0;return 1;
}
