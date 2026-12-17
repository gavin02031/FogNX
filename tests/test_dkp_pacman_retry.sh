#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/bin"
cat >"$tmp/bin/dkp-pacman" <<'MOCK'
#!/usr/bin/env bash
count_file="$MOCK_COUNT_FILE"
count=0
[[ -f "$count_file" ]] && count="$(cat "$count_file")"
count=$((count + 1))
printf '%s\n' "$count" >"$count_file"
printf '%s\n' "$*" >>"$MOCK_ARGS_FILE"
(( count > MOCK_FAILS )) && exit 0
exit 1
MOCK
cat >"$tmp/bin/sleep" <<'MOCK'
#!/usr/bin/env bash
printf '%s\n' "$1" >>"$MOCK_SLEEP_FILE"
MOCK
chmod +x "$tmp/bin/"*

export PATH="$tmp/bin:$PATH"
export MOCK_COUNT_FILE="$tmp/count"
export MOCK_ARGS_FILE="$tmp/args"
export MOCK_SLEEP_FILE="$tmp/sleeps"
export MOCK_FAILS=2
DKP_PACMAN_MAX_ATTEMPTS=4 DKP_PACMAN_BASE_DELAY=2 \
  bash "$repo_root/scripts/dkp-pacman-retry.sh" -Sy --needed package-a
[[ "$(cat "$MOCK_COUNT_FILE")" == 3 ]]
[[ "$(cat "$MOCK_SLEEP_FILE")" == $'2\n4' ]]
[[ "$(wc -l <"$MOCK_ARGS_FILE")" -eq 3 ]]

# Persistent package-manager failure stops exactly at the configured bound.
rm -f "$MOCK_COUNT_FILE" "$MOCK_SLEEP_FILE"
export MOCK_FAILS=99
if DKP_PACMAN_MAX_ATTEMPTS=2 DKP_PACMAN_BASE_DELAY=1 \
  bash "$repo_root/scripts/dkp-pacman-retry.sh" package-b; then
  echo "expected bounded retry failure" >&2
  exit 1
fi
[[ "$(cat "$MOCK_COUNT_FILE")" == 2 ]]

# Unsafe overrides are rejected before invoking dkp-pacman.
rm -f "$MOCK_COUNT_FILE"
if DKP_PACMAN_MAX_ATTEMPTS=999999999999999999999 \
  bash "$repo_root/scripts/dkp-pacman-retry.sh" package-c; then
  echo "expected oversized attempt limit rejection" >&2
  exit 1
fi
[[ ! -f "$MOCK_COUNT_FILE" ]]
if DKP_PACMAN_BASE_DELAY=31 bash "$repo_root/scripts/dkp-pacman-retry.sh" package-d; then
  echo "expected oversized base delay rejection" >&2
  exit 1
fi
[[ ! -f "$MOCK_COUNT_FILE" ]]

echo "dkp-pacman retry tests passed"
