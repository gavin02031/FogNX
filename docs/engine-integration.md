# Engine integration gates

1. Ask the revival maintainers for an authorized portable client or SDK, its license, and documented input, renderer, storage, audio and networking requirements.
2. Reproduce native WebGPU clear/present using an appropriately licensed Dawn/Mesa Switch stack. SDL2 acceleration is an independent diagnostic, not WebGPU compatibility.
3. Verify shader/texture format support, memory budget, allocation and frame timing on Switch Lite.
4. Bind native input to the supported client interface, test real menus, skill checks and offline gameplay.
5. Test approved account and multiplayer interfaces with permission. No proprietary game assets, account credentials, or entitlement modifications are included.
