/* Species55 FU09ACD0F8 accrual /09ACCB18 admission.
 * Service results are FU-normalized inputs, never GU action-number aliases.
 * Admission writes6D9/4BB/4B5; it does NOT write candidate503 or target504.
 * The10 interrupt and12 notice VM consumers are separate responsibilities.
 */
typedef struct {
    unsigned present,band,sector,category,skill15,target_kind,suppressed;
    int threshold;
} FuHunterAlertInput;
static const int fu_alert_thresholds[4]={50000,30000,20000,20000};
static const int fu_alert_base[4]={33,20,6,3};
static const int fu_alert_extra[4][5][4]={
    {{167,-20,-6,-3},{167,0,-6,-3},{29967,13,0,0},
     {29967,320,94,3},{29967,14967,194,5}},
    {{167,-20,-6,-3},{167,-10,-6,-3},{29967,13,0,0},
     {29967,230,94,3},{29967,320,194,5}},
    {{167,-20,-6,-3},{167,-20,-6,-3},{29967,13,0,0},
     {29967,230,94,3},{29967,320,194,5}},
    {{167,-20,-6,-3},{167,-20,-6,-3},{29967,-20,-6,-3},
     {29967,13,0,0},{29967,230,94,3}}
};
void shen_hunter_alert_add(int *value,const FuHunterAlertInput *in) {
    if(!in->present || *value>=in->threshold || in->suppressed ||
       (unsigned char)in->target_kind)return;
    unsigned category=(unsigned char)in->category,band=(unsigned char)in->band;
    int sector=(signed char)in->sector;
    /* Caller domain: the source sensor only requests bands0..3, and the
     * original player-category function only returns0..4. */
    if(category>4 || band>3)return;
    if((unsigned char)in->skill15==1 && category!=4)return;
    if(sector<0 || sector>4)return;
    if(sector==1 && !category)return;
    if(sector==2 && category<2)return;
    if(sector==3 && category<3)return;
    unsigned table=sector==4?0:(unsigned)sector;
    *value=(int)((unsigned)*value+(unsigned)fu_alert_base[band]+
                 (unsigned)fu_alert_extra[table][category][band]);
}
typedef struct {
    int value[4];
    unsigned admitted_mask,wake,pending;
} FuHunterAlertState;
typedef struct {
    unsigned target_kind,suppressed,protect523,near_mask;
    int threshold;
} FuHunterAlertAdmission;
void shen_hunter_alert_admit(FuHunterAlertState *s,const FuHunterAlertAdmission *in) {
    for(unsigned i=0;i<4;i++) {
        if(in->suppressed || (unsigned char)in->target_kind==1 ||
           (unsigned char)in->protect523 || s->value[i]<in->threshold ||
           !((unsigned char)in->near_mask&(1u<<i)))continue;
        s->wake=1;s->pending=(unsigned char)(s->pending|0x10u);
        s->admitted_mask=(unsigned char)(s->admitted_mask|(1u<<i));s->value[i]=0;
    }
}
/* Original09AD2DF0 and08865C88, with the source player's280/288 fields.
 * This is not a GU field-offset mapping. */
unsigned shen_hunter_alert_category(unsigned pose,unsigned flags) {
    pose=(unsigned char)pose;
    if(pose==1)return (flags&0x0201020bu)!=0;
    if(pose==0 || pose==2 || pose==3) {
        if(flags&0x02000200u)return 4;
        return flags&0x1000bu?3:2;
    }
    return 0;
}
