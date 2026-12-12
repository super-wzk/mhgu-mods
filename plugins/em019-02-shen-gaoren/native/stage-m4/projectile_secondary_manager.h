#ifndef SHEN_SECONDARY_MANAGER_H
#define SHEN_SECONDARY_MANAGER_H
typedef struct {
 unsigned owner,phase,subtype,event_area,view_area,mode,pitch,yaw;
 int counter;
 float unit,position[3];
} ShenSecondaryEvent;
void shen_secondary_event(const ShenSecondaryEvent *);
void shen_secondary_owner_step(unsigned owner,unsigned serial);
void shen_secondary_owner_stop(unsigned owner);
unsigned shen_secondary_manager_step(unsigned owner,unsigned serial,const float *camera);
#endif
