#ifndef FOG_RUNTIME_H
#define FOG_RUNTIME_H
#include "engine_input.h"
#include <stdbool.h>
#include <stdint.h>

/* Public adapter boundary for authorized engines. This is FogNX's portable
 * host ABI, not a declaration of any private DBD/Revived SDK interface.
 * Capabilities are advertised only when the ABI has an actual callback for
 * them; rendering is intentionally not negotiated yet. */
#define FOG_RUNTIME_ABI 1u
#define FOG_RUNTIME_CAP_INPUT (1u << 0)
#define FOG_RUNTIME_CAP_FRAME_LIFECYCLE (1u << 1)

typedef struct {
    uint32_t abi_version;
    uint32_t byte_size;
    uint32_t capabilities;
    void *context;
    bool (*start)(void *context, uint32_t width, uint32_t height);
    /* Return false when the engine cannot complete this frame. */
    bool (*frame)(void *context, const FogEngineInput *input);
    void (*stop)(void *context);
} FogRuntimeAdapter;

typedef struct {
    const FogRuntimeAdapter *adapter;
    bool started;
} FogRuntime;

bool fog_runtime_start(FogRuntime *runtime, const FogRuntimeAdapter *adapter,
                       uint32_t required_capabilities,
                       uint32_t width, uint32_t height);
bool fog_runtime_frame(FogRuntime *runtime, const FogEngineInput *input);
void fog_runtime_stop(FogRuntime *runtime);
#endif
