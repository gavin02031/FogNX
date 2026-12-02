# WebGPU bring-up gates

The public revival browser requires WebGPU: https://playdbd.com/. Its private client requirements are not yet known.

1. Browser reference: serve tools/webgpu-probe with python3 -m http.server 8000 from that directory. Run in a current Chrome or Edge at localhost:8000. Save the report. This tests baseline features only, not the game.
2. Native Vulkan: reproduce the archived MIT upstream sample https://github.com/danfromtico/vulkan-smoke-test-switch on an appropriate Mesa/NVK Switch toolchain. Capture instance, physical device, surface, swapchain and present results. SDL accelerated presentation is not a substitute.
3. Native WebGPU: https://github.com/danfromtico/dawn-switch (switch branch) is a candidate. The downstream packaging notes at https://github.com/HayatoG/switch-nvk/blob/master/PLAN_DAWN_VULKAN.md explicitly distinguish native Vulkan from Dawn clear/triangle. Pin compatible revisions; verify licenses and use a dedicated build, not the stock devkitPro SDL job. Implement and reproduce the same compute/readback and render tests with native Dawn before declaring WebGPU supported.
4. Obtain authorized client/SDK and compare exact required limits, features, browser APIs and shader workload against hardware. A native Dawn pass does not provide JS/WASM/DOM/network services.
5. Game integration: adapt our versioned standard-gamepad packet to the documented client interface, then exercise offline gameplay and supported multiplayer.

No native Dawn dependency, verified hardware WebGPU result, proprietary engine code or server integration is present in v0.4.0.

## Native execution gate v0.5.0
The new native/nvk-probe target performs a transfer/readback test using the static ICD bootstrap. Require a hardware PASS before adding WSI and shader pipelines. The published upstream Dawn build plan describes a separate standalone clear NRO and identifies missing public sample source; it does not prove our Dawn renderer runs. See https://github.com/HayatoG/switch-nvk/blob/master/PLAN_DAWN_VULKAN.md .

## Updated evidence (v0.5.1)
The WiiCompiled-Switch project reports successful native Dawn clear/present and WGSL triangle hardware tests in https://github.com/yashin-sh/WiiCompiled-Switch/issues/162 . Its pinned Dawn and Mesa revisions provide a concrete separate reference for the next stage; they are not the same revisions as the new prebuilt NVK transfer target. Do not mix archives or claim FogNX hardware validation from upstream results.
