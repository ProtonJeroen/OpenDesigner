#!/usr/bin/env bash
# Reproducible validation runner for OpenDesigner on the developer's own host.
#
#   ci/validation.sh diagnostics            toolchain, kernel and display state
#   ci/validation.sh native    [regex]      native build + CTest (build/)
#   ci/validation.sh gui       [regex]      targeted GUI tests, dedicated display
#   ci/validation.sh sanitizer [regex]      Clang ASan + UBSan build + CTest (build-san/)
#   ci/validation.sh container [regex]      reference container (delegates to ci/local-ci.sh)
#
# Every test action starts its own Xvfb on a display number that is verified free
# and exports DISPLAY itself. A developer's live desktop DISPLAY is therefore never
# inherited: a compositor that repositions windows (XWayland under KDE) changes window
# placement and focus semantics, which is what makes the command-panel legs fail
# outside a dedicated display. The screen geometry matches .github/workflows/build.yml
# and ci/local-ci.sh so local, container and CI results are comparable.
#
# The sanitizer action uses Clang because the Fedora GCC runtime is broken on this
# host: -fsanitize=address under GCC fails to link with
# "ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0". No host package is installed
# and no system library is symlinked; see docs/LOCAL_CI.md.
set -euo pipefail

ci_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${ci_dir}/.." && pwd)"
build_dir="${OPENDESIGNER_VALIDATION_BUILD:-${repo_root}/build}"
san_dir="${OPENDESIGNER_VALIDATION_SANITIZER_BUILD:-${repo_root}/build-san}"
build_jobs="${OPENDESIGNER_VALIDATION_JOBS:-4}"
ctest_jobs="${OPENDESIGNER_VALIDATION_CTEST_JOBS:-2}"
container_timeout="${OPENDESIGNER_VALIDATION_CONTAINER_TIMEOUT:-5400}"
container_name="${OPENDESIGNER_CI_CONTAINER_NAME:-opendesigner-ci}"
screen_spec="${OPENDESIGNER_VALIDATION_SCREEN:-1280x1024x24 +extension GLX}"
sanitizer_flags="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
display_pid=''
display_number=''
auth_dir=''

note() { printf 'validation: %s\n' "$*" >&2; }

start_display() {
    for candidate in $(seq 100 199); do
        if [ -e "/tmp/.X11-unix/X${candidate}" ] || [ -e "/tmp/.X${candidate}-lock" ]; then continue; fi
        display_number="${candidate}"
        break
    done
    if [ -z "${display_number}" ]; then
        note "no free display in :100-:199; refusing to reuse a display another session owns"
        return 1
    fi
    auth_dir="$(mktemp -d)"
    Xvfb ":${display_number}" -screen 0 ${screen_spec} -nolisten tcp \
        -auth "${auth_dir}/Xauthority" >/dev/null 2>&1 &
    display_pid=$!
    for _ in $(seq 1 100); do
        [ -e "/tmp/.X11-unix/X${display_number}" ] && break
        sleep 0.1
    done
    if ! kill -0 "${display_pid}" 2>/dev/null; then
        note "Xvfb :${display_number} exited during start-up"
        return 1
    fi
    export DISPLAY=":${display_number}" QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
    note "dedicated display :${display_number} (${screen_spec}, xcb, software GL)"
}

stop_display() {
    [ -n "${display_pid}" ] || return 0
    kill "${display_pid}" 2>/dev/null || true
    wait "${display_pid}" 2>/dev/null || true
    rm -f "/tmp/.X${display_number}-lock" "${auth_dir}/Xauthority" 2>/dev/null || true
    rmdir "${auth_dir}" 2>/dev/null || true
}
trap stop_display EXIT

configure_native() {
    if [ -f "${build_dir}/CMakeCache.txt" ]; then
        cmake --build "${build_dir}" -j "${build_jobs}"
    else
        cmake -S "${repo_root}" -B "${build_dir}" -G Ninja \
            -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON
        cmake --build "${build_dir}" -j "${build_jobs}"
    fi
}

configure_sanitizer() {
    if [ -f "${san_dir}/CMakeCache.txt" ]; then
        cmake --build "${san_dir}" -j "${build_jobs}"
    else
        cmake -S "${repo_root}" -B "${san_dir}" -G Ninja \
            -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOPENDESIGNER_BUILD_TESTS=ON \
            -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS="${sanitizer_flags}" \
            -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
        cmake --build "${san_dir}" -j "${build_jobs}"
    fi
}

run_ctest() {
    local tree="$1" regex="${2:-}"
    start_display
    if [ -n "${regex}" ]; then
        ctest --test-dir "${tree}" -C Release --output-on-failure -j "${ctest_jobs}" -R "${regex}"
    else
        ctest --test-dir "${tree}" -C Release --output-on-failure -j "${ctest_jobs}"
    fi
    # --output-on-failure only echoes the output of failing tests. Sanitizer
    # diagnostics from tests that still pass are only in this file, so point at
    # it instead of concluding that a clean console means a clean run.
    note "full per-test output: ${tree}/Testing/Temporary/LastTest.log"
}

diagnostics() {
    printf 'host: %s\n' "$(grep -m1 PRETTY_NAME /etc/os-release)"
    printf 'gcc: %s\nclang: %s\ncmake: %s\nninja: %s\n' \
        "$(g++ --version | head -1)" "$(clang++ --version | head -1)" \
        "$(cmake --version | head -1)" "$(ninja --version)"
    printf 'qt host: %s\n' "$(pkg-config --modversion Qt6Widgets 2>/dev/null || echo 'not found')"
    printf 'session: DISPLAY=%s XDG_SESSION_TYPE=%s\n' "${DISPLAY:-unset}" "${XDG_SESSION_TYPE:-unset}"
    printf 'xvfb running: %s\n' "$(pgrep -c Xvfb || echo 0)"
    printf 'x11 sockets: %s\n' "$(ls /tmp/.X11-unix 2>/dev/null | tr '\n' ' ')"
    printf 'shm: %s\n' "$(df -h /dev/shm | tail -1)"
    for tree in "${build_dir}" "${san_dir}"; do
        [ -f "${tree}/CMakeCache.txt" ] || { printf '%s: not configured\n' "${tree}"; continue; }
        printf '%s: %s\n' "${tree}" "$(grep -m1 'CMAKE_CXX_COMPILER:' "${tree}/CMakeCache.txt" || true)"
    done
}

run_container() {
    # `timeout N podman run` kills only the client: the container keeps running
    # and holds its Xvfb, which is how stale 26-hour containers arise. Bound the
    # run and stop the container by name when the bound is hit.
    local status=0
    timeout "${container_timeout}" "${ci_dir}/local-ci.sh" test || status=$?
    if [ "${status}" -eq 124 ] || [ "${status}" -eq 137 ]; then
        note "container run exceeded ${container_timeout}s; stopping container ${container_name}"
        podman stop --time=5 "${container_name}" >/dev/null 2>&1 || true
        return 1
    fi
    return "${status}"
}

action="${1:-diagnostics}"
shift || true
case "${action}" in
    diagnostics) diagnostics ;;
    native) configure_native; run_ctest "${build_dir}" "$*" ;;
    gui) configure_native
        gui_filter="$*"
        [ -n "${gui_filter}" ] || gui_filter='command-panel-positioning'
        run_ctest "${build_dir}" "${gui_filter}" ;;
    sanitizer) configure_sanitizer
        export ASAN_OPTIONS=detect_leaks=1:halt_on_error=0:abort_on_error=0
        export UBSAN_OPTIONS=print_stacktrace=1
        run_ctest "${san_dir}" "$*" ;;
    container) run_container ;;
    *) note "unknown action: ${action}"; exit 2 ;;
esac
