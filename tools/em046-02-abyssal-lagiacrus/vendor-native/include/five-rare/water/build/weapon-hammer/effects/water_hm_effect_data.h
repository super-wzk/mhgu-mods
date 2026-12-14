/* JP96 late updater; original source frames. */
typedef struct {unsigned motion,frame,selector;float below_surface;} WaterHmTrailEvent;
static const WaterHmTrailEvent water_hm_trail_events[]={
{1151,18,0,50},
{1151,24,1,50},
{1152,40,0,50},
{1152,46,1,50},
{1153,26,0,50},
{1153,30,1,50},
{1157,18,0,50},
{1157,24,1,50},
{1158,16,0,50},
{1158,22,1,50},
{1160,18,0,50},
{1160,24,1,50},
{1163,32,0,50},
{1163,38,1,50},
{1164,28,0,50},
{1164,34,1,50},
};
typedef struct {unsigned motion,frame,selector,pitch,spin;} WaterHmModelEvent;
static const WaterHmModelEvent water_hm_model_events[]={
{1060,20,0,0,16384},
{1061,20,0,0,49152},
{1062,20,0,0,0},
{1068,20,0,49152,0},
{1069,20,0,16384,0},
};
