#!/usr/bin/env bash
# Retry transient devkitPro mirror/database failures consistently across builds.
set -euo pipefail

max_attempts="${DKP_PACMAN_MAX_ATTEMPTS:-4}"
base_delay="${DKP_PACMAN_BASE_DELAY:-3}"

if [[ "$#" -eq 0 ]]; then
  echo "usage: dkp-pacman-retry.sh <dkp-pacman arguments...>" >&2
  exit 2
fi
if ! [[ "$max_attempts" =~ ^[1-9][0-9]*$ && "$base_delay" =~ ^[1-9][0-9]*$ ]]; then
  echo "retry settings must be positive integers" >&2
  exit 2
fi
# Keep environment overrides bounded: malformed CI configuration must not
# overflow shell arithmetic or turn a package outage into an hours-long wait.
if (( max_attempts > 8 || base_delay > 30 )); then
  echo "retry settings exceed safe limits (max attempts: 8, base delay: 30s)" >&2
  exit 2
fi

for ((attempt=1; attempt<=max_attempts; attempt++)); do
  if dkp-pacman "$@"; then
    exit 0
  fi
  if (( attempt == max_attempts )); then
    echo "dkp-pacman failed after $max_attempts attempts: $*" >&2
    exit 1
  fi
  delay=$((base_delay * (1 << (attempt - 1))))
  if (( delay > 60 )); then
    delay=60
  fi
  echo "dkp-pacman failed; retrying in ${delay}s (attempt $((attempt + 1))/$max_attempts): $*" >&2
  sleep "$delay"
done
