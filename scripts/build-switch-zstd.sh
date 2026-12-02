#!/usr/bin/env bash
# Build a pinned upstream static dependency with the Switch target compiler.
set -euo pipefail
: "${DEVKITPRO:?}" "${DEVKITA64:?}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
curl --fail --location --retry 3 --proto '=https' https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz -o "$tmp/zstd.tar.gz"
printf '%s  %s\n' 'eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3' "$tmp/zstd.tar.gz" | sha256sum -c -
tar -xzf "$tmp/zstd.tar.gz" -C "$tmp"
make -C "$tmp/zstd-1.5.7/lib" -j2 libzstd.a \
  CC="$DEVKITA64/bin/aarch64-none-elf-gcc" \
  AR="$DEVKITA64/bin/aarch64-none-elf-ar" \
  CFLAGS="-O2 -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE" \
  ZSTD_MULTITHREAD=0 ZSTD_LEGACY_SUPPORT=0
prefix="$DEVKITPRO/portlibs/switch"
install -Dm644 "$tmp/zstd-1.5.7/lib/libzstd.a" "$prefix/lib/libzstd.a"
install -Dm644 "$tmp/zstd-1.5.7/lib/zstd.h" "$prefix/include/zstd.h"
