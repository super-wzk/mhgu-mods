/* Independent request adapter for FU09ADA830. No GU actor creation or writes.
 * Consume exactly one already-emitted YAMA_BUG_SPAWN event per call. The
 * release player has already consumed its quota; NEVER retry this event after
 * scene rejection, allocation failure or provider failure. A later scheduled
 * event is a distinct request. This component does not own the event queue.
 *
 * parent is PRIVATE FU-layout storage, at least0x4BD bytes, not a GU pointer.
 * current_scene is the source scene query09ADA840..858 supplied by the caller.
 * allocate represents09AB2A58, synchronously returns an opaque nonzero token
 * or0 (source allocation failure). It receives a PARTIAL descriptor, not a
 * zero-filled source struct. Only the listed12 bytes are source-initialized.
 * The token and all actual allocation/ownership/rollback remain external.
 *
 * bone_matrix represents08865F68(parent,34):16 source floats, column-major
 * affine axes at0/4/8, translation at12. Supply the existing complete world
 * matrix, including bone/parent attitude and scale, not a yaw-only rebuild.
 * No second scaling or parent translation is applied here. It is queried
 * AFTER successful allocation, exactly once. Provider failure is an adapter
 * boundary error, not a source null-bone branch. Keep the returned token for
 * external cleanup; do not retry or invent a native destructor.
 *
 * Output placement_valid marks XYZ and pitch/yaw/roll only, for later consumer
 * application to token. FU stores a fourth position lane sourced partly from
 * uninitialized stack; this API deliberately makes NO claim about that lane.
 * Descriptor pointers are valid only during allocate; asynchronous consumers
 * must copy the explicit writes. parent must remain alive through both calls.
 * Output must not alias parent or IO. Finite matrix elements used for XYZ are
 * the admitted numeric domain. No PSP hardware rounding/LUT claim is made.
 */
#include <stdint.h>

typedef struct { uint32_t offset,width,value; } YamaBugSpawnField;
typedef struct {
 uint32_t source_extent,count;
 YamaBugSpawnField fields[7];
} YamaBugSpawnDescriptor;
typedef struct {
 uint32_t current_scene;
 void *context;
 uint32_t (*allocate)(void *context,const YamaBugSpawnDescriptor *descriptor);
 int (*bone_matrix)(void *context,const uint8_t *parent,unsigned bone,float matrix[16]);
} YamaBugSpawnIO;
enum {
 YAMA_BUG_SPAWN_INVALID=0,
 YAMA_BUG_SPAWN_OTHER_SCENE=1,
 YAMA_BUG_SPAWN_ALLOCATION_FAILED=2,
 YAMA_BUG_SPAWN_PLACEMENT_READY=3,
 YAMA_BUG_SPAWN_PROVIDER_FAILED=4
};
typedef struct {
 uint32_t status,consumed,allocation_calls,matrix_calls,token,placement_valid;
 float xyz[3];
 uint32_t pitch,yaw,roll;
} YamaBugSpawnResult;

static uint16_t ybs_u16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t ybs_u32(const uint8_t *p){
 return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static int ybs_finite(float x){
 union {float f;uint32_t u;} v;v.f=x;return (v.u&0x7f800000u)!=0x7f800000u;
}
__attribute__((visibility("default"))) unsigned yama_bug_spawn_result_size(void){return sizeof(YamaBugSpawnResult);}
__attribute__((visibility("default"))) unsigned yama_bug_spawn_descriptor_size(void){return sizeof(YamaBugSpawnDescriptor);}

__attribute__((visibility("default"))) unsigned yama_bug_spawn_request(
 const uint8_t *parent,const YamaBugSpawnIO *io,YamaBugSpawnResult *out){
 if(!out)return YAMA_BUG_SPAWN_INVALID;
 *out=(YamaBugSpawnResult){0};
 if(!parent||!io||io->current_scene>65535)return out->status;
 /* Invalid API configuration is distinguishable from a consumed source event. */
 if(ybs_u16(parent+0x29a)!=io->current_scene){
  out->consumed=1;out->status=YAMA_BUG_SPAWN_OTHER_SCENE;return out->status;
 }
 if(!io->allocate||!io->bone_matrix)return out->status;
 out->consumed=1;
 /* Ordered stores09ADA868..898; no value for any unlisted source byte. */
 YamaBugSpawnDescriptor d={0x3c,7,{
  {0x00,2,56},{0x30,2,100},{0x02,2,1},{0x32,2,0xffff},
  {0x2c,2,0xffff},{0x05,1,parent[0x4bc]},{0x06,1,1}
 }};
 out->allocation_calls=1;
 out->token=io->allocate(io->context,&d);
 if(!out->token){out->status=YAMA_BUG_SPAWN_ALLOCATION_FAILED;return out->status;}
 float matrix[16];out->matrix_calls=1;
 if(!io->bone_matrix(io->context,parent,34,matrix)){
  out->status=YAMA_BUG_SPAWN_PROVIDER_FAILED;return out->status;
 }
 for(unsigned i=0;i<3;i++){
  if(!ybs_finite(matrix[i])||!ybs_finite(matrix[4+i])||
     !ybs_finite(matrix[8+i])||!ybs_finite(matrix[12+i])){
   out->status=YAMA_BUG_SPAWN_PROVIDER_FAILED;return out->status;
  }
 }
 /* Original vtfm3 followed by translation. Keep float32 operation order;
  * build without fast-math or contraction. No parent yaw in this transform. */
 for(unsigned i=0;i<3;i++){
  float value=0.f;
  value=value+matrix[i]*0.f;
  value=value+matrix[4+i]*-600.f;
  value=value+matrix[8+i]*600.f;
  out->xyz[i]=value+matrix[12+i];
 }
 out->pitch=0;out->yaw=ybs_u32(parent+0x1f4);out->roll=0;
 out->placement_valid=1;out->status=YAMA_BUG_SPAWN_PLACEMENT_READY;
 return out->status;
}
