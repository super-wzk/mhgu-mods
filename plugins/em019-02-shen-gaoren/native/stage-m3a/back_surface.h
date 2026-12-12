#ifndef SHEN_BACK_SURFACE_H
#define SHEN_BACK_SURFACE_H
typedef struct {
    unsigned owner,manager,resource,entry,area;
    int handle;
    unsigned positioned,updates,registrations,releases,status;
    float matrix[16];
} ShenBackSurface;
void shen_back_surface_init(ShenBackSurface *s);
int shen_back_surface_update(ShenBackSurface *s,unsigned base,unsigned owner,unsigned resource);
void shen_back_surface_release(ShenBackSurface *s,unsigned base);
#endif
