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
- `ci/qt-dependency.sh` — the pinned Qt toolkit definition used by the
  `quality-cross-screen` leg of `.github/workflows/quality.yml` (qt-everywhere
  archive by sha256, `QT_BUILD_SUBMODULES=qtbase`, provenance probe). The
  reference container keeps the system Qt 6.4.2; this script exists for the one
  configuration whose toolkit minimum the container cannot satisfy.
- `ci/quality-selection-scope.py` — CI-side classifier for the changed-file
  selection gate: it runs the engine unchanged and defers an attested-inactive
  unit to the job that provides its supported configuration. See
  tools/quality/README.md for the rule it enforces.
- `ci/local-ci.sh` — staging, image build, configure, build and CTest runner.

## Commands

```bash
# build the reference image (first run compiles OCCT: ~20 minutes)
ci/local-ci.sh image

# configure + build + full registered CTest suite inside the container
ci/local-ci.sh test

# package B1 quality engine inside the reference environment
ci/local-ci.sh quality

# sanitizer build + full registered suite + log classification
# (driver: g++ in the reference image, clang++ on the Fedora host - see B1-F010)
ci/local-ci.sh sanitizer

# stop only the containers this task owns (B0-F002)
ci/local-ci.sh cleanup

# both, or an interactive shell in the reference environment
ci/local-ci.sh all
ci/local-ci.sh shell
```

Overrides (all optional): `OPENDESIGNER_CI_IMAGE`, `OPENDESIGNER_CI_STAGE`,
`OPENDESIGNER_CI_BUILD`, `OPENDESIGNER_CI_CONTEXT`, `OPENDESIGNER_OCCT_ARCHIVE`,
`OPENDESIGNER_CI_JOBS` (default 4), `OPENDESIGNER_CI_CTEST_JOBS` (default 2).

## Native Wayland route (egl-gles kernel)

The reference image above is the X11/GLX kernel (`USE_XLIB=ON`, `TKOpenGl`).
The native Wayland configuration is a second, deliberately separate kernel
profile, because OCCT 7.9.3 builds `TKOpenGl` and `TKOpenGles` from the same
`OpenGl` package and an application must link exactly one of them.

```bash
# build the native Wayland image (same base layer, egl-gles kernel layer)
ci/local-ci.sh wayland-image

# build, then report the compositor, kernel and linked-toolkit evidence
ci/local-ci.sh wayland-versions

# configure + build + the viewport/picking/selection/session legs under weston
ci/local-ci.sh wayland-test

# interactive shell in that environment
ci/local-ci.sh wayland-shell
```

Overrides: `OPENDESIGNER_CI_WAYLAND_IMAGE`, `OPENDESIGNER_CI_WAYLAND_BUILD`,
`OPENDESIGNER_CI_WAYLAND_CONTAINERFILE`, `OPENDESIGNER_CI_WAYLAND_TEST_FILTER`.

- `ci/occt-dependency.sh` takes `OCCT_RENDER_PROFILE=glx|egl-gles`. `glx` is
  the default and emits byte-identical flags to before, so the reference image
  and the GitHub Actions kernel cache key are unaffected in content. `egl-gles`
  configures `USE_XLIB=OFF USE_OPENGL=OFF USE_GLES2=ON`, installs to a
  profile-suffixed prefix, refuses a prefix whose recorded
  `OpenCASCADE_WITH_GLES2` disagrees with the profile, and after installation
  requires `libTKOpenGles.so` to exist and `libTKOpenGl.so` not to.
- `ci/Containerfile.wayland` shares the base apt layer with `ci/Containerfile`
  and adds the kernel plus `weston` and `qt6-wayland`. It deliberately does not
  bake `QT_QPA_PLATFORM`: a compositor must be proven, not assumed.
- `ci/wayland-harness.sh` starts a private headless weston
  (`-B headless --renderer=pixman`) in its own `XDG_RUNTIME_DIR`, compiles a
  Qt/QOpenGLWidget probe that prints the EGL and GL identity the client actually
  receives, then runs the given command with `DISPLAY` unset and
  `QT_QPA_PLATFORM=wayland`. It refuses to run when weston, `qmake6` or the
  Qt Wayland client plugin is missing: substituting Xvfb as the application's
  display, `QT_QPA_PLATFORM=offscreen` or XWayland would stop testing native Wayland
  while still looking like a pass.
- `--seat-focus` switches the compositor to weston's `x11` backend on a private
  Xvfb (display `:90`-`:99`, a display whose lock file already exists is skipped)
  and requires a second probe to pass before the command runs: that probe opens a
  1400x1000 window holding an editable field and waits for the compositor to make
  it the focused window. Measured on 2026-12-30 in the same image: with `-B headless`
  `QGuiApplication::focusWindow()` stays null and `isActiveWindow()` stays false for
  the whole 4 s, so weston never assigns seat keyboard focus and Qt reaches
  `QWaylandInputDevice::textInput()` with no input device, which is what segfaults
  the two keyboard legs; with `-B x11` the same probe reports a non-null focus
  window sized `1400x1000`, `active_window=1` and a focused widget. The application
  still runs with `DISPLAY` unset against a weston Wayland socket, so only the
  compositor's own output device changes and XWayland stays refused. Set
  `OPENDESIGNER_CI_WAYLAND_SEAT_FOCUS=1` to select this route from
  `ci/local-ci.sh wayland-test`.
- Measured on 2026-12-28 in the image built from `ci/Containerfile.wayland`:
  weston `13.0.0` (headless/pixman), Qt `6.4.2`, EGL `1.5 libglvnd` with a
  non-null current context, display and draw surface, GL `Mesa / llvmpipe
  (LLVM 20.1.2, 256 bits) / 4.5 (Compatibility Profile) Mesa 25.2.8`,
  `QT_QPA_PLATFORM=wayland`, `DISPLAY` unset, and
  `fbo_status=0x8cd5` (`GL_FRAMEBUFFER_COMPLETE`) on the widget's default
  framebuffer object. The weston desktop is 3840x2160 so the
  `QT_SCALE_FACTOR=2` legs can be handed a 2x drawable.
- weston headless reports device pixel ratio 1.0, so the HiDPI legs in this
  environment exercise the ratio code path without a real 2x compositor surface;
  true HiDPI compositor behaviour stays a maintainer check on the Fedora
  KDE/Wayland desktop.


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
- **Task-owned containers (B0-F002).** Every container this runner starts is
  named from a run identity (`OPENDESIGNER_CI_RUN_ID`, default `pid-$$`) and its
  id is captured in a cidfile. `ci/container-ownership.sh` stops exactly that
  identity on normal exit, on `TERM`/`INT` and after a bounded timeout, then
  verifies no task-owned container is still running. Unrelated containers,
  images, host processes and live X11 lock files are never touched, which is
  why `timeout N podman run` alone was not sufficient: killing the Podman client
  leaves the container (and its Xvfb) running. `ci/test-container-cleanup.sh`
  exercises normal completion, command failure, timeout, interrupt and two
  concurrent sessions against `ubuntu:24.04` without building OpenDesigner.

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

### Host versus container toolchain (measured 2026-12-05)

| Component | Fedora host | Reference container |
| --- | --- | --- |
| CMake | 4.3.0 | 3.28.3 |
| Ninja | 1.13.2 | 1.11.1 |
| GCC | 16.2.1 | 13.3.0 |
| Qt | 6.11.2 | 6.4.2 |
| OCCT | 7.9.3, Fedora system package at `/usr/lib64` | 7.9.3 at `/opt/occt-7.9.3` |
| Compositor | KDE/Wayland on `:0` | none |

Both sides are on the pinned kernel **7.9.3**, so the geometry kernel is not a
variable in the host/CI comparison; the toolchain rows and the compositor row are.
The container is the pinned reference and the CI authority; the host is newer in
every toolchain row, so a host-only pass is not proof for CI and a CI pass is not
proof for the host desktop. The compositor row is the one that changes GUI
behaviour: see the display-session note under the runner below.

The hosted Quality workflow runs the container's toolchain row (Ubuntu 24.04,
Qt 6.4.2, OCCT 7.9.3) plus a second job, `quality-cross-screen`, that installs
Qt 6.11.2 through `ci/qt-dependency.sh`. That is the host row's Qt version, which
is the version the cross-screen behaviour was physically accepted on, so the
workflow measures the cross-screen target in the same toolkit the maintainer's
round measured. A unit the 6.4.2 configuration attests inactive is analysed there
instead of being skipped: see the configuration-scope rule in
tools/quality/README.md.

## Host validation runner

`ci/validation.sh` wraps the native, GUI and sanitizer routes so the display session
is never inherited from the developer's desktop:

```bash
ci/validation.sh diagnostics   # toolchain, kernel, display and build-tree state
ci/validation.sh native        # build/ + full CTest
ci/validation.sh gui           # targeted GUI legs (default: command-panel-positioning)
ci/validation.sh sanitizer     # build-san/ with Clang ASan + UBSan + LeakSanitizer
ci/validation.sh container     # delegates to ci/local-ci.sh test
```

Each test action starts its own `Xvfb` on a display number verified free in `:100-.199`
and exports `DISPLAY`, `QT_QPA_PLATFORM=xcb` and `LIBGL_ALWAYS_SOFTWARE=1` itself, with
the CI screen geometry `1280x1024x24 +extension GLX`. It refuses to run rather than
attach to a display another session owns.

Why this matters: `command-panel-positioning` and `command-panel-positioning-hidpi`
assert native window placement and keyboard focus. Measured on the Fedora KDE host
(`docs/CODE_QUALITY_AUDIT.md` B0 section): a dedicated Xvfb passes 28 of 28 runs under
host Qt 6.11.2 and 3 of 3 under container Qt 6.4.2, GitHub Actions passes, while running
the same binary against the live KDE/XWayland session fails 2 of 2 at
`waitForInitialAnchor` — the compositor repositions the frameless `Qt::Tool` panel and
Qt reports the window as never exposed. Plain `xvfb-run` without `-a` always takes
`:99`, so a stale server on that number silently changes what the test attaches to.

Sanitizers use Clang: `-fsanitize=address` under the host GCC 16.2.1 fails at link
time with `ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`. No host package is
installed and no system library is symlinked; the reference container is the
authoritative CI sanitizer environment and carries `clang`, `clang-tidy`,
`clang-format` and `python3-clang` in a layer added **after** the pinned-kernel
layer, so installing the analyzer toolchain never forces a 20-minute OCCT rebuild.

**Sanitizer driver per environment (B1-F010).** The driver is selectable:
`ci/local-ci.sh` uses `OPENDESIGNER_CI_SANITIZER_CC` (default `g++`) and
`.github/workflows/sanitizer.yml` configures `-DCMAKE_CXX_COMPILER=g++`, because
apt on `ubuntu-24.04` ships only clang 18.1.3 and that compiler rejects valid
code in this project (`std::optional` of a nested class with a default member
initializer; the 12-line reproducer is in `docs/CODE_QUALITY_AUDIT.md`). The
Fedora host route `ci/validation.sh sanitizer` keeps Clang, which compiles this
project cleanly, and is the authoritative sanitizer evidence so far. `sanitizer_versions()`
prints the selected driver plus the `libasan.so` and `libubsan.so` paths, because
a report signature is only comparable within one toolchain.

### Sanitizer timeout budget (B0-F004)

The instrumented legs measured **4.55x** the native duration, which pushed
`cylindrical-move-geometry`, `cylindrical-open-notch-geometry`,
`cylindrical-independent-features` and `cylindrical-move-face-boundary` past their
registered budgets. `CMakeLists.txt` therefore declares a cache variable
`OPENDESIGNER_TEST_TIMEOUT_SCALE` (default `1`, rejected unless it matches
`^[1-9][0-9]*$`) that multiplies every registered `TIMEOUT` property — 161 of
them. `ci/validation.sh` and `ci/local-ci.sh` configure the sanitizer tree with
`=5`. `ctest --timeout` does **not** override a per-test `TIMEOUT`, so the
multiplier has to be applied at configure time. No test was skipped, no assertion
weakened and no `add_test(` added: the registered test-name counts are unchanged.

### Sanitizer findings (B0-F003)

The console summary is not enough: sanitizer diagnostics from tests that still
pass only appear in `build-san/Testing/Temporary/LastTest.log`.
`python3 tools/quality/quality.py sanitize --log <that file>` classifies the
complete log into occurrences, unique stack signatures and distinct issues.
The measured B1 run and the classification of every cluster are recorded in
`docs/quality-baseline/README.md` and `docs/quality-baseline/sanitizer.json`.
No suppressions are used, and only OpenDesigner translation units are
instrumented — OCCT and Qt are uninstrumented libraries, so this route cannot
claim dependency-level sanitizer coverage.

### Regenerating the committed quality baseline (B1.1)

The committed baselines in `docs/quality-baseline/` are generated **inside the
reference container**, because that is the toolchain GitHub Actions runs (clang
18.1.3). `ci/local-ci.sh quality` stages the tree, configures and builds natively
to produce the compilation database, then runs `selftest`, `check`, `warnings
--gate`, `tidy --gate` and advisory `format` in one container, writing the four JSON
files to `/tmp/opendesigner-ci-san-logs/`. Tidy retains full-corpus scope from the
staged manifest. GitHub PR warning and tidy gates resolve changed translation
units from a shared selection manifest, including direct and transitive dependents
of changed headers. Missing compilation contexts and unresolved header coverage
are reported as infrastructure errors rather than clean selections. Rename,
delete, configuration changes and uncertain dependency graphs expand to the full
current corpus while retaining any coverage errors. Its existing gate
compares against the committed baseline: new Tier M findings exit 1 on matching
analyzers, informational or version-sensitive findings exit 0, and new analysis
failures exit 2 even alongside mandatory debt. Exact baseline-known failures stay
visible without blocking. Tidy writes its JSON before gating; a nonzero result
stops the chain and skips formatting without losing that status. Formatting
deviations remain advisory and never rewrite source files. The PR selection does
not alter this full-corpus local route.

Focused runner regressions require neither a CAD build nor Podman:

```bash
python3 tools/quality/test_local_runner.py
python3 tools/quality/quality.py selftest
```

The eight runner cases execute the actual `run_quality()` shell function with
local transport and synthetic analyzer results, retaining real tidy/format CLI
dispatch, JSON output and baseline gating. They cover mandatory/informational and
historical findings, new message digests, analyzer mismatch, new/known failures,
and advisory formatting. The container stage excludes `ci/`, so these runner
integration tests run separately on the checkout; existing engine selftests still
run inside the container. The GitHub `Quality` workflow runs all eight as the
unconditional `Local quality runner regressions` step on PRs, pushes to `develop`
and manual runs, regardless of changed-file scope (B3-Q2.5 delivery correction).
The permanent header selection suite adds 18 designed cases plus an escaping,
stale-manifest and generated-input regression. It runs in the pinned container
where clang tooling is available. `OPENDESIGNER_TEST_LOCAL_RUNNER` can point at a temporary
copy of the runner with tidy's `--gate` removed: the focused suite must fail.

The quality action does not update committed baselines. Copy generated reports
into the baseline directory only for a separately reviewed baseline migration;
a failed gate is not authorization to absorb new findings:

```bash
ci/local-ci.sh quality
cp /tmp/opendesigner-ci-san-logs/{metrics,warnings,tidy,formatting}.json docs/quality-baseline/
```

Measured inside the container: `check --workers 4` 162 s (99 s on a warm tree),
`--workers 1` 405 s, `--workers 2` 191 s with byte-identical output, `warnings
--gate` 80 s, `tidy` 622 s. Worker count changes timing only, never content.

`ci/local-ci.sh container-action` runs an arbitrary command in the same task-owned
container but does **not** mount `/logs`: an engine run that writes there fails
loudly with `PermissionError: [Errno 13] Permission denied: '/logs'`. Use
`--out /build/quality-logs/<name>.json` for ad-hoc container runs.

The Fedora host set under `docs/quality-baseline/comparison/fedora-clang-23.1.6/`
is regenerated with the same commands against `build-audit/compile_commands.json`
and is never read by a gate; it exists so a local run can be compared without
switching environments. See `docs/quality-baseline/README.md` for why the two
sets cannot be mixed.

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

### B3-Q3.4a configured header coverage

The quality image layer needs `libboost-dev` for the eleven existing experimental
TUs. The `quality` action configures the existing Box Shadow feature ON to obtain
its real contexts and search paths; other runner routes explicitly default OFF,
with `OPENDESIGNER_CI_BOX_SHADOW=ON` available for an intended feature build.
A build now generates a content-bound `quality-coverage.json` next to exported
compile commands. It explicitly records the Qt<6.11 cross-screen target as inactive;
it does not exempt other missing commands. Configure without building leaves the
sidecar absent/stale and cannot establish the platform exemption. Header-only gates
still refuse orphan/inactive-only headers, genuinely missing contexts and stale
metadata with exit 2. See [the corrective design](B3_Q3_4A_DESIGN.md).
The quality configure also opts into `OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON`
(`OPENDESIGNER_CI_QUALITY_CONTEXTS=ON` for an explicit local configure), refusing
missing prerequisites before measurement. The current execution record is
[B3_Q3_4A_RESULTS.md](B3_Q3_4A_RESULTS.md).

### LLVM18.1.3 analyzer null-guard backport (B3-Q3.4d.1)

New reference images built from ci/Containerfile install
`opendesigner-clang-tidy-18.1.3-nullguard1` first on PATH. The GitHub Quality
workflow uses the same pinned package/source/patch/binary recipe and verifies its
cache. Full banner, SHA and provenance identify the backport; the application
compiler, enabled checks, filters, baselines and exit policies are unchanged.
Existing images must be rebuilt or an explicitly validated image selected:

```bash
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest ci/local-ci.sh quality
```

This selects the locally validated image; no full quality PASS is claimed.
Q3.4d.1 restored eleven Boost analyses, exposing14 mandatory identities;
its three observer identities are resolved by Q3.4d.2 below. Use [the shared build recipe](../ci/clang-tidy-backport/README.md)
and [execution record](B3_Q3_4D1_RESULTS.md) for reproduction, exact locked binary,
build costs and platform limits. Do not silently use stock clang-tidy if artifact
verification fails. Old images are retained for controlled historical comparison.

### Observer hardening and staged-corpus validation (B3-Q3.4d.2)

[Observer results](B3_Q3_4D2_RESULTS.md) record final5/5 focused/model passes,
96 quality regressions and clean observer warning/tidy gates. The 14 experimental
identities were [resolved in Q3.4d.4](B3_Q3_4D4_RESULTS.md). The
[final pinned route](B3_Q3_4E_ACCEPTANCE.md#approved-migration-and-final-acceptance)
passed after the approved single-row metrics migration.

The stage includes tracked ci/clang-tidy-backport C++ sources so the complete
manifest remains valid. Private .odc exclusions still apply. After a targeted
model build, explicitly build OpenDesignerQualityCoverage to refresh the DB-bound
attestation; the ordinary ALL build already does so. Do not ignore stale evidence.
For task-scoped GUI tests, keep a parent shell around xvfb-run; as PID1 it can
wait indefinitely for Xvfb's readiness signal before any CTest starts:

```bash
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest \
ci/local-ci.sh container-action bash -c 'xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX" \
 ctest --test-dir /build -R "^(box-shadow-observer-failures|move-face-box-shadow-observation|move-face-preview-reuse|move-face-geometry|face-history-persistence)$" \
 --output-on-failure -j2; test_status=$?; exit "$test_status"'
```
