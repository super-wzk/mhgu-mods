/* JP96 late updater; original source frames. */
typedef struct {unsigned motion,frame,selector;float below_surface;} WaterLsTrailEvent;
static const WaterLsTrailEvent water_ls_trail_events[]={
{1173,10,8,0},
{1173,14,9,0},
{1173,16,5,0},
{1173,24,7,0},
{1173,38,16,0},
{1150,54,2,50},
{1150,60,1,50},
{1152,30,2,50},
{1152,36,1,50},
{1153,46,2,50},
{1153,52,1,50},
{1155,36,2,50},
{1155,42,1,50},
{1156,18,1,50},
{1156,20,2,50},
{1157,98,2,50},
{1157,102,1,50},
{1174,32,1,50},
{1174,32,2,50},
{1175,32,1,50},
{1175,32,2,50},
};
typedef struct {unsigned motion,frame,selector,pitch,spin;} WaterLsModelEvent;
static const WaterLsModelEvent water_ls_model_events[]={
{1060,20,0,0,16384},
{1061,20,0,0,49152},
{1062,20,0,0,0},
{1068,20,0,49152,0},
{1069,20,0,16384,0},
{1152,40,11,0,32768},
{1173,20,10,0,32768},
{1174,40,11,0,49152},
{1175,40,11,0,16384},
};
static const unsigned char water_ls_model0_alpha[]={0,63,127,191,255,255,255,255,255,255,255,255,255,255,255,212,170,127,84,42,0};
static const unsigned char water_ls_model11_alpha[]={0,63,127,191,255,255,235,215,196,176,156,137,117,98,78,58,39,19,0};
static const unsigned char water_ls_model10_alpha[]={0,42,84,127,84,42,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
