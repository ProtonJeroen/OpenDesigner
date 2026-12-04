# Local CI environment

A reproducible container that matches the GitHub Actions reference environment,
so a kernel-dependent failure can be reproduced locally before it is blamed on
CI. It never touches the host Qt or Open CASCADE installation.

| Component | Reference version |
|---|---|
| Base image | `ubuntu:24.04` (same as `runs-on: ubuntu-24.04`) |
| Compiler | apt `g++` (Ubuntu 24.04) |
| CMake / Ninja | apt |
| Qt | `qt6-base-dev` → 6.4.2 |
| Open CASCADE | **7.9.3**, built from the pinned source archive by `ci/occt-dependency.sh` |
| Geometry kernel location | `/opt/occt-7.9.3` (no `libocct-*-dev` package is installed, so `find_package(OpenCASCADE)` cannot fall back to the distribution's 7.6.3) |
| Test display | `xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX"`, `QT_QPA_PLATFORM=xcb`, `LIBGL_ALWAYS_SOFTWARE=1` |

## Files

- `ci/Containerfile` — the image definition.
- `ci/occt-dependency.sh` — the single kernel definition shared by the image and
  by `.github/workflows/build.yml` (version, commit, sha256, module set,
  `BUILD_RELEASE_DISABLE_EXCEPTIONS=OFF`).
- `ci/local-ci.sh` — staging, image build, configure, build and CTest runner.

## Commands

```bash
# build the reference image (first run compiles OCCT: ~20 minutes)
ci/local-ci.sh image

# configure + build + full registered CTest suite inside the container
ci/local-ci.sh test

# both, or an interactive shell in the reference environment
ci/local-ci.sh all
ci/local-ci.sh shell
```

Overrides (all optional): `OPENDESIGNER_CI_IMAGE`, `OPENDESIGNER_CI_STAGE`,
`OPENDESIGNER_CI_BUILD`, `OPENDESIGNER_CI_CONTEXT`, `OPENDESIGNER_OCCT_ARCHIVE`,
`OPENDESIGNER_CI_JOBS` (default 4), `OPENDESIGNER_CI_CTEST_JOBS` (default 2).

## What the runner guarantees

- The repository is **copied** to `/tmp/opendesigner-ci-src` first, excluding
  `*.odc` (private documents), `build/`, `.git/`, `dist/` and `ci/`. Private
  documents never enter the container, and the container's build tree
  (`/tmp/opendesigner-ci-build`) is separate from the native `build/` directory.
- The container runs rootless (`--userns=keep-id`), with no privileged mode,
  no network credentials and no host mounts beyond the staged source and build
  trees.
- The kernel archive is verified against its pinned sha256 before compilation.
  If `/tmp/occt-7.9.3.tar.gz` (or `OPENDESIGNER_OCCT_ARCHIVE`) exists, the image
  build is offline; otherwise `ci/occt-dependency.sh` downloads it with retries.
- Nothing generated is committed: images, build trees and the archive cache live
  under `/tmp`.

## Native Fedora reference environment

The development host is validated separately, because it carries a newer Qt and
the Fedora OCCT package:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON
cmake --build build -j4
env -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE xvfb-run -s "-screen 0 1280x1024x24 +extension GLX" \
    ctest --test-dir build -C Release --output-on-failure -j2
```

The native suite registers 188 test names; CI runs 186 because
`command-panel-cross-screen` (Qt ≥ 6.11), `experimental-whole-section-lines`
(Boost.Multiprecision headers) and `move-face-box-shadow-observation`
(`OPENDESIGNER_ENABLE_BOX_SHADOW`, default `OFF`) are gated out of the CI image.

## Minimum dependency enforcement

The CMake check can be probed without building OpenDesigner: a fake OCCT
configuration that reports an unsupported version must be rejected.

```bash
mkdir -p /tmp/occt-763-config
cat > /tmp/occt-763-config/OpenCASCADEConfig.cmake <<'EOF'
set(OpenCASCADE_MAJOR_VERSION 7)
set(OpenCASCADE_MINOR_VERSION 6)
set(OpenCASCADE_MAINTENANCE_VERSION 3)
set(OpenCASCADE_INCLUDE_DIR /usr/include/opencascade)
set(OpenCASCADE_DIR /tmp/occt-763-config)
EOF
cmake -S . -B /tmp/occt-rejection-probe -DCMAKE_BUILD_TYPE=Release \
      -DOpenCASCADE_DIR=/tmp/occt-763-config
# expected: FATAL_ERROR "OpenDesigner requires Open CASCADE Technology 7.9.3 or newer.
# Detected version: 7.6.3 ..."
```

## Troubleshooting

- **`curl: (35) Recv failure` during the image build** — the container has no
  usable network. Stage a verified archive and rebuild:
  `cp /path/to/occt-7.9.3.tar.gz /tmp/opendesigner-ci-context/occt-cache/`.
- **`find_package(OpenCASCADE)` picks the wrong kernel** — pass
  `-DOpenCASCADE_DIR=<prefix>/lib/cmake/opencascade` or
  `-DCMAKE_PREFIX_PATH=<prefix>`; the CMake status line
  `Open CASCADE Technology <version> (minimum 7.9.3, reference 7.9.3) from <dir>`
  reports what was selected.
- **Tests fail only in the container** — compare the topology census lines the
  tests print (`STACKED …`, `CARRIER …`, `REVOLVE MOVE …`) against the native
  run; a kernel difference is a support question, not something to gate in code.
