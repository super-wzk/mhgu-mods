/* Visible DEBUG point trails using a private appended one-shot PEL record.
 * No attack/terrain/timer writes. Never retain a borrowed effect pointer.
 * Assets and IDs exist only in the separate attack-lab profile. Not FU acid. */
#define F(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
unsigned shen_lab_fx_requested,shen_lab_fx_created,shen_lab_fx_failed;
void shen_lab_point(unsigned base,void *owner,const float *position,unsigned marker) {
    if(!owner || !position || !(F(unsigned,owner,12)&7) ||
       (F(unsigned,owner,12)&7)>2)return;
    void *record=F(void *,owner,0x1428);
    if(!record || F(int,record,0x370)<=0)return;
    void *pel=F(void *,owner,0xb624);
    if(!pel){shen_lab_fx_failed++;return;}
    unsigned char request[256] __attribute__((aligned(16)));
    ((void (*)(void *))(base+0x40b10))(request);
    F(unsigned,request,0x1c)|=1u;
    F(unsigned char,request,0xc)=F(unsigned char,owner,0x1054);
    for(unsigned i=0;i<3;i++)F(float,request,0xc0+4*i)=position[i];
    F(float,request,0xcc)=0;
    shen_lab_fx_requested++;
    void *effect=((void *(*)(void *,void *,unsigned,unsigned,void *,void *))(base+0x53b500))(
        owner,pel,2,marker?32761:32760,request,F(void *,owner,0xb628));
    if(effect)shen_lab_fx_created++;else shen_lab_fx_failed++;
    ((void (*)(void *))(base+0x40b50))(request);
}
void shen_lab_marker(unsigned base,void *owner) {
    /* Fixed approximate ground-crossing reference, not an automatic hit.
     * Exact live flight positions remain visible in the moving trail. */
    const float position[3]={-300.f,10.f,1800.f};
    shen_lab_point(base,owner,position,1);
}
