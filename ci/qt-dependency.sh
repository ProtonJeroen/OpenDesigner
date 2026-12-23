#!/usr/bin/env bash
# Shared Qt dependency definition for OpenDesigner reference environments.
#
# The pinned reference environment (ci/Containerfile, Ubuntu 24.04) and the
# hosted Quality workflow use the system Qt 6.4.2, which is below the Qt 6.11
# requirement of tests/CommandPanelCrossScreenTest.cpp. That target is
# therefore intentionally inactive there, and CMake attests the fact
# (cmake/QualityCoverage.cmake). A changed unit that is attested inactive must
# still be validated, so this script provides the one supported configuration
# the workflow can build: a Qt at or above the target's minimum.
#
# Like ci/occt-dependency.sh, the source is pinned by version and archive
# checksum, so neither a moved URL nor a re-generated archive can change the
# toolkit. The version is chosen to match the environment the cross-screen
# behaviour was physically validated on (docs/CROSS_SCREEN_HIDPI.md: Qt 6.11.2),
# not the newest release, so the CI configuration and the maintainer's
# acceptance rounds measure the same toolkit.
#
# Only qtbase is built: the cross-screen target links Qt Widgets, which lives
# in qtbase together with Core and Gui. Building the whole qt-everywhere tree
# would add modules no OpenDesigner target uses.
set -euo pipefail

: "${QT_VERSION:=6.11.2}"
: "${QT_SOURCE_SHA256:=6dcfbca271d76a6502741a2c0dc6fc98ef7dd0b7b4cfd0abcebb285a86a26f33}"
: "${QT_BUILD_JOBS:=4}"
: "${QT_SUBMODULES:=qtbase}"

if [ "$#" -lt 1 ]; then
    echo "usage: ci/qt-dependency.sh <install-prefix> [build-directory]" >&2
    exit 2
fi

install_prefix="$1"
build_dir="${2:-/tmp/qt-${QT_VERSION}-build}"
source_archive="${build_dir}/qt-everywhere-src-${QT_VERSION}.tar.xz"
series="${QT_VERSION%.*}"

if [ -f "${install_prefix}/lib/cmake/Qt6/Qt6Config.cmake" ]; then
    echo "qt-dependency: ${install_prefix} already holds a Qt6 configuration, nothing to do."
    exit 0
fi

mkdir -p "${build_dir}"

# The archive can come from a cache instead of the network: QT_ARCHIVE names
# one file (container build), QT_ARCHIVE_DIR names a persistent cache directory
# (GitHub Actions, whose cache action stores it). The pinned sha256 below is
# verified whichever way the archive arrived. The archive is ~1 GB, so a
# cold run is paid once per dependency-definition change.
archive_source=""
if [ -n "${QT_ARCHIVE:-}" ] && [ -s "${QT_ARCHIVE}" ]; then
    archive_source="${QT_ARCHIVE}"
elif [ -n "${QT_ARCHIVE_DIR:-}" ] && [ -s "${QT_ARCHIVE_DIR}/qt-everywhere-src-${QT_VERSION}.tar.xz" ]; then
    archive_source="${QT_ARCHIVE_DIR}/qt-everywhere-src-${QT_VERSION}.tar.xz"
fi
if [ -n "${archive_source}" ] && [ "${archive_source}" != "${source_archive}" ]; then
    cp "${archive_source}" "${source_archive}"
fi

if [ ! -f "${source_archive}" ]; then
    echo "qt-dependency: downloading Qt ${QT_VERSION} (qt-everywhere-src, submodule set: ${QT_SUBMODULES})"
    curl --fail --location --retry 5 --retry-all-errors --retry-delay 3 --connect-timeout 20 \
        --max-time 3600 --output "${source_archive}" \
        "https://download.qt.io/archive/qt/${series}/${QT_VERSION}/single/qt-everywhere-src-${QT_VERSION}.tar.xz"
fi

echo "${QT_SOURCE_SHA256}  ${source_archive}" | sha256sum --check --status || {
    echo "qt-dependency: checksum mismatch for ${source_archive}; refusing to build an unverified toolkit." >&2
    exit 1
}

if [ -n "${QT_ARCHIVE_DIR:-}" ] && [ ! -s "${QT_ARCHIVE_DIR}/qt-everywhere-src-${QT_VERSION}.tar.xz" ]; then
    mkdir -p "${QT_ARCHIVE_DIR}"
    cp "${source_archive}" "${QT_ARCHIVE_DIR}/qt-everywhere-src-${QT_VERSION}.tar.xz"
fi

source_dir="${build_dir}/qt-everywhere-src-${QT_VERSION}"
if [ ! -d "${source_dir}" ]; then
    echo "qt-dependency: extracting ${source_archive}"
    tar -xf "${source_archive}" -C "${build_dir}"
fi

# QT_BUILD_SUBMODULES is the top-level switch of the qt-everywhere build
# (qt-everywhere-src-${QT_VERSION}/CMakeLists.txt); everything else here only
# removes trees no OpenDesigner target consumes.
echo "qt-dependency: configuring Qt ${QT_VERSION}"
cmake -S "${source_dir}" -B "${build_dir}/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${install_prefix}" \
    -DQT_BUILD_SUBMODULES="${QT_SUBMODULES}" \
    -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_BENCHMARKS=OFF -DQT_BUILD_DOCS=OFF

echo "qt-dependency: building Qt ${QT_VERSION} (${QT_SUBMODULES})"
cmake --build "${build_dir}/build" -j "${QT_BUILD_JOBS}"
cmake --install "${build_dir}/build"

# Truthful provenance: the toolkit the leg actually resolved, not the version
# the script intended. The probe is the same find_package(Qt6 COMPONENTS
# Widgets) call the audit tree makes, so what is printed here is exactly what
# CMakeLists.txt will gate on. The Quality cross-screen leg fails if this
# version is not at or above the target's minimum.
echo "qt-dependency: installed toolkit provenance"
"${install_prefix}/bin/qmake" -version
probe_dir="${build_dir}/find-package-probe"
mkdir -p "${probe_dir}"
cat > "${probe_dir}/CMakeLists.txt" <<'PROBE'
cmake_minimum_required(VERSION 3.23)
# CXX must be enabled: Qt6Config.cmake resolves its third-party dependencies
# through find_dependency(Threads), and FindThreads refuses to run when no
# language is enabled, so a `project(... NONE)` probe reports Qt6 as NOT FOUND.
project(qt_dependency_probe LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
message(STATUS "Qt6Widgets_VERSION=${Qt6Widgets_VERSION}")
PROBE
cmake -S "${probe_dir}" -B "${probe_dir}/build" -DCMAKE_PREFIX_PATH="${install_prefix}" |
    grep -E "Qt6Widgets_VERSION"
