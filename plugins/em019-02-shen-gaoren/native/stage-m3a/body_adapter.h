#ifndef SHEN_BODY_ADAPTER_H
#define SHEN_BODY_ADAPTER_H
/* Development core: no GU globals, engine writes or lifecycle suppression. */
typedef struct {
    unsigned owner, rows, count, mask;
} ShenBodyBinding;
extern ShenBodyBinding shen_body_binding;
int shen_body_bind(ShenBodyBinding *,unsigned,const void *,unsigned);
unsigned shen_body_part(const ShenBodyBinding *,unsigned,const void *);
unsigned shen_body_update_mask(ShenBodyBinding *,unsigned,unsigned);
int shen_body_reset(ShenBodyBinding *,unsigned);
const unsigned char *shen_body_meat_row(unsigned);
#endif
