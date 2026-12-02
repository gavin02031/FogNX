# Native Vulkan execution gate (experimental)
A native libnx NRO using a static NVK ICD, separate from CPU/SDL builds. No browser, Android or game code.

## Automated build
See the FogNX native NVK workflow in GitHub Actions. The pinned jhuz0 Mesa 25.0.7 r1 package is verified against published archive and library SHA-256 hashes before linking. The artifact includes its upstream NOTICE and source URL. Upstream reports hardware readback success; FogNX's own hardware result is pending.

## Local build
Use devkitPro Switch toolchain, CMake/Ninja and switch-zlib/switch-zstd:
```sh
bash scripts/fetch-nvk.sh "$PWD/nvk-sdk"
cmake -S native/nvk-probe -B build-nvk -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
  -DNVK_ROOT="$PWD/nvk-sdk" -DNVK_PROFILE=prebuilt
cmake --build build-nvk
```
The alternative shim profile is for a compatible locally built HayatoG/switch-nvk archive with expat and libc wraps; it is not exercised in the prebuilt workflow.

## Hardware
Copy build-nvk/FogNX-NVK.nro to /switch/FogNX and launch through full application homebrew. Experimental driver hangs are possible. Inspect /switch/FogNX/nvk-execution.txt. PASS requires selected NVIDIA GPU, successful fence and verified_words=1024. Fence timeout can require reboot if the driver cannot drain. This is not WebGPU, shader rendering or gameplay.

Upstream release: https://github.com/jhuz0/nvk-switch/releases/tag/nvk-switch-mesa-25.0.7-r1

## Compute gate (0.6.0)
Install host glslangValidator (Ubuntu package glslang-tools). CMake embeds compiled SPIR-V. Transfer runs first; only on PASS does compute create its storage buffer, descriptor set and pipeline, then dispatch 16 groups of 64 invocations. The host seeds each word with i XOR 0x13579bdf; the shader reads and transforms it in place. Every output is compared with seed*3+7 (unsigned 32-bit arithmetic). This tests host-to-GPU visibility as well as GPU-to-host readback. Require TRANSFER=PASS and COMPUTE=PASS in the device log. This is Vulkan compute, not Dawn/WebGPU or gameplay.

## Direct download
Successful native NVK builds now publish a separate commit-specific prerelease ZIP on https://github.com/gavin02031/FogNX/releases, including the NRO, upstream attribution, source URL and SHA256SUMS.txt. The release job revalidates the NRO and checksum before publishing. A release indicates compilation, not a hardware PASS. The host nacptool and elf2nro lookup explicitly bypasses the cross-compilation sysroot.
