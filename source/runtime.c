#include "runtime.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static bool valid_input(const FogEngineInput *in) {
    if (!in || in->abi_version != FOG_INPUT_ABI ||
        in->byte_size != sizeof(*in) || in->connected > 1 ||
        in->delta_us > 50000u) return false;
    const uint32_t valid_buttons = (1u << 16) - 1u;
    if ((in->held | in->pressed | in->released) & ~valid_buttons)
        return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!isfinite(in->axes[i]) || in->axes[i] < -1.0f ||
            in->axes[i] > 1.0f) return false;
    for (unsigned i = 0; i < FOG_INPUT_BUTTONS; ++i)
        if (!isfinite(in->buttons[i]) || in->buttons[i] < 0.0f ||
            in->buttons[i] > 1.0f) return false;
    return true;
}

bool fog_runtime_start(FogRuntime *runtime, const FogRuntimeAdapter *adapter,
                       uint32_t required, uint32_t width, uint32_t height) {
    /* Do not advertise render-target support until the ABI has an actual
     * render-target callback and lifecycle contract. */
    const uint32_t known = FOG_RUNTIME_CAP_INPUT |
                           FOG_RUNTIME_CAP_FRAME_LIFECYCLE;
    if (!runtime || runtime->started) return false;
    *runtime = (FogRuntime){0};
    if (!adapter || adapter->abi_version != FOG_RUNTIME_ABI ||
        adapter->byte_size < sizeof(*adapter) ||
        (adapter->capabilities & ~known) != 0 ||
        (required & ~known) != 0 ||
        (adapter->capabilities & required) != required ||
        !adapter->start || !adapter->frame || !adapter->stop ||
        width == 0 || height == 0) return false;
    if (!adapter->start(adapter->context, width, height)) return false;
    runtime->adapter = adapter;
    runtime->started = true;
    return true;
}

bool fog_runtime_frame(FogRuntime *runtime, const FogEngineInput *input) {
    if (!runtime || !runtime->started || !runtime->adapter ||
        !valid_input(input)) return false;
    runtime->adapter->frame(runtime->adapter->context, input);
    return true;
}

void fog_runtime_stop(FogRuntime *runtime) {
    if (!runtime || !runtime->started || !runtime->adapter) return;
    const FogRuntimeAdapter *adapter = runtime->adapter;
    runtime->started = false;
    runtime->adapter = NULL;
    adapter->stop(adapter->context);
}
