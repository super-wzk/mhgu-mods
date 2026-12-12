#ifndef SHEN_BODY_RESOURCE_H
#define SHEN_BODY_RESOURCE_H
typedef struct {
    unsigned owner, record, resource, rows, camera, saved[7];
    unsigned attaches, refreshes, restores, status;
} ShenBodyResource;
extern ShenBodyResource shen_body_resource;
int shen_body_resource_apply(unsigned,void *);
void shen_body_resource_release(void *);
#endif
