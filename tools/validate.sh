#!/usr/bin/env bash
# Five out-of-source profiles. Only simulated tests, never run the hardware service.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
mkdir -p build/evidence
logs=$(mktemp -d "$PWD/build/evidence/matrix.XXXXXX")
echo "$logs"
export HOME=$logs/home XDG_RUNTIME_DIR=$logs/run XDG_CONFIG_HOME=$logs/config
export XDG_DATA_HOME=$logs/data XDG_CACHE_HOME=$logs/cache XDG_STATE_HOME=$logs/state
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
unset DBUS_SESSION_BUS_ADDRESS DISPLAY WAYLAND_DISPLAY BATTERY_TEST_HOME BATTERY_TEST_SYSFS
export DBUS_SYSTEM_BUS_ADDRESS="unix:path=$logs/no-system-bus" QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 TSAN_OPTIONS=halt_on_error=1

run_profile() {
    local profile=$1
    shift
    cmake -S . -B "build/$profile" -G Ninja -DBUILD_TESTING=ON "$@" 2>&1 | tee "$logs/$profile.config"
    cmake --build "build/$profile" -j "${JOBS:-6}" 2>&1 | tee "$logs/$profile.build"
    ctest --test-dir "build/$profile" -j3 --output-on-failure --no-tests=error 2>&1 | tee "$logs/$profile.test"
}

core=(-DBUILD_DBUS_SERVICE=OFF -DBUILD_DESKTOP=OFF)
clang=(-DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++)
run_profile release -DCMAKE_BUILD_TYPE=Release
run_profile debug -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-Wall -Wextra -Wpedantic -Wshadow'
run_profile asan "${clang[@]}" '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer'
run_profile core -DCMAKE_BUILD_TYPE=Release "${core[@]}"
run_profile tsan "${clang[@]}" "${core[@]}" '-DCMAKE_CXX_FLAGS=-fsanitize=thread -fno-omit-frame-pointer'
