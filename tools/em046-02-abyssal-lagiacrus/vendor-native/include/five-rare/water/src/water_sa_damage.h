/* JP96 2860558: native construction with phial flag8 suppressed, followed
 * by source phial and critical stages, in that order. Source criticals
 * truncate the motion value before the independent shell's raw ratio.
 * GU property27/28 are real equipment phial identity/unmodified magnitude.
 */
static bool water_sa_status_slot(unsigned random,unsigned counter) {
 static const unsigned char slots[30]={0,1,0,0,0,0,1,0,1,1,1,0,0,0,1,0,0,1,0,0,0,0,1,1,0,1,0,0,0,0};
 return slots[(random+counter)%30]!=0;
}
static bool water_sa_contact_status(uint32_t a,uint32_t contact,unsigned flags,unsigned random,unsigned counter) {
 if(!(flags&2))return true;
 uint32_t fn=read32(read32(a)+0x15c),kind=0,amount=0,args[]={a,17};
 if(!fn || !call(fn,args,2,NULL,0,&kind))return false;
 if(kind<6 || kind>9)return true;
 args[1]=2;if(!call(fn,args,2,NULL,0,&amount))return false;
 static const unsigned bits[]={2,4,1,0x20000};
 bool active=(int16_t)amount>0 && water_sa_status_slot(random,counter);
 put32(contact+0x48,active?bits[kind-6]:0);put32(contact+0x4c,0);
 *(uint16_t*)(GB+contact+0x50)=active?(uint16_t)amount:0;
 return true;
}

/* 2860F84..28610DC uses the hunter seed modulo100, independently of the
 * ordinary status opportunity table/counter. GU's final consumers171848
 * and172EF8 defer this multiplication without the source signed16 step.
 * Fold it here and preserve their output marker at contact54 for effects. */
static int16_t water_sa_critical_value(int16_t value,int affinity,unsigned random,
 unsigned sharp,unsigned flags,unsigned *marker) {
 *marker=0;
 if(!(flags&4) || !sharp || !affinity)return value;
 unsigned chance=random%100;
 if(affinity>0 && chance<(unsigned)affinity) {
  *marker=2;return (int16_t)(int)(value*1.25f);
 }
 if(affinity<0 && chance<(unsigned)-affinity && value>0) {
  *marker=1;int16_t result=(int16_t)(int)(value*.75f);return result?result:1;
 }
 return value;
}
static bool water_sa_contact_critical(uint32_t a,uint32_t contact,unsigned flags,unsigned random) {
 uint32_t sharp=0,fn=0;
 int chance=(flags&4)?water_sa_effective_affinity(a):0;
 if((flags&16) && water_db_element_skill(a,91))chance=(int16_t)(chance+100);
 if(chance) {
  fn=read32(read32(a)+0x1fc);
  if(!fn || !call(fn,&a,1,NULL,0,&sharp))return false;
 }
 unsigned marker=0;
 *(int16_t*)(GB+contact+0x38)=water_sa_critical_value((int16_t)u16(contact+0x38),chance,random,sharp,flags,&marker);
 put32(contact+0x30,u32(contact+0x30)&~0x20000u);
 *(uint8_t*)(GB+contact+0x54)=(uint8_t)marker;
 return true;
}
static int16_t water_sa_shell_raw_value(int16_t physical,unsigned raw) {
 /* 2867648 cap700 ->27DAF74 fmuls ->fctiwz ->signed16 ->float. Native
  * HDP stores the same integral value as signed16, before final damage. */
 float ratio=(raw<700?raw:700)/100.f;
 return (int16_t)(int)(physical*ratio);
}
static bool water_sa_contact_shell_raw(uint32_t a,uint32_t contact) {
 unsigned raw=water_sa_effective_raw(a);
 *(int16_t*)(GB+contact+0x38)=water_sa_shell_raw_value((int16_t)u16(contact+0x38),(uint16_t)raw);
 /* 169548 returns1 when neither normal nor maximum raw is selected.
  * Keep main kind2 / secondary kind0 and the real hunter owner intact. */
 put32(contact+0x30,u32(contact+0x30)&~0x200020u);
 return true;
}
static bool water_sa_contact_phial(uint32_t a,uint32_t contact,unsigned flags,unsigned random,unsigned counter) {
 if(!(flags&8))return true;
 uint32_t fn=read32(read32(a)+0x15c),kind=0,amount=0;
 uint32_t query[]={a,27};
 if(!fn || !call(fn,query,2,NULL,0,&kind) || kind>5)return false;
 uint32_t element=u32(contact+0x48);float strength=u16(contact+0x50);
 if(kind==0) {
  *(int16_t*)(GB+contact+0x38)=(int16_t)((int16_t)u16(contact+0x38)*1.2f);
 } else if(kind==1) {
  if(element && strength>0)*(uint16_t*)(GB+contact+0x50)=(uint16_t)(strength*1.25f);
 } else if((flags&2) && (kind==3 || water_sa_status_slot(random,counter))) {
  query[1]=28;if(!call(fn,query,2,NULL,0,&amount))return false;
  int magnitude=(int16_t)amount;
  if(magnitude<0)magnitude=-magnitude;
  if(kind==4) {
   /* Punishing Draw201 preserves the draw attack's original status. */
   if((flags&16) && (water_db_element_skill(a,92) || water_db_element_skill(a,314)))return true;
   element=(element&0xfffdfff8u)|0x800000u;
   *(uint8_t*)(GB+contact+0x59)=(uint8_t)(magnitude>0?magnitude:1);
   *(uint8_t*)(GB+contact+0x56)=5;
  } else {
   unsigned status=kind==2?4:kind==5?2:128;
   /* 2860118 property17/16 is already signed16 before the second skill
    * pass. The status branches truncate then keep their low8 bits. */
   float value=water_db_element_second(a,status,(int16_t)magnitude);
   int v=(int16_t)(int)value;
   /* JP28608F8 fsel(-value,1,value) preserves positive fractions;
    * native uint16 storage truncates only afterward (e.g. .9 ->0). */
   strength=kind==3?(value>0?value:1):(v>0?(v&255):1);
   if(kind==3)element=128;
   else element=(element&(kind==2?0xfefdfffcu:0xfefdfffau))|status;
   *(uint16_t*)(GB+contact+0x50)=(uint16_t)strength;
  }
  put32(contact+0x48,element);put32(contact+0x4c,0);
  if(element)*(uint8_t*)(GB+contact+0x58)=10;
 }
 return true;
}

static bool water_sa_base_status(unsigned flags,unsigned random,unsigned counter) {
 return water_sa_contact_status(s.actor,s.actor+0x3020,flags,random,counter);
}
static bool water_sa_phial_contact(unsigned flags,unsigned random,unsigned counter) {
 return water_sa_contact_phial(s.actor,s.actor+0x3020,flags,random,counter);
}
