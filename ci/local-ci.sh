#!/usr/bin/env bash
# Local CI runner for OpenDesigner: builds and tests the repository inside the
# reference container defined by ci/Containerfile (Ubuntu 24.04, Qt 6.4.2,
# Open CASCADE 7.9.3), mirroring .github/workflows/build.yml.
#
#   ci/local-ci.sh image     build the reference image
#   ci/local-ci.sh test      configure, build and run the full CTest suite
#   ci/local-ci.sh all       both of the above
#   ci/local-ci.sh shell     interactive shell in the reference environment
#
# The host Qt and Open CASCADE installations are never touched: the container
# carries its own kernel under /opt/occt-7.9.3. The repository is copied to a
# staging tree first, so private *.odc documents, the native build directory and
# Git metadata stay out of the container. See docs/LOCAL_CI.md.
set -euo pipefail

image="${OPENDESIGNER_CI_IMAGE:-opendesigner-ci-occt793:latest}"
ci_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${ci_dir}/.." && pwd)"
stage_dir="${OPENDESIGNER_CI_STAGE:-/tmp/opendesigner-ci-src}"
build_dir="${OPENDESIGNER_CI_BUILD:-/tmp/opendesigner-ci-build}"
context_dir="${OPENDESIGNER_CI_CONTEXT:-/tmp/opendesigner-ci-context}"
occt_archive="${OPENDESIGNER_OCCT_ARCHIVE:-/tmp/occt-7.9.3.tar.gz}"
build_jobs="${OPENDESIGNER_CI_JOBS:-4}"
ctest_jobs="${OPENDESIGNER_CI_CTEST_JOBS:-2}"

stage_source() {
    mkdir -p "${stage_dir}" "${build_dir}"
    rsync -a --delete \
        --exclude '.odc' --exclude '*.odc' \
        --exclude 'build/' --exclude '.git/' --exclude 'smb:/' \
        --exclude 'dist/' --exclude 'ci/' \
        "${repo_root}/" "${stage_dir}/"
    cp "${ci_dir}/occt-dependency.sh" "${stage_dir}/ci-occt-dependency.sh"
}

container() {
    # --shm-size: Podman gives a container only 63 MB of /dev/shm by default,
    # which is tight for Xvfb plus the hardware OpenGL pipelines that the GUI
    # tests drive. 1 GB keeps the headless runs well inside the budget.
    podman run --rm --name opendesigner-ci \
        --userns=keep-id \
        --shm-size=1g \
        -v "${stage_dir}:/work:z" \
        -v "${build_dir}:/build:z" \
        -w /work \
        "${image}" "$@"
}

build_image() {
    # The build context is staged outside the repository so the 48 MB kernel
    # archive never enters Git: an already-verified archive is copied in, and
    # ci/occt-dependency.sh checks its pinned sha256 either way.
    mkdir -p "${context_dir}/occt-cache"
    cp "${ci_dir}/Containerfile" "${ci_dir}/occt-dependency.sh" "${context_dir}/"
    if [ -s "${occt_archive}" ]; then
        cp "${occt_archive}" "${context_dir}/occt-cache/occt-7.9.3.tar.gz"
    fi
    podman build -f "${context_dir}/Containerfile" -t "${image}" "${context_dir}"
}

configure() {
    container cmake -S /work -B /build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON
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

versions() {
    container bash -c '
        echo "compiler: $(g++ --version | head -1)"
        echo "cmake:    $(cmake --version | head -1)"
        echo "qt:       $(qmake6 -query QT_VERSION) (qmake $(qmake6 -version | head -1))"
        echo "occt config: $(ls /opt/occt-7.9.3/lib/cmake/opencascade/OpenCASCADEConfig.cmake)"
        grep -m1 "define OCC_VERSION_COMPLETE" /opt/occt-7.9.3/include/opencascade/Standard_Version.hxx
        ls /opt/occt-7.9.3/lib/libTKernel.so.* | head -1
        echo "system occt packages: $(dpkg -l | grep -c occt || true)"
    '
}

action="${1:-all}"
case "${action}" in
    image) build_image ;;
    stage) stage_source ;;
    configure) stage_source; configure ;;
    build) stage_source; compile ;;
    test) stage_source; configure; compile; run_tests ;;
    versions) stage_source; configure; versions ;;
    shell) stage_source; container bash ;;
    all) build_image; stage_source; configure; compile; run_tests ;;
    *) echo "unknown action: ${action}" >&2; exit 2 ;;
esac
