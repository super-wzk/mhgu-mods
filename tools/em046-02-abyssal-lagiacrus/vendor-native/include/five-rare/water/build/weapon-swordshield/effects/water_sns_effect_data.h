/* Exact shared JP96 QE resources/controllers; type1 original event lengths. */
typedef struct {unsigned motion,frame,selector;float below_surface,length;} WaterSnsTrailEvent;
static const WaterSnsTrailEvent water_sns_trail_events[]={
{1150,12,2,50,110},
{1150,14,1,50,90},
{1151,6,2,50,120},
{1151,6,1,50,120},
{1152,22,2,50,110},
{1152,24,1,50,100},
{1153,40,2,50,120},
{1153,42,1,50,100},
{1154,26,2,50,120},
{1154,32,1,50,120},
{1156,32,2,50,120},
{1156,34,1,50,120},
{1157,30,2,50,110},
{1157,34,1,50,110},
{1161,26,2,50,120},
{1161,32,1,50,120},
};
typedef struct {unsigned motion,frame,selector,pitch,spin;} WaterSnsModelEvent;
static const WaterSnsModelEvent water_sns_model_events[]={
{1060,20,0,0,16384},
{1061,20,0,0,49152},
{1062,20,0,0,0},
{1068,20,0,49152,0},
{1069,20,0,16384,0},
};
static const unsigned char water_sns_model0_alpha[]={0,63,127,191,255,255,255,255,255,255,255,255,255,255,255,212,170,127,84,42,0};
static const unsigned char water_sns_model11_alpha[]={0,63,127,191,255,255,235,215,196,176,156,137,117,98,78,58,39,19,0};
static const unsigned char water_sns_model10_alpha[]={0,42,84,127,84,42,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
