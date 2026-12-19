#include "runtime.h"
#include <math.h>
#include <stddef.h>

static bool valid_input(const FogEngineInput *in) {
    if (!in || in->abi_version != FOG_INPUT_ABI ||
        in->byte_size != sizeof(*in) || in->connected > 1 ||
        in->delta_us > 50000u) return false;
    const uint32_t valid_buttons = (1u << 16) - 1u;
    if ((in->held | in->pressed | in->released) & ~valid_buttons)
        return false;
    /* Edge masks describe one coherent sample: a press is held in this
     * sample, while a release is no longer held. Contradictory edges are
     * rejected before an engine can observe an impossible controller state. */
    if ((in->pressed & ~in->held) != 0 ||
        (in->released & (in->held | in->pressed)) != 0)
        return false;
    for (unsigned i = 0; i < 4; ++i) {
        if (!isfinite(in->axes[i]) || in->axes[i] < -1.0f ||
            in->axes[i] > 1.0f) return false;
        if (!in->connected && in->axes[i] != 0.0f) return false;
    }
    for (unsigned i = 0; i < FOG_INPUT_BUTTONS; ++i) {
        if (!isfinite(in->buttons[i]) || in->buttons[i] < 0.0f ||
            in->buttons[i] > 1.0f) return false;
        if (!in->connected && in->buttons[i] != 0.0f) return false;
    }
    if (!in->connected && (in->held || in->pressed)) return false;
    return true;
}

bool fog_runtime_start(FogRuntime *runtime, const FogRuntimeAdapter *adapter,
                       uint32_t required, uint32_t width, uint32_t height) {
    const uint32_t known = FOG_RUNTIME_CAP_INPUT |
                           FOG_RUNTIME_CAP_FRAME_LIFECYCLE | FOG_RUNTIME_CAP_RENDER;
    if (!runtime || runtime->started) return false;
    *runtime = (FogRuntime){0};
    if (!adapter || adapter->abi_version != FOG_RUNTIME_ABI ||
        adapter->byte_size < sizeof(*adapter) ||
        (adapter->capabilities & ~known) != 0 ||
        (required & ~known) != 0 ||
        (adapter->capabilities & required) != required ||
        !adapter->start || !adapter->frame || !adapter->stop ||
        ((adapter->capabilities & FOG_RUNTIME_CAP_RENDER) && !adapter->render) ||
        width == 0 || height == 0) return false;
    if (!adapter->start(adapter->context, width, height)) return false;
    runtime->adapter = adapter;
    runtime->started = true;
    return true;
}

bool fog_runtime_frame(FogRuntime *runtime, const FogEngineInput *input) {
    if (!runtime || !runtime->started || !runtime->adapter ||
        !valid_input(input)) return false;
    return runtime->adapter->frame(runtime->adapter->context, input);
}

bool fog_runtime_render(FogRuntime *runtime, FogRuntimeRect rect, void *target) {
    if (!runtime || !runtime->started || !runtime->adapter || !rect ||
        !(runtime->adapter->capabilities & FOG_RUNTIME_CAP_RENDER)) return false;
    return runtime->adapter->render(runtime->adapter->context, rect, target);
}

void fog_runtime_stop(FogRuntime *runtime) {
    if (!runtime || !runtime->started || !runtime->adapter) return;
    const FogRuntimeAdapter *adapter = runtime->adapter;
    runtime->started = false;
    runtime->adapter = NULL;
    adapter->stop(adapter->context);
}
