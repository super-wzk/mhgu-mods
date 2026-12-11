/* Shared FU task routines copied from the Shen investigation; originals are
 * common engine functions, now checked separately with species58 tables.
 * The snapshot manifest preserves their provenance. No species55 constants
 * are used in the live Yama adapter. Native GU services remain separate.
 */
#include "sensing-core/fu_hunter_keep.c"
#include "sensing-core/fu_hunter_sensor.c"
#include "sensing-core/fu_hunter_refresh.c"
#include "sensing-core/yama_sense_config.h"
