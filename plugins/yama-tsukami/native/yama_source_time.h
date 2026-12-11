/* Explicit unit conversion for the opt-in FU30/GU60 development candidate.
 * Source evidence: probe_yama_fu_timebase.py. Not a display-FPS multiplier.
 * Keep old builds available for regression; installed Tower37 is immutable.
 * Only private FU logic uses this scale. GU animations and unrelated actors
 * retain their native clocks. No source thresholds or action curves change.
 */
#ifndef YAMA_SOURCE_TIME_H
#define YAMA_SOURCE_TIME_H
#ifdef YAMA_FU_30HZ
#define YAMA_SOURCE_PER_GU_UNIT 0.5f
#define YAMA_GU_PER_SOURCE_UNIT 2.f
#define YAMA_DIAGNOSTIC_REST_TICKS 600u
#else
#define YAMA_SOURCE_PER_GU_UNIT 1.f
#define YAMA_GU_PER_SOURCE_UNIT 1.f
#define YAMA_DIAGNOSTIC_REST_TICKS 1200u
#endif
static float yama_source_delta(float gu_delta){return gu_delta*YAMA_SOURCE_PER_GU_UNIT;}
static float yama_native_duration(float source_ticks){return source_ticks*YAMA_GU_PER_SOURCE_UNIT;}
static float yama_native_velocity(float source_velocity){return source_velocity*YAMA_SOURCE_PER_GU_UNIT;}
static float yama_native_acceleration(float source_acceleration){return source_acceleration*YAMA_SOURCE_PER_GU_UNIT*YAMA_SOURCE_PER_GU_UNIT;}
#endif
