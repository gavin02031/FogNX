# FogNX v0.6.0 (NVK) — native Horizon runtime lab

Experimental independent homebrew for a possible authorized DBD Mobile Revived port. No game engine, assets, login or multiplayer code is included. Not playable.

## Build
Install devkitPro switch-dev and switch-sdl2. Run `make` for the libnx framebuffer fallback; `make GPU=1` for FogNX-GPU.nro. GitHub Actions builds both and publishes commit-specific hardware-test packages. Device verification is pending.

Copy either NRO into `/switch/FogNX/` on the SD card; launch using the homebrew menu. Both modes use native libnx controller input. Left stick moves the marker; right stick turns it; L speeds it up; X toggles role; D-pad up/down adjusts deadzone. Plus+Minus exits. Logs are written to `/switch/FogNX/diagnostics.txt` or `gpu-diagnostics.txt`. In the GPU build an accelerated SDL renderer is required; failure is logged rather than silently falling back to software. The GPU probe draws primitives, not the revival renderer.

## Next
Reproduce a real WebGPU clear/present test on Switch with Dawn/Mesa, then obtain an authorized game engine or supported SDK. Do not redistribute game assets or proprietary code. Frame timing in this lab is not a game FPS estimate.

Upstream: https://playdbd.com/ ; https://github.com/danfromtico/dawn-switch ; https://github.com/switchbrew/switch-examples/tree/master/graphics/sdl2/sdl2-simple .

## v0.3.1
Both display paths share labeled controller diagnostics, restored button names and expanded host tests for disconnect, invalid deadzone and drift. The software and accelerated builds are separate NROs.

## v0.4.0
- Native, versioned engine input packet with explicit standard-gamepad ordering, edge events, monotonic frame sequence and bounded frame delta.
- Standalone WebGPU capability test: open `tools/webgpu-probe/index.html` through localhost or HTTPS (no game files needed). Tests adapter, device, WGSL compute/readback, texture render/readback and presentation. The report is local and copyable; it does not contact revival servers.
- Native logs distinguish input interface readiness from game engine readiness. No engine is present.
- CI adds regression tests for the engine input contract.
See docs/webgpu-bringup.md for the separate native Dawn/NVK hardware gate.

## v0.5.0
`native/nvk-probe` is a separate, opt-in Horizon Vulkan test. It requests a physical device and transfer queue, fills a mapped buffer on the GPU, waits for a fence, invalidates noncoherent memory and verifies all 1024 words. It logs GPU and driver properties and failure stages. This is actual native Vulkan work, not WebGPU or game rendering. The test requires an externally built compatible Switch NVK package; neither the package nor a compiled NRO is included.
Build and hardware instructions: [native NVK probe](native/nvk-probe/README.md).
The stock CPU/SDL builds remain independent; a Makefile include/dependency expansion fix is included.

## v0.5.1 — downloadable native GPU probe build path
Added a dedicated GitHub Actions NVK build using a pinned, checksum-verified upstream driver archive. This supersedes the manual-only requirement of v0.5.0. Native hardware and build results remain pending. The artifact includes attribution and a hardware test guide. The main CPU/SDL lab still identifies itself as v0.5.0.

## Commit-specific hardware-test releases
Successful main-branch builds publish three separate packages: `FogNX-CPU.zip` for the native libnx framebuffer app, `FogNX-GPU.zip` for the accelerated SDL2 renderer, and `FogNX-NVK.zip` for the experimental Vulkan transfer/compute probe. Each package contains its NRO, installation note and SHA-256 checksum; the NVK package also carries driver attribution. Pull-request builds do not publish releases. See https://github.com/gavin02031/FogNX/releases and /actions. These are hardware-test packages, not DBD. No build or hardware PASS is assumed from configuration alone.

## v0.6.0 — GPU shader execution
The native NVK probe retains the transfer test and, if successful, dispatches a GLSL compute shader on a compute-capable NVIDIA queue. The host seeds each word with `i XOR 0x13579bdf`; the shader transforms it to `(seed * 3 + 7) mod 2^32`, and the CPU verifies all 1,024 independent results. Logs TRANSFER and COMPUTE separately to `/switch/FogNX/nvk-execution.txt`. The CPU/SDL baseline remains v0.5.0. No hardware or build PASS is assumed from source configuration alone.

## Validate Switch hardware evidence
After running `FogNX-NVK.nro`, copy `sdmc:/switch/FogNX/nvk-execution.txt` to a computer and run:

```sh
python3 scripts/verify_nvk_log.py nvk-execution.txt
```

The validator requires exactly one final status for each executed stage, two successful fence waits, two complete 1,024-word readbacks, and an identified NVIDIA device for a successful run. A user cancellation before GPU execution is accepted as `RESULT=CANCELLED`; it is not a hardware pass. The validator rejects contradictory or incomplete logs. This checks internal consistency only; it cannot authenticate log provenance or prove which physical console produced it.

## Independent SDL test downloads
Successful SDL builds and host tests publish `FogNX-GPU.zip` as a separate commit-specific prerelease. This provides an accelerated graphics fallback for hardware testing if the experimental NVK build fails. Manual main-branch workflow dispatch also publishes baseline and SDL packages; reruns restore missing release assets. Neither package proves hardware execution until tested on a Switch.
