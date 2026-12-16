#include "probe_result.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(fog_nvk_probe_exit_code(false, false, false) == 0);
    assert(fog_nvk_probe_exit_code(false, true, true) == 0);
    assert(fog_nvk_probe_exit_code(true, false, false) == 1);
    assert(fog_nvk_probe_exit_code(true, false, true) == 1);
    assert(fog_nvk_probe_exit_code(true, true, false) == 1);
    assert(fog_nvk_probe_exit_code(true, true, true) == 0);
    puts("PASS: probe cancellation, failed GPU result and unconfirmed log exit semantics");
    return 0;
}
