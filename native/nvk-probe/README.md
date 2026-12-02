# Native Vulkan execution gate (experimental)
A native libnx NRO using the Switch NVK static ICD. No browser, Android or game code. Separate from the standard CI jobs because the stock SDK does not ship the required NVK package.

Prerequisites: compatible devkitPro Switch toolchain, CMake/Ninja and portlibs (zlib, zstd, expat); a locally built NVK archive and matching Vulkan headers from https://github.com/HayatoG/switch-nvk . Follow upstream BUILD_AND_RUN.md and package-nvk.sh; keep source/redistribution obligations. Record exact driver revision and toolchain before testing; no particular revision has been compiled with FogNX yet.

From repository root:
```sh
cmake -S native/nvk-probe -B build-nvk -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
  -DNVK_ROOT=/absolute/path/to/nvk-switch
cmake --build build-nvk
```
Copy the generated NRO to /switch/FogNX and start through full application homebrew. A separate existing CPU build can still run without NVK. Experimental driver hangs are possible; save other work first. Inspect /switch/FogNX/nvk-transfer.txt. A valid PASS must include selected NVIDIA GPU, successful fence, and verified_words=1024. A fence timeout may require a reboot if the driver cannot drain. This does not test swapchain, shader compilation, WebGPU, or gameplay. Never substitute a host or null adapter result for this hardware gate.
