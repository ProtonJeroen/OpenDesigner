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
set -euo pipefail

: "${OCCT_VERSION:=7.9.3}"
: "${OCCT_TAG:=V7_9_3}"
: "${OCCT_COMMIT:=a016080bf6738d6aeae020badee4e888ad1540a5}"
: "${OCCT_SOURCE_SHA256:=c533f2667b59921bd6bd40ce82e7b9900b0289ccc731af5fdeeba097de80ef0f}"
: "${OCCT_BUILD_JOBS:=4}"

if [ "$#" -lt 1 ]; then
    echo "usage: ci/occt-dependency.sh <install-prefix> [build-directory]" >&2
    exit 2
fi

install_prefix="$1"
build_dir="${2:-/tmp/occt-${OCCT_VERSION}-build}"
source_archive="${build_dir}/occt-${OCCT_VERSION}.tar.gz"

if [ -f "${install_prefix}/lib/cmake/opencascade/OpenCASCADEConfig.cmake" ]; then
    echo "occt-dependency: ${install_prefix} already holds an OpenCASCADE configuration, nothing to do."
    exit 0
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
cmake -S "${build_dir}/source" -B "${build_dir}/binary" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${install_prefix}" \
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

grep -m1 -E "^set \(OpenCASCADE_(MAJOR|MINOR|MAINTENANCE)_VERSION" \
    "${install_prefix}/lib/cmake/opencascade/OpenCASCADEConfig.cmake" || true
echo "occt-dependency: installed Open CASCADE ${OCCT_VERSION} to ${install_prefix}"
