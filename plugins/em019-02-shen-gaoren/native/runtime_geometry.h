/* Constants from the installed intro controller, shen_m1_runtime_debug_route,
 * shen_m1_runtime_transform and shen_gu_area1_resume. */
#ifndef SHEN_RUNTIME_GEOMETRY_H
#define SHEN_RUNTIME_GEOMETRY_H
#define RUNTIME_AREA1_ORIGIN_X 11600.0f
#define RUNTIME_AREA1_ORIGIN_Y 0.0f
#define RUNTIME_AREA1_ORIGIN_Z 13000.0f
#define RUNTIME_P2_X 2758.0f
#define RUNTIME_P2_Y (-266.0f)
#define RUNTIME_P2_Z (-562.0f)
#define RUNTIME_P3_X 3371.0f
#define RUNTIME_P3_Z 2046.0f
/* From shen_gu_exit_resume, shen_gu_transfer_arrival and shen_gu_area2_resume. */
#define RUNTIME_EXIT_SPECIES_PARAMETER 1u
#define RUNTIME_EXIT_X 3526.0f
#define RUNTIME_EXIT_Z 3477.0f
#define RUNTIME_ARRIVAL_X 5742.0f
#define RUNTIME_ARRIVAL_Y 10.0f
#define RUNTIME_ARRIVAL_Z (-13230.0f)
#define RUNTIME_ARRIVAL_YAW 0x7c06u
#define RUNTIME_AREA2_P0_X 5404.0f
#define RUNTIME_AREA2_P0_Z (-11362.0f)
static const signed char runtime_reset_factors[32] = {
    0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,2,2,2,2,2,2,2,2,3,3,3,3
};
#endif
