#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail

source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${NKPHOTOS_BUILD_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/nkphotos-build}"
state_dir="${XDG_STATE_HOME:-$HOME/.local/state}/nkphotos"
profile_dir="${NKPHOTOS_DEV_PROFILE:-${XDG_DATA_HOME:-$HOME/.local/share}/nkphotos-dev/profile}"
mkdir -p -- "$state_dir" "$build_dir" "$profile_dir"
exec > >(tee -a "$state_dir/dev.log") 2>&1
trap 'status=$?; if command -v notify-send >/dev/null; then notify-send "NkPhotos" "Development launch failed. See $state_dir/dev.log" || true; fi; exit "$status"' ERR

# Serialize incremental builds when the desktop icon is clicked repeatedly.
exec 9>"$build_dir/dev-build.lock"
flock 9
cmake -S "$source_dir" -B "$build_dir" -G Ninja -DNKPHOTOS_BUILD_TESTS=OFF
cmake --build "$build_dir" --target nkphotos --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
flock -u 9
exec 9>&-

# Read editable QML directly; never reuse a compiled on-disk QML cache.
export QML_DISABLE_DISK_CACHE=1
export QT_FORCE_STDERR_LOGGING=1
"$build_dir/nkphotos" --qml-dir "$source_dir/qml" --profile "$profile_dir" "$@"
