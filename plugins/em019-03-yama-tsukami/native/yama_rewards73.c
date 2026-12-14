/* User-requested full material bundle, NOT FU random quest probabilities.
 * Native REM caller provides at least five/four slots. Only our task and
 * exact resource records are recognized; ordinary draws keep the GU path.
 * Result claiming, stacking, full-box handling and saving stay native. */
EXPORT unsigned m73_reward_bundle(uint32_t *r)
{
 uint32_t quest=read32(MAIN+0x1838d28);quest=quest?read32(quest):0;
 if(!quest||read32(quest+0xe0)!=YAMA_QUEST_ID||!r[0]||r[1]||!r[2])return 0;
 const uint8_t*p=(const void*)(uintptr_t)r[2];
 unsigned first=*(const uint16_t*)(p+2),count=first==6016?5:first==6021?4:0;
 if(!count||r[3]<count||r[3]>8)return 0;
 for(unsigned k=0;k<count;k++)
  if(p[4*k]!=(count==5?20:25)||p[4*k+1]!=1||*(const uint16_t*)(p+4*k+2)!=first+k)return 0;
 if(p[4*count]!=255)return 0;
 uint16_t*out=*(uint16_t**)(uintptr_t)r[0];if(!out)return 0;
 /* The real caller clears its complete result row before invoking us.
  * Leave unused slots empty, so each material is awarded exactly once. */
 for(unsigned k=0;k<count;k++){out[2*k]=first+k;out[2*k+1]=1;}
 r[0]=count;return 1;
}

EXPORT unsigned m73_reward_from_caller(uint32_t caller,uint32_t output,uint32_t slot,
                                       const uint8_t*pool,uint32_t count,uint32_t flags,
                                       uint32_t*out_count)
{
 (void)flags;
 uint32_t ret=caller-MAIN;
 if(ret!=0x15d834u&&ret!=0x381e64u&&ret!=0x382fd8u&&ret!=0x387b00u&&ret!=0x506408u)return 0;
 uint32_t args[4]={output,slot,(uint32_t)(uintptr_t)pool,count};
 if(!m73_reward_bundle(args))return 0;
 if(out_count)*out_count=args[0];
 return 1;
}
