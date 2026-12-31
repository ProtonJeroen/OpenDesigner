#!/usr/bin/env bash
# Shared Open CASCADE dependency definition for OpenDesigner reference environments.
#
# Both GitHub Actions (.github/workflows/build.yml) and the local CI container
# (ci/Containerfile) install the geometry kernel by running this script, so the
# two environments cannot drift apart. See docs/OCCT_KERNEL_POLICY.md for the
# policy this implements and docs/LOCAL_CI.md for the local workflow.
#
# Reference kernel: OCCT 7.9.3, official tag V7_9_3 of Open-Cascade-SAS/OCCT.
# The source is fetched by commit, not by tag name, and the archive checksum is
# pinned, so a moved tag or a re-generated archive cannot change the kernel.
#
# OCCT_RENDER_PROFILE selects one of two kernel configurations. Both build the
# same pinned source with the same checksum; they differ only in the rendering
# toolkit they produce. Each profile must be installed into its own prefix and
# built in its own directory: see ci/Containerfile (glx) and
# ci/Containerfile.wayland (egl-gles).
set -euo pipefail

: "${OCCT_VERSION:=7.9.3}"
: "${OCCT_TAG:=V7_9_3}"
: "${OCCT_COMMIT:=a016080bf6738d6aeae020badee4e888ad1540a5}"
: "${OCCT_SOURCE_SHA256:=c533f2667b59921bd6bd40ce82e7b9900b0289ccc731af5fdeeba097de80ef0f}"
: "${OCCT_BUILD_JOBS:=4}"
: "${OCCT_RENDER_PROFILE:=glx}"

if [ "$#" -lt 1 ]; then
    echo "usage: OCCT_RENDER_PROFILE=glx|egl-gles ci/occt-dependency.sh <install-prefix> [build-directory]" >&2
    exit 2
fi

install_prefix="$1"
build_dir="${2:-/tmp/occt-${OCCT_VERSION}-${OCCT_RENDER_PROFILE}-build}"
source_archive="${build_dir}/occt-${OCCT_VERSION}.tar.gz"

# Two kernel configurations, deliberately separated by install prefix, build
# directory and container tag so neither can overwrite the other:
#
#   glx       X11/GLX window creation and the TKOpenGl desktop-GL toolkit. This
#             is the reference configuration and the default; these are the
#             flags the GitHub Actions kernel cache was keyed against.
#   egl-gles  EGL context adoption and the TKOpenGles toolkit: the native
#             Wayland configuration proven by the W2a/W2b/W2c.1 probes.
#             USE_XLIB=OFF drops HAVE_XLIB, so V3dViewerSupport cannot attempt
#             X11 window creation; USE_OPENGL=OFF drops TKOpenGl entirely, which
#             is what keeps the two rendering toolkits from ever being linked
#             into one application; USE_GLES2=ON adds adm/cmake/egl and
#             adm/cmake/gles2 and defines HAVE_GLES2_EXT.
#
# Verified against the pinned source: USE_XLIB defaults to the value of USE_GRAPHICS
# (ON) in the root CMakeLists.txt, and OpenCASCADEConfig.cmake.in exports
# OpenCASCADE_WITH_GLES2. The config file carries no WITH_XLIB/WITH_OPENGL entry,
# so OpenCASCADE_WITH_GLES2 is the profile marker checked below. Consumers must
# define HAVE_GLES2 themselves; OpenDesigner's CMakeLists.txt does that.
case "${OCCT_RENDER_PROFILE}" in
    glx)
        use_xlib=ON; use_opengl=ON; use_gles2=OFF
        expected_toolkit=OpenGl; forbidden_toolkit=OpenGles
        ;;
    egl-gles)
        use_xlib=OFF; use_opengl=OFF; use_gles2=ON
        expected_toolkit=OpenGles; forbidden_toolkit=OpenGl
        ;;
    *)
        echo "occt-dependency: unknown OCCT_RENDER_PROFILE='${OCCT_RENDER_PROFILE}'; expected glx or egl-gles." >&2
        exit 2
        ;;
esac

config_cmake="${install_prefix}/lib/cmake/opencascade/OpenCASCADEConfig.cmake"
if [ -f "${config_cmake}" ]; then
    # A prefix built for the other rendering profile must not be reused silently:
    # this configuration file decides which rendering toolkit the application
    # links, and reusing it would swap the toolkit without any visible change.
    if grep -q -E "^set \(OpenCASCADE_WITH_GLES2[[:space:]]+${use_gles2}\)$" "${config_cmake}"; then
        echo "occt-dependency: ${install_prefix} already holds an OpenCASCADE configuration for profile '${OCCT_RENDER_PROFILE}', nothing to do."
        exit 0
    fi
    echo "occt-dependency: ${install_prefix} holds an OpenCASCADE configuration for a different rendering profile than '${OCCT_RENDER_PROFILE}'; refusing to reuse it. Keep one install prefix per profile." >&2
    exit 1
fi

mkdir -p "${build_dir}"

# The archive can come from a cache instead of the network: OCCT_ARCHIVE names
# one file (used by the container build), OCCT_ARCHIVE_DIR names a persistent
# cache directory (used by GitHub Actions, whose cache action stores it). A
# downloaded archive is written back to that directory for the next run. The
# pinned sha256 below is verified whichever way the archive arrived.
archive_source=""
if [ -n "${OCCT_ARCHIVE:-}" ] && [ -s "${OCCT_ARCHIVE}" ]; then
    archive_source="${OCCT_ARCHIVE}"
elif [ -n "${OCCT_ARCHIVE_DIR:-}" ] && [ -s "${OCCT_ARCHIVE_DIR}/occt-${OCCT_VERSION}.tar.gz" ]; then
    archive_source="${OCCT_ARCHIVE_DIR}/occt-${OCCT_VERSION}.tar.gz"
fi
if [ -n "${archive_source}" ] && [ "${archive_source}" != "${source_archive}" ]; then
    cp "${archive_source}" "${source_archive}"
fi

if [ ! -f "${source_archive}" ]; then
    echo "occt-dependency: downloading OCCT ${OCCT_VERSION} (${OCCT_TAG}, commit ${OCCT_COMMIT})"
    curl --fail --location --retry 5 --retry-all-errors --retry-delay 3 --output "${source_archive}" \
        "https://github.com/Open-Cascade-SAS/OCCT/archive/${OCCT_COMMIT}.tar.gz"
fi

echo "${OCCT_SOURCE_SHA256}  ${source_archive}" | sha256sum --check --status || {
    echo "occt-dependency: checksum mismatch for ${source_archive}; refusing to build an unverified kernel." >&2
    exit 1
}

if [ -n "${OCCT_ARCHIVE_DIR:-}" ] && [ ! -s "${OCCT_ARCHIVE_DIR}/occt-${OCCT_VERSION}.tar.gz" ]; then
    mkdir -p "${OCCT_ARCHIVE_DIR}"
    cp "${source_archive}" "${OCCT_ARCHIVE_DIR}/occt-${OCCT_VERSION}.tar.gz"
fi

if [ ! -d "${build_dir}/source" ]; then
    mkdir -p "${build_dir}/source"
    tar -xzf "${source_archive}" -C "${build_dir}/source" --strip-components=1
fi

# Module set mirrors the toolkit groups OpenDesigner links (foundation, modeling
# data, modeling algorithms, visualization, data exchange, OCAF and Draw helpers).
# BUILD_RELEASE_DISABLE_EXCEPTIONS=OFF is required: OpenDesigner catches
# Standard_Failure around reconstruction and certification calls, and an OCCT
# built without exceptions replaces those throws with aborts. The distribution
# packages OpenDesigner is built against (Fedora, Ubuntu) keep exceptions enabled.
# The three rendering flags come from OCCT_RENDER_PROFILE; everything else is
# identical between the two profiles, so the geometry kernel is the same code
# and only the visualization toolkit differs.
cmake -S "${build_dir}/source" -B "${build_dir}/binary" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${install_prefix}" \
    -DUSE_XLIB="${use_xlib}" \
    -DUSE_OPENGL="${use_opengl}" \
    -DUSE_GLES2="${use_gles2}" \
    -DBUILD_MODULE_ApplicationFramework=ON \
    -DBUILD_MODULE_DataExchange=ON \
    -DBUILD_MODULE_DeTools=ON \
    -DBUILD_MODULE_Draw=ON \
    -DBUILD_MODULE_FoundationClasses=ON \
    -DBUILD_MODULE_ModelingAlgorithms=ON \
    -DBUILD_MODULE_ModelingData=ON \
    -DBUILD_MODULE_Visualization=ON \
    -DBUILD_TESTS=OFF \
    -DBUILD_DOCS=OFF \
    -DBUILD_SAMPLES_QT=OFF \
    -DBUILD_Inspector=OFF \
    -DBUILD_ENABLE_FPE_SIGNAL_HANDLER=OFF \
    -DBUILD_RELEASE_DISABLE_EXCEPTIONS=OFF \
    -DGITHOOKS_INSTALL=OFF

cmake --build "${build_dir}/binary" -j "${OCCT_BUILD_JOBS}"
cmake --install "${build_dir}/binary"

# The rendering toolkit is the contract the application links against, so the
# profile is verified after installation rather than assumed: exactly the
# expected toolkit must be present, the other one must be absent, and the
# configuration file must export the flag consumers read.
if [ ! -e "${install_prefix}/lib/libTK${expected_toolkit}.so" ]; then
    echo "occt-dependency: profile '${OCCT_RENDER_PROFILE}' did not install libTK${expected_toolkit}.so under ${install_prefix}/lib." >&2
    exit 1
fi
if [ -e "${install_prefix}/lib/libTK${forbidden_toolkit}.so" ]; then
    echo "occt-dependency: profile '${OCCT_RENDER_PROFILE}' also produced libTK${forbidden_toolkit}.so; the two rendering toolkits must never be built into one kernel." >&2
    exit 1
fi

grep -m1 -E "^set \(OpenCASCADE_(MAJOR|MINOR|MAINTENANCE)_VERSION" \
    "${config_cmake}" || true
grep -E "^set \(OpenCASCADE_WITH_GLES2" "${config_cmake}" || true
echo "occt-dependency: installed Open CASCADE ${OCCT_VERSION} (profile ${OCCT_RENDER_PROFILE}, toolkit TK${expected_toolkit}) to ${install_prefix}"
