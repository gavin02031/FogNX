# FogNX v0.3.1 — native Horizon runtime lab

Experimental independent homebrew for a possible authorized DBD Mobile Revived port. No game engine, assets, login or multiplayer code is included. Not playable.

## Build
Install devkitPro switch-dev and switch-sdl2. Run `make` for the libnx framebuffer fallback; `make GPU=1` for FogNX-GPU.nro. GitHub Actions builds both and publishes artifacts. Device verification is pending.

Copy either NRO into /switch/FogNX/ on the SD card; launch using the homebrew menu. Both modes use native libnx controller input. Left stick moves the marker; right stick turns it; L speeds it up; X toggles role; D-pad up/down adjusts deadzone. Plus+Minus exits. Logs are written to /switch/FogNX/diagnostics.txt or gpu-diagnostics.txt. In the GPU build an accelerated SDL renderer is required; failure is logged rather than silently falling back to software. The GPU probe draws primitives, not the revival renderer.

## Next
Reproduce a real WebGPU clear/present test on Switch with Dawn/Mesa, then obtain an authorized game engine or supported SDK. Do not redistribute game assets or proprietary code. Frame timing in this lab is not a game FPS estimate.

Upstream: https://playdbd.com/ ; https://github.com/danfromtico/dawn-switch ; https://github.com/switchbrew/switch-examples/tree/master/graphics/sdl2/sdl2-simple .

## v0.3.1
Both display paths share labeled controller diagnostics, restored button names and expanded host tests for disconnect, invalid deadzone and drift. The software and accelerated builds are separate NROs.
