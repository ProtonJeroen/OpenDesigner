#!/usr/bin/env bash
# Local CI runner for OpenDesigner: builds and tests the repository inside the
# reference container defined by ci/Containerfile (Ubuntu 24.04, Qt 6.4.2,
# Open CASCADE 7.9.3), mirroring .github/workflows/build.yml.
#
#   ci/local-ci.sh image     build the reference image
#   ci/local-ci.sh test      configure, build and run the full CTest suite
#   ci/local-ci.sh all       both of the above
#   ci/local-ci.sh shell     interactive shell in the reference environment
#   ci/local-ci.sh quality   run the package B1 quality engine in the container
#   ci/local-ci.sh sanitizer configure, build and run the Clang sanitizer suite
#   ci/local-ci.sh cleanup   remove containers owned by this task (B0-F002)
#
# The wayland-* actions run the same repository against the second kernel
# configuration (ci/Containerfile.wayland: OCCT 7.9.3 built with the egl-gles
# profile, plus a headless weston compositor) and the native Wayland rendering
# backend:
#
#   ci/local-ci.sh wayland-image    build the native Wayland image
#   ci/local-ci.sh wayland-test     configure, build and run the relevant
#                                     regression legs under native Wayland
#   ci/local-ci.sh wayland-versions build, then report the Wayland environment
#                                     and which rendering toolkit is linked
#   ci/local-ci.sh wayland-shell    interactive shell in that environment
#
# The host Qt and Open CASCADE installations are never touched: the container
# carries its own kernel under /opt/occt-7.9.3 (GLX) or /opt/occt-7.9.3-egl
# (EGL/GLES). The repository is copied to a staging tree first, so private *.odc
# documents, the native build directory and Git metadata stay out of the
# container. See docs/LOCAL_CI.md.
set -euo pipefail

image="${OPENDESIGNER_CI_IMAGE:-opendesigner-ci-occt793:latest}"
ci_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${ci_dir}/.." && pwd)"

# Task-owned container identity plus bounded cleanup (B0-F002).
# Podman detaches the container from the client: killing the client leaves the
# container running, which is how the stale 26-hour validation containers arose.
source "${ci_dir}/container-ownership.sh"
container_ownership_init
stage_dir="${OPENDESIGNER_CI_STAGE:-/tmp/opendesigner-ci-src}"
build_dir="${OPENDESIGNER_CI_BUILD:-/tmp/opendesigner-ci-build}"
context_dir="${OPENDESIGNER_CI_CONTEXT:-/tmp/opendesigner-ci-context}"
occt_archive="${OPENDESIGNER_OCCT_ARCHIVE:-/tmp/occt-7.9.3.tar.gz}"
build_jobs="${OPENDESIGNER_CI_JOBS:-4}"
ctest_jobs="${OPENDESIGNER_CI_CTEST_JOBS:-2}"

# Sanitizer route (B0-F003, B0-F004): a separate artifact tree and log directory
# so instrumented objects can never be confused with the native ones, plus the
# measured 4.55x instrumented overhead rounded up to a 5x timeout scale.
san_build_dir="${OPENDESIGNER_CI_SANITIZER_BUILD:-/tmp/opendesigner-ci-san-build}"
san_log_dir="${OPENDESIGNER_CI_SANITIZER_LOGS:-/tmp/opendesigner-ci-san-logs}"
san_scale="${OPENDESIGNER_CI_TIMEOUT_SCALE:-5}"
# B1-F010: the sanitizer driver is selectable, and g++ is the default inside the
# reference image. Ubuntu 24.04 ships only clang 18.1.3, and that compiler rejects
# valid code in this project (see the reproducer in docs/CODE_QUALITY_AUDIT.md):
# std::is_constructible_v<T> evaluates false for a nested class T that has a
# default member initializer while std::is_default_constructible_v<T> and the
# __is_constructible builtin both evaluate true, and direct construction of T
# compiles. GCC 13, which owns the libstdc++ 13 headers used by both compilers,
# accepts the same code. Override with OPENDESIGNER_CI_SANITIZER_CC=clang++ on a
# toolchain without the defect (the Fedora host clang builds this project).
san_cc="${OPENDESIGNER_CI_SANITIZER_CC:-g++}"

# Native Wayland route (v0.5.8 W2c.2). Everything is separate from the GLX
# reference route by default: its own image tag, its own CMake artifact tree,
# its own Containerfile. The staged source tree and the OCCT source archive are
# shared deliberately: the archive is the same pinned, checksum-verified file
# for both kernels, and the staged tree is rebuilt from the repository on every
# action. Override any of these with the matching OPENDESIGNER_CI_WAYLAND_*
# variable.
wayland_image="${OPENDESIGNER_CI_WAYLAND_IMAGE:-opendesigner-ci-occt793-wayland:latest}"
wayland_build_dir="${OPENDESIGNER_CI_WAYLAND_BUILD:-/tmp/opendesigner-ci-wayland-build}"
wayland_containerfile="${OPENDESIGNER_CI_WAYLAND_CONTAINERFILE:-${ci_dir}/Containerfile.wayland}"
containerfile="${OPENDESIGNER_CI_CONTAINERFILE:-${ci_dir}/Containerfile}"

# The regression legs that exercise the viewport, picking, selection, reference
# geometry and command sessions: the behaviour the native Wayland backend must
# preserve. The two keyboard-input legs are part of the set as well: they are
# registered only in this build, because keyboard routing through the window
# exists only under native Wayland, so nothing else would ever run them.
# Widen with OPENDESIGNER_CI_WAYLAND_TEST_FILTER to run more.
wayland_test_filter="${OPENDESIGNER_CI_WAYLAND_TEST_FILTER:-^(viewport-pixel-scaling-(window|conversions|projection|picking|resize|framebuffer)(-hidpi)?|rotate-face-[a-z-]+(-hidpi)?|selection-contours|automatic-selection(-hidpi)?|selection-context|rotation-pivot|reference-geometry|command-sessions|command-session-invariants|window-close-lifecycle|(move-face|profile-extrusion)-keyboard-input)$}"

# Extra bind mounts for one action, spliced into every container() call. Kept
# as an array so the sanitizer tree and its log directory can be shared with the
# host without changing the native route's mounts.
extra_mounts=()

stage_source() {
    mkdir -p "${stage_dir}" "${build_dir}"
    rsync -a --delete \
        --exclude '.odc' --exclude '*.odc' \
        --exclude 'build/' --exclude '.git/' --exclude 'smb:/' \
        --exclude 'dist/' --exclude 'ci/' \
        "${repo_root}/" "${stage_dir}/"
    cp "${ci_dir}/occt-dependency.sh" "${stage_dir}/ci-occt-dependency.sh"
    # Tracked analyzer C++ fixtures remain part of the complete corpus manifest.
    mkdir -p "${stage_dir}/ci/clang-tidy-backport"
    rsync -a --delete --exclude __pycache__/ --exclude '.odc' --exclude '*.odc' "${ci_dir}/clang-tidy-backport/" "${stage_dir}/ci/clang-tidy-backport/"
    # The native Wayland harness runs inside the container, so it has to be part
    # of the staged tree; the rsync above excludes ci/ on purpose.
    mkdir -p "${stage_dir}/ci"
    cp "${ci_dir}/wayland-harness.sh" "${stage_dir}/ci/wayland-harness.sh"
    chmod +x "${stage_dir}/ci/wayland-harness.sh"
    # Corpus manifest for the quality engine. The staged tree has no .git, so
    # `git ls-files` cannot define the corpus inside the container; the host's
    # tracked-file list is written out instead and passed to the engine through
    # OPENDESIGNER_QUALITY_CORPUS_MANIFEST. The corpus definition is therefore
    # identical to the host's, and the engine refuses any manifest entry that is
    # not present in the staged tree.
    git -C "${repo_root}" ls-files > "${stage_dir}/quality-corpus-manifest.txt"
}

container() {
    # --shm-size: Podman gives a container only 63 MB of /dev/shm by default,
    # which is tight for Xvfb plus the hardware OpenGL pipelines that the GUI
    # tests drive. 1 GB keeps the headless runs well inside the budget.
    # --name/--cidfile: the container belongs to this task alone, so cleanup
    # can identify it after the client is killed and can never touch a container
    # another session owns. --rm still removes it on a normal exit; the EXIT
    # trap in container-ownership.sh covers the abnormal ones.
    container_ownership_free_name
    rm -f "${cid_file}" 2>/dev/null || true
    container_ownership_run podman run --rm --name "${container_name}" \
        --cidfile "${cid_file}" \
        --userns=keep-id \
        --shm-size=1g \
        -v "${stage_dir}:/work:z" \
        -v "${build_dir}:/build:z" \
        ${extra_mounts[@]+"${extra_mounts[@]}"} \
        -w /work \
        "${image}" "$@"
}

build_image() {
    # The build context is staged outside the repository so the 48 MB kernel
    # archive never enters Git: an already-verified archive is copied in, and
    # ci/occt-dependency.sh checks its pinned sha256 either way. The selected
    # Containerfile is always copied in under the name Containerfile, so the
    # GLX and native Wayland images are built from the same context layout and
    # only the recipe differs.
    mkdir -p "${context_dir}/occt-cache"
    cp "${containerfile}" "${context_dir}/Containerfile"
    cp "${ci_dir}/occt-dependency.sh" "${context_dir}/"
    mkdir -p "${context_dir}/clang-tidy-backport"
    rsync -a --delete --exclude __pycache__/ "${ci_dir}/clang-tidy-backport/" "${context_dir}/clang-tidy-backport/"
    if [ -s "${occt_archive}" ]; then
        cp "${occt_archive}" "${context_dir}/occt-cache/occt-7.9.3.tar.gz"
    fi
    podman build -f "${context_dir}/Containerfile" -t "${image}" "${context_dir}"
}

configure() {
    # CMAKE_EXPORT_COMPILE_COMMANDS: the package B1 quality engine (clang-tidy,
    # compiler warnings) needs the real compilation database, and generating it
    # here costs nothing for the native route. Quality explicitly enables the
    # existing Box observer to obtain its real contexts; ordinary routes keep OFF.
    container cmake -S /work -B /build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DOPENDESIGNER_ENABLE_BOX_SHADOW="${OPENDESIGNER_CI_BOX_SHADOW:-OFF}" \
        -DOPENDESIGNER_REQUIRE_QUALITY_CONTEXTS="${OPENDESIGNER_CI_QUALITY_CONTEXTS:-OFF}"
}

compile() {
    container cmake --build /build -j "${build_jobs}"
}

run_tests() {
    # xvfb-run must not become the container's PID 1. Xvfb signals readiness with
    # SIGUSR1 to its parent, and Podman does not deliver that signal to the
    # container init process, so xvfb-run waits forever and CTest never starts.
    # A bare `container xvfb-run ...` is exec'd into PID 1 and hangs, and so is
    # `bash -c '<one command>'`, because bash exec's the last command of -c.
    # The trailing `exit` forces bash to fork xvfb-run instead, keeping bash as
    # PID 1.
    container bash -c "xvfb-run -a -s '-screen 0 1280x1024x24 +extension GLX' \
        ctest --test-dir /build -C Release --output-on-failure -j ${ctest_jobs}; \
        status=\$?; echo 'ctest exit status: '\${status}; exit \${status}"
}

select_wayland() {
    # Switches this action onto the second kernel configuration: its own image
    # tag, Containerfile and CMake artifact tree, so a native Wayland build can
    # neither overwrite nor be mistaken for the GLX reference build.
    image="${wayland_image}"
    containerfile="${wayland_containerfile}"
    build_dir="${wayland_build_dir}"
}

configure_wayland() {
    # -DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON is accepted only by a kernel whose
    # CMake configuration exports OpenCASCADE_WITH_GLES2, i.e. the egl-gles
    # profile; the gate in CMakeLists.txt then links TKOpenGles and nothing else
    # that provides EGL entry points. The compile database is generated here as
    # well so the same source can be measured by the quality engine.
    container cmake -S /work -B /build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        -DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON
}

compile_wayland() {
    container cmake --build /build -j "${build_jobs}"
}

wayland_versions() {
    # A native Wayland result is only comparable with the same compositor, Qt
    # client plugin and kernel toolkit, so all of them are stated before the
    # tests run. The last check is a contract, not decoration: the egl-gles
    # kernel must not contain TKOpenGl at all.
    container bash -c '
        echo "weston:  $(weston --version 2>&1 | head -1)"
        echo "qt:      $(qmake6 -query QT_VERSION)"
        ls /usr/lib/x86_64-linux-gnu/qt6/plugins/platforms/libqwayland-egl.so
        grep -m1 "define OCC_VERSION_COMPLETE" /opt/occt-7.9.3-egl/include/opencascade/Standard_Version.hxx
        grep -m1 "OpenCASCADE_WITH_GLES2" /opt/occt-7.9.3-egl/lib/cmake/opencascade/OpenCASCADEConfig.cmake
        ls /opt/occt-7.9.3-egl/lib/libTKOpenGles.so
        if [ -e /opt/occt-7.9.3-egl/lib/libTKOpenGl.so ]; then
            echo "FAIL: the egl-gles kernel contains libTKOpenGl.so" >&2
            exit 1
        fi
    '
}

wayland_linkage() {
    # The build contract is that exactly one rendering toolkit reaches the
    # application, so the evidence is the linked binary, not the CMake
    # configuration. libTKOpenGles.so does not match the libTKOpenGl.so pattern
    # because of the trailing "es", so the two counts are independent.
    container bash -c '
        echo "linked OCCT rendering toolkits in /build/OpenDesigner:"
        ldd /build/OpenDesigner | grep -E "TKOpenGl" || echo "  (none)"
        echo "TKOpenGles count: $(ldd /build/OpenDesigner | grep -c "libTKOpenGles\.so")"
        echo "TKOpenGl count:   $(ldd /build/OpenDesigner | grep -c "libTKOpenGl\.so")"
        echo "Qt OpenGLWidgets: $(ldd /build/OpenDesigner | grep -c "libQt6OpenGLWidgets\.so")"
    '
}

wayland_test_exclude=""
wayland_keyboard_filter='^(move-face|profile-extrusion)-keyboard-input$'

run_wayland_tests() {
    # ci/wayland-harness.sh starts the headless weston compositor, prints the
    # EGL/GL evidence and runs ctest with DISPLAY unset and QT_QPA_PLATFORM=wayland
    # inside that session. bash stays PID 1 (the trailing commands force a fork,
    # see run_tests). The filter is the viewport/picking/selection/session set the
    # native backend must preserve; widen it with OPENDESIGNER_CI_WAYLAND_TEST_FILTER.
    # No --width/--height here: the harness default desktop (3840x2160) is sized so
    # the QT_SCALE_FACTOR=2 legs can get their 2x drawable out of the compositor.
    # OPENDESIGNER_CI_WAYLAND_SEAT_FOCUS=1 asks the harness for its --seat-focus
    # route (weston's x11 backend on a private Xvfb), the only configuration of
    # this weston build measured to give a client window keyboard focus. The
    # keyboard legs need it; the legs that do not type stay on the headless
    # backend, where the compositor has no focus source at all.
    harness_flags=""
    if [ "${OPENDESIGNER_CI_WAYLAND_SEAT_FOCUS:-0}" = "1" ]; then
        harness_flags="--seat-focus"
    fi
    container bash -c "bash /work/ci/wayland-harness.sh ${harness_flags} -- \
        ctest --test-dir /build -C Release --output-on-failure -j ${ctest_jobs} -R '${wayland_test_filter}' -E '${wayland_test_exclude}'; \
        status=\$?; echo 'ctest exit status: '\${status}; exit \${status}"
}

versions() {
    container bash -c '
        echo "compiler: $(g++ --version | head -1)"
        echo "clang:    $(clang++ --version | head -1)"
        echo "tidy:     $(clang-tidy --version | grep -m1 -i 'version')"
        echo "format:   $(clang-format --version)"
        echo "cmake:    $(cmake --version | head -1)"
        echo "ninja:    $(ninja --version)"
        echo "python:   $(python3 --version)"
        echo "qt:       $(qmake6 -query QT_VERSION) (qmake $(qmake6 -version | head -1))"
        echo "occt config: $(ls /opt/occt-7.9.3/lib/cmake/opencascade/OpenCASCADEConfig.cmake)"
        grep -m1 "define OCC_VERSION_COMPLETE" /opt/occt-7.9.3/include/opencascade/Standard_Version.hxx
        ls /opt/occt-7.9.3/lib/libTKernel.so.* | head -1
        echo "system occt packages: $(dpkg -l | grep -c occt || true)"
    '
}

sanitizer_versions() {
    # B0-F003: the sanitizer route must state its compiler and runtime versions,
    # because a report signature is only comparable with the same toolchain.
    # The selected driver is named first: the classification baseline records
    # which compiler produced it (B1-F010 makes that a load-bearing detail).
    container bash -c "
        echo \"sanitizer driver: ${san_cc}\"
        echo \"clang:   \$(clang++ --version | head -1)\"
        echo \"gcc:     \$(g++ --version | head -1)\"
        echo \"python:  \$(python3 --version)\"
        python3 -c \"from clang import cindex; print(\\\"libclang: cursor-kinds=%d\\\" % len([n for n in dir(cindex.CursorKind) if n.isupper()]))\"
        echo \"occt:    \$(grep -m1 \"define OCC_VERSION_COMPLETE\" /opt/occt-7.9.3/include/opencascade/Standard_Version.hxx)\"
        echo \"asan runtime: \$(g++ -print-file-name=libasan.so)\"
        echo \"ubsan runtime: \$(g++ -print-file-name=libubsan.so)\"
    "
}

sanitizer_workspace() {
    # Shared by configure, build and test so all three steps see the same
    # isolated artifact tree and the host log directory.
    mkdir -p "${san_build_dir}" "${san_log_dir}"
    extra_mounts=(-v "${san_build_dir}:/build-san:z" -v "${san_log_dir}:/logs:z")
}

configure_sanitizer() {
    # Isolated artifact tree (/build-san) and the 5x timeout scale (B0-F004: the
    # measured instrumented overhead is 4.55x the native duration, and `ctest
    # --timeout` does not override a per-test TIMEOUT property). ${san_cc} is the
    # sanitizer driver (B1-F010 explains why that is g++ in this image); only
    # OpenDesigner translation units carry -fsanitize, the OCCT kernel and Qt
    # libraries in this image are not instrumented.
    container cmake -S /work -B /build-san -G Ninja \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOPENDESIGNER_BUILD_TESTS=ON \
        -DOPENDESIGNER_TEST_TIMEOUT_SCALE="${san_scale}" \
        -DCMAKE_CXX_COMPILER="${san_cc}" \
        -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
        -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
}

compile_sanitizer() {
    container cmake --build /build-san -j "${build_jobs}"
}

run_sanitizer_tests() {
    # The complete log is preserved on the host, not just the console summary:
    # B0-F003 requires reading whole reports to group them into signatures.
    # bash stays PID 1 (the trailing commands force a fork, see run_tests).
    container bash -c "set -o pipefail; \
        ASAN_OPTIONS=detect_leaks=1:halt_on_error=0:abort_on_error=0 \
        UBSAN_OPTIONS=print_stacktrace=1 \
        xvfb-run -a -s '-screen 0 1280x1024x24 +extension GLX' \
        ctest --test-dir /build-san -C Release --output-on-failure -j ${ctest_jobs} \
        2>&1 | tee /logs/sanitizer-ctest.log; \
        status=\$?; \
        cp /build-san/Testing/Temporary/LastTest.log /logs/LastTest.log; \
        echo 'ctest exit status: '\${status}; exit \${status}"
}

classify_sanitizer() {
    # The classification runs on the host with the same engine that produced
    # every other baseline, so the reference-container numbers are directly
    # comparable with the Fedora host numbers.
    python3 "${repo_root}/tools/quality/quality.py" sanitize \
        --log "${san_log_dir}/LastTest.log" --out "${san_log_dir}/sanitizer.json"
    echo "classification written to ${san_log_dir}/sanitizer.json"
    echo "promote it with: cp ${san_log_dir}/sanitizer.json docs/quality-baseline/sanitizer.json"
}

run_quality() {
    # The engine runs against the staged tree inside the reference container, so
    # the Ubuntu 24.04 numbers can be compared with the Fedora host numbers.
    # The committed baseline in docs/quality-baseline/ is part of the staged
    # tree, so `check` gates a fresh measurement against it without writing
    # anything into the container's copy of the repository. The analysis needs
    # the real compilation database, so the native configure and build run first.
    mkdir -p "${san_log_dir}"
    extra_mounts=(-v "${san_log_dir}:/logs:z")
    container bash -c "set -o pipefail; \
        export OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt; \
        python3 tools/quality/quality.py selftest --out /logs/selftest.json && \
        python3 tools/quality/quality.py check --compile-db /build/compile_commands.json --workers ${build_jobs} --out /logs/metrics.json && \
        python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --out /logs/warnings.json --gate && \
        python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers ${build_jobs} --out /logs/tidy.json --gate && \
        python3 tools/quality/quality.py format --compile-db /build/compile_commands.json --out /logs/formatting.json; \
        status=\$?; echo 'quality exit status: '\${status}; exit \${status}"
    extra_mounts=()
}

action="${1:-all}"
case "${action}" in
    image) build_image ;;
    cleanup) container_ownership_cleanup ;;
    # Runs an arbitrary command inside the task-owned container: used by
    # ci/test-container-cleanup.sh to exercise the cleanup paths without a build.
    container-action) container "${@:2}" ;;
    stage) stage_source ;;
    configure) stage_source; configure ;;
    build) stage_source; compile ;;
    test) stage_source; configure; compile; run_tests ;;
    versions) stage_source; configure; versions ;;
    quality) stage_source; OPENDESIGNER_CI_BOX_SHADOW=ON OPENDESIGNER_CI_QUALITY_CONTEXTS=ON configure; compile; run_quality ;;
    sanitizer) stage_source; sanitizer_workspace; sanitizer_versions;
               configure_sanitizer; compile_sanitizer; run_sanitizer_tests;
               extra_mounts=(); classify_sanitizer ;;
    sanitizer-tests) sanitizer_workspace; run_sanitizer_tests;
                     extra_mounts=(); classify_sanitizer ;;
    shell) stage_source; container bash ;;
    # Native Wayland route: the second kernel configuration end to end. wayland-
    # image is the expensive step (the pinned kernel is compiled from source),
    # so it is a separate action and the image is cached by Podman afterwards.
    wayland-image) select_wayland; build_image ;;
    wayland-versions) select_wayland; stage_source; wayland_versions;
                      configure_wayland; compile_wayland; wayland_linkage ;;
    wayland-test-headless)
        select_wayland
        OPENDESIGNER_CI_WAYLAND_SEAT_FOCUS=0
        wayland_test_exclude="$wayland_keyboard_filter"
        stage_source; configure_wayland; compile_wayland; run_wayland_tests ;;
    wayland-test-seat-focus)
        select_wayland
        OPENDESIGNER_CI_WAYLAND_SEAT_FOCUS=1
        wayland_test_filter="$wayland_keyboard_filter"
        stage_source; configure_wayland; compile_wayland; run_wayland_tests ;;
    wayland-test) select_wayland; stage_source; configure_wayland; compile_wayland;
                  run_wayland_tests ;;
    wayland-shell) select_wayland; stage_source; container bash ;;
    all) build_image; stage_source; configure; compile; run_tests ;;
    *) echo "unknown action: ${action}" >&2; exit 2 ;;
esac
