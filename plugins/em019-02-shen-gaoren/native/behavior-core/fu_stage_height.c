/* Source stage floor query; geometry/attributes are supplied by the caller.
 * Input is decoded from the unchanged FU HITS chunk1, with original cell/list
 * order preserved. flags points to an EXPLICIT stage surface table snapshot;
 * the caller must state its provenance (stage014 BSS-zero is only a baseline).
 * Source: SUB 09C387E8/09C3A460/09C3B770/09C3FC70, a2==NULL.
 * No-candidate/outside returns unresolved, preserves height; NOT FU stack residue.
 * Contract: validated finite data, positive dimensions, in-range indices.
 */
#include "fu_floor_geometry.c"
#include "fu_event_height.c"
struct shen_triangle { unsigned word; float v[3][3], n[3], d; };
struct shen_floor {
    unsigned cell_x,cell_z,nx,nz;
    float inv_x,inv_z;
    const unsigned *heads, *lists;
    const struct shen_triangle *triangles;
    const unsigned *flags;
};
struct shen_floor_result {
    float height;
    unsigned status,cell,visited,accepted;
    float heights[5];
};
unsigned shen_floor_cell(const struct shen_floor *s,const float *p,unsigned *out) {
    float xlimit=shen_uint_float(s->cell_x*s->nx)-8.0f;
    float zlimit=shen_uint_float(s->cell_z*s->nz)-8.0f;
    if (p[0]<8.0f || p[2]<8.0f || !(p[0]<xlimit) || !(p[2]<zlimit)) return 0;
    float x=p[0]*s->inv_x, z=p[2]*s->inv_z;
    *out=(unsigned)(int)x*s->nz+(unsigned)(int)z;
    return 1;
}
unsigned shen_floor_query(const struct shen_floor *s,const float *p,struct shen_floor_result *r) {
    r->status=0;r->cell=0xffffffffu;r->visited=0;r->accepted=0;
    for (unsigned j=0;j<5;++j) r->heights[j]=0.0f;
    if (!shen_floor_cell(s,p,&r->cell)) return 0;
    struct shen_heights h={0,{0,0,0,0,0}};
    const unsigned *list=s->lists+s->heads[r->cell];
    for (;*list!=0xffffffffu;++list) {
        const struct shen_triangle *t=s->triangles+*list;
        ++r->visited;
        if (!(t->n[1]>0.0f)) continue;
        struct shen_xz q={{t->v[0][0],t->v[0][2]}, {t->v[1][0],t->v[1][2]},
                          {t->v[2][0],t->v[2][2]}, {p[0],p[2]}};
        if (!shen_xz_accept(&q)) continue;
        struct shen_plane plane={t->n[0],t->n[1],t->n[2],t->d,p[0],p[2],s->flags[t->word&255u]&255u};
        if (shen_height_add(&h,&plane)==2u) break;
    }
    r->accepted=h.count;
    for (unsigned j=0;j<h.count;++j) r->heights[j]=h.h[j];
    r->status=shen_height_select(&h,p+1,&r->height);
    return r->status;
}
