#!/usr/bin/env bash
# Fetch a pinned, checksum-verified upstream release; do not execute package contents.
set -euo pipefail
out="${1:?usage: bash scripts/fetch-nvk.sh OUTPUT_DIRECTORY}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
url="https://github.com/jhuz0/nvk-switch/releases/download/nvk-switch-mesa-25.0.7-r1/nvk-switch-25.0.7.tar.xz"
archive="$tmp/nvk-switch-25.0.7.tar.xz"
curl --fail --location --retry 3 --connect-timeout 20 --max-time 300 --proto '=https' "$url" -o "$archive"
printf '%s  %s\n' '4ab244f982dc078aaff8c58640d7cf8a0f3ab43bbf2daadfd00c02fbf352af86' "$archive" | sha256sum -c -
mkdir "$tmp/extract"
tar -xJf "$archive" -C "$tmp/extract" --no-same-owner --no-same-permissions
mapfile -t libs < <(find "$tmp/extract" -type f -path '*/lib/libvulkan.a')
if [[ ${#libs[@]} != 1 ]]; then echo "Expected exactly one NVK archive" >&2; exit 1; fi
root="$(dirname "$(dirname "${libs[0]}")")"
test -f "$root/include/vulkan/vulkan.h"
test -f "$root/NOTICE.md"
printf '%s  %s\n' 'ff65a74b46fe749f6be73eac3c8968d70e312c7646f815f26b69f4aa35737d26' "${libs[0]}" | sha256sum -c -
cp -R "$root/." "$out/"
printf '%s\n' "$url" > "$out/FogNX-NVK-source-url.txt"
