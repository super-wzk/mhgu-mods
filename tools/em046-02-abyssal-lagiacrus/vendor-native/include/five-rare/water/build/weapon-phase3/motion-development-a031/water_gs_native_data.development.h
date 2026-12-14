/* JP96 timing/power, GU native blade/kick/side-blow shapes and damage types. */
typedef struct {unsigned source_row;int delay,duration;unsigned power,template,contact;} WaterGsAttack;
static const WaterGsAttack water_gs_attacks[]={
{4,18,20,48,1,0},
{5,52,20,36,1,0},
{6,80,22,46,1,0},
{13,12,6,2,8,1},
{17,18,20,65,1,0},
{18,18,20,80,1,0},
{19,18,20,110,1,0},
{20,24,22,52,10,0},
{21,24,22,72,12,0},
{22,24,22,90,13,0},
{23,24,22,120,14,0},
{24,36,6,18,9,0},
};
