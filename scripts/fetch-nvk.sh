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
# Some upstream driver archives omit the sibling Vulkan video headers.
# Derive the exact Vulkan-Headers release from the checksum-verified core header.
if [[ ! -f "$out/include/vk_video/vulkan_video_codec_h264std.h" ]]; then
  core="$out/include/vulkan/vulkan_core.h"
  patch=$(awk '$1=="#define" && $2=="VK_HEADER_VERSION" {print $3; exit}' "$core")
  major_minor=$(sed -nE 's/^#define VK_HEADER_VERSION_COMPLETE +VK_MAKE_API_VERSION\([0-9]+, *([0-9]+), *([0-9]+), *VK_HEADER_VERSION\).*/\1.\2/p' "$core")
  [[ "$patch" =~ ^[0-9]+$ && "$major_minor" =~ ^[0-9]+\.[0-9]+$ ]]
  version="$major_minor.$patch"
  curl --fail --location --retry 3 --proto '=https' "https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v$version.tar.gz" -o "$tmp/headers.tar.gz"
  mkdir "$tmp/headers"
  tar -xzf "$tmp/headers.tar.gz" -C "$tmp/headers" --strip-components=1 --no-same-owner --no-same-permissions
  upstream="$tmp/headers/include"
  # Refuse mismatched header releases rather than silently mixing API versions.
  test "$(awk '$1=="#define" && $2=="VK_HEADER_VERSION" {print $3; exit}' "$upstream/vulkan/vulkan_core.h")" = "$patch"
  cp -R "$upstream/vk_video" "$out/include/"
fi
# Validate every video include referenced by the packaged core header.
while IFS= read -r header; do
  test -f "$out/include/$header" || { echo "Missing Vulkan header: $header" >&2; exit 1; }
done < <(sed -nE 's/^#include "(vk_video\/[^"]+)".*/\1/p' "$out/include/vulkan/vulkan_core.h")
printf '%s\n' "$url" > "$out/FogNX-NVK-source-url.txt"
