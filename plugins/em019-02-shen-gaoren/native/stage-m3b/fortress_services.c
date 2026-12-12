/* Original09D20C08 +0886A30C +08869564 and UI0884A458..474.
 * Service state is separate from monster HP; GU quest/HUD delivery is external.
 * Inputs use FU task state values. Do not pass GU task enums without mapping.
 */
typedef struct {int count,mirror;unsigned terminal;} FortressDurability;
int shen_fortress_count(FortressDurability *s,unsigned active,unsigned task_state) {
    if(!active || (task_state>=3 && task_state<=7) || s->count>=10)return 0;
    s->count=(signed char)(s->count+1);
    if(s->count>=10)s->terminal=1;
    s->mirror=s->count;return 1;
}
int shen_fortress_percent(int mirror) {return (10-mirror)*10;}
/*09D20500 after original map normalization. Positions stay in FU world units.
 * This produces the event point, not a camera/particle or castle HP write. */
void shen_fortress_event_point(unsigned stage,unsigned high,float *xyz) {
    xyz[0]=7300.f;xyz[1]=1500.f;xyz[2]=12400.f;
    if(stage==12)xyz[1]=high?1500.f:500.f;
    else if(stage==28){xyz[0]=10900.f;xyz[1]=500.f;xyz[2]=20158.f;}
    else if(stage==176){xyz[0]=10069.f;xyz[1]=1630.f;xyz[2]=16847.f;}
}
