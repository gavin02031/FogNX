# FogNX recovered runtime

Based on Android Horizon NX / Viridite, originally authored by **Aaronateataco**. The recovery archive contains the license and complete recovered source. Free distribution only.

This folder is reserved for the recovered source archive, not the Android game or any proprietary binaries.

Upload the source-only `FogNX-runtime-recovery.zip` to this folder on `main`. Expected SHA-256: `28c9b409f6971f86475083449712289beb12940cc7474a9eda4b3b7391984097`.

The [recovered runtime workflow](../.github/workflows/recovered-runtime.yml) runs host tests, compiles with devkitPro, verifies the NRO and publishes a separately named `FogNX-runtime-test.zip` only after those gates pass. The previous diagnostic releases are not game runtime releases. No successful Switch compilation of this recovered snapshot or hardware execution has been established yet.

## Hardware test after a successful build

Copy the release's switch directory to the SD root. Put your authorized Android APKS archive (package com.netease.dbdena, version 1.292949.292949) at /switch/FogNX/game.apks. Do not upload the APKS to GitHub. Single files over 4 GiB cannot fit FAT32. Leave space for all APKs and extracted game assets including duplicate expansion files. Launch through full-memory hbmenu and press A to install if prompted. Existing installations are never overwritten. Keep saves if moving an incomplete game folder aside. After a failed fresh install, remove only the .installing staging folder before retrying.

Retrieve /switch/FogNX/logs/ and /Viridite/compat_log.txt, plus any matching Atmosphere crash report. Review and redact before sharing.

## Current blockers

The last Codex-only commit was never pushed, so its private-mapping and compiler fixes are missing. This recovery restores the saved source and cumulative patches, adds a fresh-install APKS extraction path and target-header changes. Linux filesystem, TCP/UDP, input and synthetic installer tests passed. UE4.27 startup, rendering, login, authorized multiplayer, and actual FPS are unverified. The source export lacked original ROMFS assets; the runtime uses system fonts where available.
