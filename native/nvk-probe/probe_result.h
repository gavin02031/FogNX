#ifndef FOGNX_PROBE_RESULT_H
#define FOGNX_PROBE_RESULT_H

#include <stdbool.h>

/* A cancelled run is not a failure. An attempted run succeeds only when both
 * the final log was successfully closed and GPU compute verification passed.
 */
static inline int fog_nvk_probe_exit_code(bool consented,
                                          bool final_log_confirmed,
                                          bool compute_passed) {
    if (!consented) return 0;
    return final_log_confirmed && compute_passed ? 0 : 1;
}

#endif
