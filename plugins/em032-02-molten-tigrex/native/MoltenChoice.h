#pragma once
// Only requests whose concrete slot depends on this decision's target or
// fatigue. The EMC PC, macro stack and frame clock are never advanced here.
// GU 76154/76218: groups 1 and 7 are both outside mask 0x3df00.
static int needs_choice(U g,U n){
 return (g==1&&n==0)||(g==7&&(n==22||n==93||n==101||n==99||n==102||n==121));
}
#define CALL1(fn) GU(U(*)(U),fn)(a)
#define CALL2(fn,x) GU(U(*)(U,U),fn)(a,x)
#define CALL3(fn,x,y) GU(U(*)(U,U,U),fn)(a,x,y)
#define HALF(a,o) GET(uint16_t,a,o)
// 762C8..763D0. Use the game's own mutations once, including BD184's
// status mask, before the selector reads fatigue. Never roll a target twice.
static void prepare_condition(U a){
 U r=RECORD(a);
 if(BYTE(r,0x505)==3){
  if(HALF(r,0x508))CALL2(0xbd184,0);
 }else if(BYTE(r,0x505)==1&&!CALL1(0x8172c)&&!CALL2(0x7fc08,4)&&
          !CALL1(0x81774)&&!CALL2(0x7fc08,16)&&!CALL1(0x81790)){
  CALL2(0xbd184,2);
 }
 r=RECORD(a);
 if(BYTE(a,0x7420)&&BYTE(r,0x518)&&GET(float,r,0x514)==0.f&&(WORD(a,0x1408)&0x4000)){
  WORD(a,0x1408)&=~0x4000u;
  if(BYTE(a,0xb5f4)!=27)CALL2(0xba874,BYTE(r,0x518)==1);
 }
}
// E23938 resolves the original arguments. Private offsets are per instance.
// All variant pairs stabilize on a second lookup, as at 764CC/764D8.
extern U part_request(U,U,U);
__attribute__((noinline)) static U choose_move(ClState*s,B group,B slot){
 U *previous=cl_offsets;cl_offsets=s->offsets;
 B old;
 do{old=slot;part_request(s->actor,(U)&group,(U)&slot);}while(old!=slot);
 cl_offsets=previous;
 return slot;
}
// 7650C..76614. The target override is deliberately AFTER choosing the
// direction. Packet fields, stamina lookup and the executor see the same ID.
static U publish_choice(U a,U g,U n,U mode){
 if((WORD(a,0x1408)&0x100)&&BYTE(a,0x7420)){
  U r=RECORD(a);
  for(U j=0;j<12;j+=4)WORD(r,0x1d0+j)=WORD(a,0xba60+j);
  WORD(r,0x1dc)=0;
 }
 U seed=GU(U(*)(void),0x496f0)();
 if(BYTE(a,0x7420)){
  if(!(WORD(a,0x1408)&0x100)&&CALL1(0x825fc)==12)WORD(a,0x1404)|=0x4000;
  else WORD(a,0x1404)&=~0x4000u;
 }
 if(mode!=1&&(BYTE(RECORD(a),0x1a8)&8)){
  BYTE(a,0x73eb)=g;BYTE(a,0x73ec)=n;HALF(a,0x73ee)=seed;
  CALL1(0xcafe8);BYTE(a,0x7428)=4;
 }
 return seed;
}
// Common status cleanup from 76614..76798. Conditions are evaluated in
// priority order on the final action, never on the unresolved request.
static void clear_conflicts(U a,U g,U n){
 CALL1(0x7e084);
 if(BYTE(RECORD(a),0x522))CALL3(0xbd614,0,BYTE(a,0x1054));
 else CALL3(0xbd614,1,0);
 CALL1(0xbd504);CALL1(0xbd52c);CALL1(0xbd558);CALL1(0xbd584);CALL1(0xbd598);
 BYTE(a,0x7587)=0;
 U r=RECORD(a);
 BYTE(r,0x3a5)=0;BYTE(r,0x2bc)=0;BYTE(r,0x504)=0;BYTE(a,0x73f2)=0;
 GET(float,r,0x910)=1.f;GET(float,r,0x914)=1.f;
 CALL2(0xc267c,2);
 if(!CALL3(0x80728,g,n)&&CALL2(0xa1fc8,4)==1)CALL1(0xa2c94);
 if(!CALL3(0x80800,g,n)&&CALL2(0xa1fc8,1)==1)CALL1(0xa29d0);
 if(!CALL3(0x809fc,g,n)&&CALL2(0xa1fc8,8)==1)CALL1(0xa3960);
 if(!CALL3(0x80a20,g,n)&&CALL2(0xa1fc8,16)==1)CALL1(0xa2f80);
}
// 767F8..768F8. Call the two CommonLarge reset services via their actual
// public methods. They do not select a move. 755B4 is the single commit.
__attribute__((noinline)) static void commit_choice(U a,U g,U n,U seed,U mode){
 clear_conflicts(a,g,n);
 U r=RECORD(a);
 BYTE(r,0x24a)=3;BYTE(a,0x73e4)=0;
 BYTE(r,0x5ea7)=(mode==1||BYTE(a,0x7420))?1:2;
 BYTE(r,0x1a1)=0;BYTE(r,0x1a2)=0;BYTE(r,0x1a3)=0;
 BYTE(a,0x73e0)=g;BYTE(a,0x73e1)=n;HALF(a,0x73e8)=seed;
 ((void(*)(U))WORD(WORD(a,0),0x16c))(a);
 ((void(*)(U))WORD(WORD(a,0),0x368))(a);
 BYTE(a,0xb5fa)=0;
 U origin=WORD(g_main_base,0x1838b4c);
 for(U j=0;j<12;j+=4)WORD(a,0xb600+j)=WORD(origin,j);
 WORD(a,0xb60c)=0;
 CALL3(0x755b4,g,n);
 CALL2(0xa7e84,0);
}
// Only Normal, Interrupt and Force refresh targets. Event/Sync retain GU's
// seed, status and transport path and can resolve with the existing sample.
__attribute__((noinline)) static U produce_move(ClState*s,U g,U n,U mode){
 U a=s->actor;
 if(mode==2||mode==4)return choose_move(s,g,n);
 WORD(a,0x13f8)=0;BYTE(a,0x73e5)=0;GET(float,a,0xb7f0)=1.f;
 WORD(a,0x1404)&=~0x180000u;
 WORD(a,0x1408)&=0xefff5ffe;
 if(!BYTE(a,0xb5f7)&&BYTE(a,0x73e0)==13)CALL1(0xb2d2c);
 if(mode!=1)prepare_condition(a);
 if(!BYTE(a,0x73e4)){
  BYTE(a,0x73e2)=BYTE(a,0x73e0);BYTE(a,0x73e3)=BYTE(a,0x73e1);
 }
 CALL3(0xc46c8,0,0);
 CALL3(0xc46c8,0,1);
 if(mode==1||BYTE(a,0x7420))n=choose_move(s,g,n);
 plan_move(s,g,n);
 U seed=publish_choice(a,g,n,mode);
 commit_choice(a,g,n,seed,mode);
 // SDK Block stops the pending original dispatch. The request was already
 // consumed above. No second call to 76154 and no extra EMC schedule.
 return 0x10000u;
}
#undef HALF
#undef CALL1
#undef CALL2
#undef CALL3
