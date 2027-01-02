# OpenDesigner – standing rules for AI coding agents

`AGENTS.md` is the canonical, vendor-neutral instruction file for this repository. It is loaded
automatically by Mistral Vibe and by other agent CLIs. `CLAUDE.md` carries the same standing rules
for Claude Code; when a standing rule changes, update both files in the same commit so they cannot
drift.

## Project
OpenDesigner is an open-source, cross-platform direct-modeling CAD application in C++20, Qt6 and
Open CASCADE (OCCT). Use CoCreate SolidDesigner / Modeling 2008 v16.0 as the primary
behavioral and workflow reference, not v15.x. Do not copy proprietary code or assets.
OpenDesigner is licensed under GPL-3.0; check third-party library licenses for compatibility.
Repository: ProtonJeroen/OpenDesigner. Primary project reference: `docs/ROADMAP.md` on `develop`.

Target platforms are Linux, Windows and macOS; iPadOS and Android tablets are on the roadmap.
Touch mode must be an optional Settings feature available on applicable platforms while preserving
desktop controls. The roadmap includes glTF/GLB and FBX import/export alongside CAD formats.
Mark roadmap tasks complete only after verifying the source and behavior; update the roadmap and
architecture decisions when plans or architecture change.

## Version status
- `develop` carries the merged v0.5.0-v0.5.6 milestones (#70-#78), the v0.5.7 PRs #79-#88 and
  Code Quality & Architecture Audit phases A1-A4 (#89-#92). `CMakeLists.txt` declares project
  version `0.5.7`, the single authoritative application version: it is exported to the C++
  sources as the generated `ApplicationVersion.h` header, so no version literal is added at
  a call site. Do not record `develop` HEAD
  SHAs in this file: they change with every merge. Read them from `git log origin/develop` when
  a task needs them.
- Complete and merged into `develop`: v0.5.0 (#70), v0.5.1 circular Fillets (#71), v0.5.2 conical
  Fillet & Chamfer (#72), v0.5.3 Workplane and reference foundation (#74), v0.5.4 Show/Hide
  Workplanes and Move Face by Points (#75), v0.5.5 Advanced Sketch Curves (#76), v0.5.6 Interactive
  Trim, Extend and Exact Overdraw (#78), then the v0.5.7 PRs #79-#88: shared B-Rep reconstruction
  and F2.9G.5A cylindrical seam unification (#79), documentation synchronisation (#80), rotation-pivot
  CI budget (#81), legacy `.odc` compatibility for F2.9G.5A (#82), one native-document schema
  predicate (#83), the source-independence regression matrix (#84), the D2 device-pixel viewport
  fix (#85), the B5 Rotate Face reference axis (#86), P3B correspondence-reuse acceptance evidence
  (#87), the P3B.2.4 source-independent reconstruction, Boolean identity and Active Part policy
  corrective work (#88), and audit phases A1-A4 (#89-#92).
- v0.5.7 (in progress, unreleased): shared geometry-first B-Rep reconstruction foundation plus
  F2.9G.5A cylindrical seam unification, and the Code Quality & Architecture Audit. D2 and B5 are
  resolved on the validated Fedora KDE/Wayland environment; D3 (mixed-DPI multi-monitor) stays open.
  The audit's implementation programme is in progress: package B0 (reliable validation
  environment) is merged (#93), package B1 (permanent quality controls under `tools/quality/`)
  and its corrective package B1.1 (baseline alignment) are merged (#94, #95), package B2
  (command-session access contract in `CadViewport`) is delivered, accepted and merged
  (PR #96, maintainer physical acceptance 14/14 PASS on 2026-12-08, merged at `95980d2`),
  and package B3 (`finishLocal` `LocalEdit` request interface) is delivered, accepted
  by the maintainer's physical round (PR #97 head `244c74b`, 6/6 PASS on 2026-12-10
  across checks B3.01-B3.06) and merged into
  `develop` via PR #97. Package B4 (planar rim/hole readability in
  `src/CylindricalMoveGeometry.cpp`) is delivered on branch
  `refactor/v0.5.7-b4-planar-rim-hole` and open as a **draft** PR against `develop`: not
  merged, and its Fedora KDE/Wayland physical round is not completed. The v0.5.7 release gates
  remain open in `docs/ROADMAP.md`.
- v0.5.8 (in progress, unreleased): native Wayland rendering, W1-W3e on branch
  `feature/v0.5.8-native-wayland`: `QOpenGLWidget` plus the pinned OCCT egl-gles kernel
  (`TKOpenGles`) behind `-DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON`, with the GLX desktop
  path kept as the default build. Not committed or merged yet; `docs/ROADMAP.md` records
  the state and the open items.
- v0.6.0 (planned): advanced Hole Editing. Later: Sweep with 3D spline paths, Loft,
  broader Align and Assemblies, packaging. Task-specific instructions come from the prompt
  of each session.

## Architecture principles (non-negotiable)
- History-independent, geometry-first B-Rep editing. The current B-Rep (faces, edges, vertices,
  adjacency, analytic supports, material occupancy) is the geometric truth. No dependency on
  primitive origin or feature history.
- Source Independence is a permanent architectural invariant. All direct modeling operations
  must depend on the current B-Rep geometry and topology, not on how the model was created.
  Geometrically equivalent valid shapes originating from STEP import, primitives, extrusion,
  revolution, sweep, loft, Boolean operations or previous direct modeling operations must
  receive equivalent modeling behavior. Account for differences in face splitting, seams,
  orientation, parameterization and topology identifiers. Preserve and validate the existing
  source-independence regression matrix during B4 and all subsequent phases. Do not introduce
  construction-history dependencies or origin-specific geometric shortcuts.
- In-place edits preserve Part UUID, name, colour, visibility, placement and browser position.
- Build candidates on an isolated copy and validate topology, volume, material equivalence and
  numeric tolerances before committing.
- Preview is temporary and non-selectable. OK/Enter commits exactly one Undo step;
  Cancel/Escape commits none. Save writes only confirmed geometry.
- Uncertain or unsupported cases are refused specifically and atomically, without model mutation.
- Command sessions go through the `CadViewport` access contract, never `commandSession_`
  directly: `engageCommandSession` is the only writer, `activeSession(site)` diagnoses an
  absent session and returns null so the caller refuses, `findSession()` probes legal
  absence, `closeCommandSession` is the only closer, and a session handle is re-acquired
  after any call that can replace or cancel the session (package B2).
- Keep the 1e-6 reconstruction/topology tolerance ceiling. Operation-specific tolerances (1e-7
  Sketch geometry, 1e-8 coverage, 1e-12 adaptive integration precision) are recorded in `docs/ROADMAP.md`
  and `docs/SHARED_BREP_RECONSTRUCTION.md`. Never relax any tolerance or weaken assertions to make
  tests pass. No uncontrolled shape healing.
- Reuse existing modules (`FilletGeometry`, `EdgeBlendFeatures`, Move/Delete Face geometry,
  `NativeDocument`, and the shared B-Rep layer `BRepReconstruction`, `BRepTopology`,
  `BRepCertification`, `BRepMeasurement`, `BRepInvariantSupport`/`BRepInvariantExtrusion`) rather
  than introducing parallel engines or persistence formats. See
  `docs/SHARED_BREP_RECONSTRUCTION.md` for the shared architecture.

## Git rules
- Never `git clean`, `git reset --hard`, force checkout or force push.
- Never merge PRs, commit directly to `develop`/`main`, or change branch protection.
- Pushing the current feature branch and creating/updating a PR targeting `develop` is allowed
  when the session prompt asks for it.
- Small, logical commits on the feature branch.

## Private files
- Untracked or private `.odc` documents (including `fillet.odc`) must never be modified, moved or
  committed. To use one as a fixture, copy it to a temporary directory and open only the copy.
- Repository tests use synthetic fixtures built in code.

## Build and test limits
- Incremental builds, maximum `-j4`. Preserve existing build directories; no clean rebuild unless
  technically necessary.
- CTest maximum `-j2`. Run only directly relevant tests locally; no full CTest suite locally.
- Do not rerun passing tests unless relevant sources changed.
- Supported geometry kernel: Open CASCADE **7.9.3 or newer**, pinned reference
  **7.9.3** (see `docs/OCCT_KERNEL_POLICY.md`). CMake rejects older kernels with an
  actionable error, and CI installs 7.9.3 from the pinned source archive via
  `ci/occt-dependency.sh` instead of Ubuntu 24.04's 7.6.3 `libocct-*-dev` packages.
  Qt 6.4.2 and the apt compiler stay at the Ubuntu reference versions. Do not add
  `OCC_VERSION_HEX` gates for kernels below the minimum: they are out of scope and
  were removed from `src/BRepReconstruction.cpp` and the tests. Keep kernel safety
  controls that still apply to 7.9.3 (`SetSafeInputMode(true)`, the pinned-edge
  policy in the unifier, the certification gates). A newer kernel must be validated
  by the procedure in that document before the minimum is raised.
- Reproducible reference environment: `ci/Containerfile` + `ci/local-ci.sh`
  (rootless Podman, Ubuntu 24.04, Qt 6.4.2, OCCT 7.9.3). See `docs/LOCAL_CI.md`.
  Private `*.odc` files are excluded from the container by design.
- Host validation runner: `ci/validation.sh` (`diagnostics`, `native`, `gui`, `sanitizer`,
  `container`). It starts its own Xvfb on a verified-free display instead of inheriting the
  developer's `DISPLAY`: the command-panel legs assert native window placement and keyboard
  focus, which a live desktop compositor does not provide. Sanitizers use Clang because the
  Fedora GCC `-fsanitize=address` runtime does not link on this host. See `docs/LOCAL_CI.md`.
- `CMakeLists.txt` has 201 `add_test(` calls but 202 test names (the Fillet/Chamfer loop registers
  two; the source-independence matrix adds 16 scenario legs, 8 standard + 8 HiDPI; the D2 pixel-scaling
  group adds 9 always-registered legs plus the opt-in `viewport-pixel-scaling-framebuffer`; the B5
  Rotate Face reference-axis group adds 12 legs, 6 standard + 6 HiDPI; the P3B correspondence-reuse
  group adds 2 legs, `move-face-spline-correspondence-reuse` and `move-face-correspondence-scope`;
  the P3B.2.4 source-independence corrective group adds 3 legs, `move-face-revolve-tube-source-independence`,
  `move-face-planar-frame-handedness` and `move-face-stacked-cylindrical-carrier`; the B2
  command-session invariant group adds 1 leg, `command-session-invariants`; the B4 planar rim contract
  adds 1 leg, `cylindrical-planar-rim-contract`; the v0.6.0 hole recognition and resize geometry group
  adds 4 legs, `cylindrical-hole-recognition`, `cylindrical-hole-split-supports`,
  `cylindrical-hole-volume-scope` and `cylindrical-hole-resize`, with `cylindrical-planar-rim-contract`
  replacing the earlier rim leg at the same count; the v0.6.0 hole-resize Pull UI adds 1 leg,
  `cylindrical-hole-resize-pull`; the v0.6.0 Move Hole geometry group adds 1 leg,
  `cylindrical-hole-move`; the W2c.2 native Wayland lifecycle group adds 1 leg,
  `window-close-lifecycle`; the W3d keyboard-routing group adds 2 legs, `move-face-keyboard-input`
  and `profile-extrusion-keyboard-input`, registered only under
  `-DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON`).
  Locally 197 names register (measured `ctest --test-dir <build> -N` on this host with Qt 6.11.2
  and Boost.Multiprecision present): `box-shadow-observer-failures` and
  `move-face-box-shadow-observation` need `-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON` (default `OFF`)
  and `viewport-pixel-scaling-framebuffer` needs
  `-DOPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=ON` or `-DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON`. CI runs 195 because
  `command-panel-cross-screen` (Qt >= 6.11), `experimental-whole-section-lines`
  (Boost.Multiprecision headers), both `OPENDESIGNER_ENABLE_BOX_SHADOW` legs (default `OFF`) and
  the opt-in `viewport-pixel-scaling-framebuffer` leg are gated out of the pinned container image.
  The 195 figure is the locally measured registration minus the two legs the pinned image gates out;
  re-measure it with `ci/local-ci.sh test` before quoting it as an executed count.

## Permanent quality controls (package B1)

`tools/quality/` is the reproducible measurement engine and `docs/quality-baseline/` holds
the committed baseline it gates against. `docs/quality-baseline/README.md` carries the full
policy (enabled checks, exclusions, regeneration commands); these are the day-to-day commands.

```bash
# one module or file, compact output sized for the ~32K local-model context budget
python3 tools/quality/quality.py module src/BRepReconstruction
python3 tools/quality/quality.py warnings --only src/FilletGeometry.cpp
python3 tools/quality/quality.py tidy     --only src/FilletGeometry.cpp
python3 tools/quality/quality.py format   --only src/FilletGeometry.cpp

# architecture: include cycles, kernel-to-UI edges, changed tolerance/certification paths
python3 tools/quality/quality.py check --changed-from origin/develop

# full measurement against the committed baseline, and the engine's own self-tests
python3 tools/quality/quality.py check --compile-db build/compile_commands.json
python3 tools/quality/quality.py selftest

# whole-environment routes
ci/validation.sh quality      # native Fedora host
ci/local-ci.sh quality        # pinned OCCT 7.9.3 reference container
ci/local-ci.sh sanitizer      # sanitizer suite + log classification (g++ driver in the container, B1-F010)
ci/local-ci.sh cleanup        # stop only the containers this task owns
```

- The compile database comes from a configure with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON`;
  `ci/validation.sh native` and `ci/local-ci.sh test` produce one.
- Gate exit codes: `0` clean, `1` new mandatory finding, `2` measurement failure. A failed
  analyzer never reports success, and a missing tool prints an actionable error.
- Tier M (correctness) findings block new code; tier I is informational; disabled checks
  and their justification are listed in `docs/quality-baseline/README.md`.
- Baseline JSONs are regenerated with the commands in that README, never hand-edited.
  Historical findings stay in the baseline so unchanged code is not blocked.
- The measurement engine's worker pool is bounded: `--workers N` with
  `--worker-timeout` (default 600 s). A pool that fails is reported under
  `worker_failures` and the remaining files are measured serially, so a broken
  pool degrades to a slower run rather than hanging or looping. The engine
  refuses a pool unless the caller has an `if __name__ == "__main__":` guard, and
  removes its per-pool worker stderr log on every exit path; a temporary analysis
  script that calls `measure_corpus` needs that guard and an explicit timeout.
- Formatting is advisory: format the region you changed, never the whole repository.
- Sanitizer runs use `OPENDESIGNER_TEST_TIMEOUT_SCALE=5` (measured 4.55x overhead);
  normal native and CI budgets stay at their registered values.

## Reporting
Every report states: branch and SHA; exact build and test commands with PASS/FAIL counts;
tests intentionally not run; changed files; remaining manual (GUI, Fedora KDE/Wayland, HiDPI)
checks; unsupported or safely refused cases. Never claim a test passed that was not run in the
current session.

## Mandatory task timing (all development tasks)

Every development task is timed. Timings are recorded, never reconstructed.

- Record the **start** timestamp as the first action of the task, before any other
  tool call or file change. In a Mistral Vibe session, capture it with `run_typescript`
  (`new Date().toISOString()`) and keep the value in the session context so it survives
  context compaction.
- Record the **end** timestamp after implementation and validation are complete,
  immediately before writing the task's row.
- Duration is the actual wall-clock difference between the two recorded timestamps,
  in seconds. Never derive it from a subjective impression of how long the work took.
- Append exactly one row per completed task to `docs/LOCAL_AI_TASK_TIMES.csv`.
  Append only: never rewrite, reorder or delete existing rows, and never add a row
  for a task that was not timed in its own session.
- Required fields per row: task identifier, start timestamp, end timestamp,
  duration, result, build time, test time and context compactions.
- Write the literal string `not measured` for any value that was not captured.
  Never estimate, interpolate or invent a historical timing: a task whose start
  was not recorded keeps `not measured` for start, end and duration.
- Build time and test time are the measured durations of the build and test
  commands run for the task, not a sum of everything that happened to run.
- Context compactions is the number of context compactions observed during the
  task when the session reports it; otherwise `not measured`.
- Failed and blocked tasks still get a row, with `result` set accordingly.
- Timing is measurement only. It never changes build flags, test selection,
  tolerances or timeouts, and it does not replace the reporting rules above.

### Task-time CSV conventions

- `docs/LOCAL_AI_TASK_TIMES.csv` header, in this order:
  `task_id,task_title,start_utc,end_utc,duration_seconds,result,build_seconds,test_seconds,context_compactions,notes`.
- Timestamps are ISO-8601 UTC with milliseconds, for example
  `2026-11-21T22:03:37.038Z`.
- `result` is one of `pass`, `fail`, `blocked`, `not measured`.
- Quote a field only when it contains a comma, a double quote or a newline;
  escape inner double quotes by doubling them.
- One row per task, appended at the end of the file. Do not sort, deduplicate
  or add a summary row.

## Mandatory Technical Handover (all development tasks)

At the end of every development task, update `docs/LOCAL_AI_PROGRESS.md` BEFORE presenting the
final report.

The handover must contain:

- Current branch, commit and working-tree status.
- Task objective and completion status.
- Root cause and technical decisions.
- Files changed and why.
- Actual build and test commands with PASS/FAIL results.
- Remaining problems and known limitations.
- Exact next recommended development step.
- Important findings required by a fresh AI session.

Rules:

- Preserve relevant findings from previous tasks.
- Keep the document concise and avoid duplication.
- Distinguish verified results from assumptions.
- Never claim tests passed unless executed.
- Never weaken or disable tests to make them pass.
- Do not commit or push without explicit permission.
- Do not modify files outside the current worktree.
- If a task fails or is blocked, document the actual status and blocker.
- A task is not complete until the handover has been updated.

### Handover file conventions

- `docs/LOCAL_AI_PROGRESS.md` — the per-task handover described above. One snapshot per session
  family: state the snapshot date, worktree path, branch, baseline commit and whether the claims
  were verified by execution. Update it in place; do not append an unbounded log.
- `docs/LOCAL_AI_TASK_TIMES.csv` — append-only log of measured task timings, one
  row per task that was timed in its own session. See "Mandatory task timing";
  unmeasured fields stay `not measured`.
- `docs/LOCAL_AI_HANDOVER.md` — long-lived navigation and engineering handover. An index, not an
  alternative truth source.
- Checked-out source, tests and `CMakeLists.txt` are authoritative. A handover claim is only as
  good as the command that produced it; re-run the recorded reproduction commands before acting
  on any claim.

## Local offline knowledge base

An offline technical knowledge base is available on this workstation. It is a private, per-machine
resource and is not part of this repository: repository work must still run where it is absent. Treat a
missing knowledge base as normal, skip the retrieval steps and fall back to the installed headers.

Two locations, deliberately separate. Never assume they share a directory:

| Role | Contents | How it is found |
|---|---|---|
| Knowledge root (data) | pinned reference captures, `known-pitfalls.md`, generated FTS5 indexes, OpenDesigner snapshots | `LOCALAI_KNOWLEDGE_ROOT` when set and non-empty, else `~/LocalAI/knowledge` |
| LocalAI checkout (tools) | `tools/` retrieval and index scripts, `engine/kbroot.py` | the platform-local Git checkout of `ProtonJeroen/LocalAI`; never derived from the knowledge root |

The knowledge root is resolved by `engine/kbroot.py` in the LocalAI checkout, which every reader and
index builder goes through. Verified behavior of that resolver:

- Unset, empty or whitespace-only `LOCALAI_KNOWLEDGE_ROOT`: the default `~/LocalAI/knowledge` is used.
  The default is built from the user's home directory, not from `$HOME`, because Windows path expansion
  consults `USERPROFILE` and never reads `HOME`. `LOCALAI_KNOWLEDGE_ROOT` is therefore the only override
  that works on both platforms.
- Set: the value must be an absolute path. A relative value is refused with
  `KnowledgeRootError: LOCALAI_KNOWLEDGE_ROOT must be an absolute path`.
- Set but not a directory, or an index missing inside it: the reader names the path it wanted and exits
  non-zero. There is no fallback to the default root and no substitution of another root. A configured
  knowledge root that is unavailable is a blocker to report, never a condition to work around silently.
- The tools resolve `engine/` from their own file location, so a retrieval script may be invoked by
  absolute path from any working directory. The knowledge root it reads is the one the environment
  variable names, not the one next to the script.

### Shared knowledge base across platforms

One operational knowledge base, read by both platforms, written by Fedora only. The Git-tracked
`knowledge/` directory inside the LocalAI checkout stays the source of truth and is not replaced by a
symlink or junction; the shared copy is a separate directory that the tools are pointed at through
`LOCALAI_KNOWLEDGE_ROOT`.

| Platform | Role | Knowledge root |
|---|---|---|
| Fedora | writer and reader | `LOCALAI_KNOWLEDGE_ROOT` when set, else `~/LocalAI/knowledge` |
| Windows | reader only | `LOCALAI_KNOWLEDGE_ROOT`, pointing at the shared volume |

Fedora is the only supported knowledge-base writer. `ai-knowledge-update` enforces that in code:
`tools/opendesigner-snapshot.py` raises an updater error on a host without `fcntl` before it creates any
directory or writes anything, and takes `flock(LOCK_EX | LOCK_NB)` on `.updater.lock` so a concurrent run is
refused. The other index builders (`knowledge-index.py`, `occt-index.py`, `qt6-index.py`, `reference-index.py`
and `opendesigner-index.py`) have no lock and no platform guard: they would run on Windows and replace a
database without coordination, so their Fedora-only status is policy, not enforcement. Windows is a read-only
consumer.

Windows support is **unverified**: the Windows commands below have not been executed on Windows in this
project. What has been verified on Fedora is the `LOCALAI_KNOWLEDGE_ROOT` route, the read-only SQLite
URI shape including the Windows drive form (checked through `pathlib.PureWindowsPath`), the resolver's
failure modes, and the writer's `fcntl` refusal read from source. No PowerShell is installed on the
Fedora reference host, so the PowerShell blocks were not even parsed locally: treat them as reviewed
text, not tested commands. Report Windows execution as unverified in every report until it has actually
been run on Windows.

Set the root once per session. Shell-local only: repository work never persists it and never writes it
into a file.

```bash
# Set only when this machine's knowledge base lives outside ~/LocalAI/knowledge.
# The value must be the absolute path of that volume as this machine assigns it;
# never invent it and never copy another machine's path.
export LOCALAI_KNOWLEDGE_ROOT=/absolute/path/this/machine/assigns/to/the/knowledge/volume

KB_ROOT=${LOCALAI_KNOWLEDGE_ROOT:-"$HOME/LocalAI/knowledge"}
OD_KB_TOOLS="$HOME/LocalAI/tools"   # platform-local checkout, independent of KB_ROOT
[ -d "$KB_ROOT" ] || { echo "FAIL: configured knowledge root is missing: $KB_ROOT" >&2; exit 1; }
```

```powershell
# Set only when this machine's knowledge base lives outside the default root.
$env:LOCALAI_KNOWLEDGE_ROOT = 'D:\absolute\path\this\machine\assigns\to\the\knowledge\volume'

$KBRoot = if ($env:LOCALAI_KNOWLEDGE_ROOT) { $env:LOCALAI_KNOWLEDGE_ROOT } else {
    Join-Path (Join-Path $HOME 'LocalAI') 'knowledge'
}
$KBTools = Join-Path (Join-Path $HOME 'LocalAI') 'tools'
if (-not (Test-Path -LiteralPath $KBRoot -PathType Directory)) {
    throw "configured knowledge root is missing: $KBRoot"
}
```

Pinned domains and their SQLite FTS5 indexes. Index paths are relative to the knowledge root:

| Domain | Pinned version | Index | Rows |
|---|---|---|---|
| Open CASCADE | 7.9.3 | `occt/index/occt793.sqlite` | 7608 |
| Qt | 6.4.2 | `qt6/index/qt642.sqlite` | 2268 |
| C++ standard library | GCC 13.3.0 | `cpp17/index/gcc133.sqlite` | 814 |
| CMake | 3.28.3 | `cmake/index/cmake3283.sqlite` | 3190 |
| OpenDesigner source | active snapshot, resolved at runtime | `opendesigner/index/opendesigner.sqlite` | resolve at runtime |
| Recorded lessons | OCCT-001..023, CPP-001..003, QT-001..005, WORKFLOW-001..003 | `index/lessons.sqlite` | 34 |

The reference-domain row counts above are point-in-time measurements, not invariants. The OpenDesigner
index has no fixed content at all: it covers whatever commit is currently active, and that commit
changes every time the updater runs. Never hard-code an OpenDesigner snapshot commit, branch name,
file count or chunk count into these instruction files, into scripts or into a report: resolve them
at runtime with the commands in "OpenDesigner snapshot staleness check", and report the values you
measured in the current session. Measure the counts rather than trusting the table:

```bash
for entry in "index/lessons.sqlite lessons" "occt/index/occt793.sqlite knowledge" \
             "qt6/index/qt642.sqlite knowledge" "cpp17/index/gcc133.sqlite knowledge" \
             "cmake/index/cmake3283.sqlite knowledge" \
             "opendesigner/index/opendesigner.sqlite knowledge"; do
  set -- $entry
  printf '%-40s %s\n' "$1" "$(sqlite3 "file://$KB_ROOT/$1?mode=ro" "SELECT COUNT(*) FROM $2;")"
done
```

### Mandatory knowledge retrieval policy

- Consult the relevant local knowledge before introducing an unfamiliar library API or starting to
  resolve a complex technical problem.
- Verify API signatures against the indexed headers or the installed headers, never from model memory
  alone. `$OD_KB_TOOLS/occt-api.py` prints declaration windows from the pinned 7.9.3 header; for Qt
  and the standard library, read the indexed header or the installed one.
- Consult the recorded lessons before proposing a solution to a recurring problem class (lazy
  primitive builders, Boolean result types, STEP round-trips, Qt ownership and layout, headless
  QtTest validation, minimal repairs, independent validation).
- Retrieve only relevant excerpts: use `--limit`, `--context` and narrow FTS5 matches instead of
  dumping whole documents. The local-model context budget is roughly 32K tokens.
- Current checked-out source, tests and `CMakeLists.txt` are authoritative. The knowledge base is
  supporting evidence, never a substitute for reading the file being changed.
- Before relying on indexed project knowledge, inspect
  `$KB_ROOT/opendesigner/active-snapshot.json` and compare its commit with the HEAD of the worktree
  the session is actually in, using the staleness check below. State the outcome (covering, behind or
  diverged) in the report.
- Never treat a historical snapshot as authoritative for current implementation behavior.

### Verified retrieval commands

The retrieval scripts live in the LocalAI checkout and read the knowledge root from the environment, so
export the variable first and invoke the scripts by path from the checkout. Working directory is
irrelevant.

```bash
# OCCT: locate a class, header or example; --content prints the whole document
python3 "$OD_KB_TOOLS/occt-search.py" BRepFilletAPI_MakeFillet --limit 3

# OCCT: declaration windows for one class; omit methods for the full header
python3 "$OD_KB_TOOLS/occt-api.py" BRepFilletAPI_MakeFillet Add Build --context 5

# Qt 6.4.2: public headers by name or phrase; --module QtWidgets, --private, --content
python3 "$OD_KB_TOOLS/qt6-search.py" QMainWindow --limit 3 --module QtWidgets
```

```powershell
python "$KBTools\occt-search.py" BRepFilletAPI_MakeFillet --limit 3
python "$KBTools\occt-api.py" BRepFilletAPI_MakeFillet Add Build --context 5
python "$KBTools\qt6-search.py" QMainWindow --limit 3 --module QtWidgets
```

All three Fedora commands were executed on 2026-12-26 against the shared knowledge root through
`LOCALAI_KNOWLEDGE_ROOT` and returned exit 0 with relevant hits. The Windows equivalents have not been
executed. `occt-search.py` joins multiple query words and quotes the phrase for FTS5; `occt-api.py`
rejects invalid class names and prints `Not found in this header: <method>` when the method is inherited
rather than declared.

There is **no** CLI wrapper for the lessons, OpenDesigner, C++ or CMake indexes. Query them read-only
with `sqlite3` (3.54.1 on this host); the `?mode=ro` URI form prevents accidental writes.

```bash
# recorded lessons
sqlite3 "file://$KB_ROOT/index/lessons.sqlite?mode=ro" \
  "SELECT lesson_id, title FROM lessons WHERE lessons MATCH 'lazy primitive' ORDER BY bm25(lessons) LIMIT 3;"

# OpenDesigner source chunks (100 lines, 20 overlap) with path and line range
sqlite3 "file://$KB_ROOT/opendesigner/index/opendesigner.sqlite?mode=ro" \
  "SELECT path, start_line, end_line FROM knowledge WHERE knowledge MATCH 'engageCommandSession' ORDER BY bm25(knowledge) LIMIT 4;"

# C++ (GCC 13.3) and CMake 3.28.3 references
sqlite3 "file://$KB_ROOT/cpp17/index/gcc133.sqlite?mode=ro" \
  "SELECT filename, symbol, path FROM knowledge WHERE knowledge MATCH 'accumulate' ORDER BY bm25(knowledge) LIMIT 3;"
sqlite3 "file://$KB_ROOT/cmake/index/cmake3283.sqlite?mode=ro" \
  "SELECT filename, symbol, path FROM knowledge WHERE knowledge MATCH 'add_test' ORDER BY bm25(knowledge) LIMIT 3;"
```

```powershell
$KBUri = 'file:///' + ($KBRoot -replace '\\', '/')
sqlite3 "$KBUri/index/lessons.sqlite?mode=ro" `
  "SELECT lesson_id, title FROM lessons WHERE lessons MATCH 'lazy primitive' ORDER BY bm25(lessons) LIMIT 3;"
```

Each Fedora query was executed on 2026-12-26 against the shared knowledge root and returned exit 0 with
relevant rows. The OCCT lessons are also indexed into `occt/index/occt793.sqlite` under category
`lessons`, so `python3 "$OD_KB_TOOLS/occt-search.py" "Lazy primitive construction" --limit 2` reaches
them too.

#### Portable read-only SQLite URIs

- Always append `?mode=ro`. A write against such a connection is refused with
  `attempt to write a readonly database`, and a missing file fails with `unable to open database file`
  instead of creating an empty database.
- The URI must carry an empty authority: `file://` followed by an absolute path. In bash, `"file://$KB_ROOT/..."`
  is correct precisely because `$KB_ROOT` starts with `/`, so the result begins `file:///`. On Windows the
  same rule yields `file:///D:/...` with forward slashes.
- In PowerShell, convert separators before building the URI, as in the block above. Never interpolate a
  raw Windows path into a `file:` URI: backslashes and a missing leading slash before the drive letter
  make SQLite read the value as a relative path.
- `engine/kbroot.py:read_only_uri()` is the authority: it uses `Path.as_uri()`, which percent-encodes and
  produces the empty-authority form, and it asserts the `file:///` prefix. The CLI form above is equivalent
  only when the root path needs no percent-encoding; a root containing spaces or non-ASCII characters must
  go through the Python route.

### OpenDesigner snapshot staleness check

`$KB_ROOT/opendesigner/active-snapshot.json` is the only authority on what the OpenDesigner index
contains. It carries the active snapshot `commit` and the snapshot `path`; nothing else in the knowledge
base or in these instructions names the active commit. Resolve `path` relative to the configured
knowledge root: current manifests store the root-relative form, for example
`opendesigner/snapshots/<commit>`, and a legacy manifest may store an absolute path. `kbroot.resolve_ref`
re-bases a legacy path onto the current root when it lies inside it and returns it unchanged when it does
not; a reference that resolves into a different tree is a staleness finding to report, not something to
read through.

Compare the snapshot against the actual checked-out OpenDesigner worktree, never a hardcoded repository
directory:

```bash
OD_WT=$(git rev-parse --show-toplevel)      # the worktree this session is actually in
SNAP_FILE="$KB_ROOT/opendesigner/active-snapshot.json"
SNAP=$(jq -r .commit "$SNAP_FILE")
git -C "$OD_WT" log -1 --format='%h %ad %s' --date=short "$SNAP"
git -C "$OD_WT" merge-base --is-ancestor "$SNAP" HEAD && echo ancestor || echo diverged
git -C "$OD_WT" rev-list --count HEAD.."$SNAP"   # commits only in the snapshot
git -C "$OD_WT" rev-list --count "$SNAP"..HEAD   # commits missing from the index
```

Resolve the snapshot directory itself through the configured root, so a shared copy is checked where it
actually lives:

```bash
SNAP_PATH=$(jq -r .path "$SNAP_FILE")
case "$SNAP_PATH" in /*) : ;; *) SNAP_PATH="$KB_ROOT/$SNAP_PATH" ;; esac
[ -d "$SNAP_PATH" ] || echo "FAIL: snapshot directory missing: $SNAP_PATH" >&2
```

```powershell
$ODWT = (& git rev-parse --show-toplevel).Trim()
$SnapFile = Join-Path $KBRoot 'opendesigner\active-snapshot.json'
$Snap = (Get-Content -Raw -LiteralPath $SnapFile | ConvertFrom-Json)
git -C $ODWT log -1 --format='%h %ad %s' --date=short $Snap.commit
git -C $ODWT merge-base --is-ancestor $Snap.commit HEAD
if ($LASTEXITCODE -eq 0) { 'ancestor' } else { 'diverged' }
git -C $ODWT rev-list --count "HEAD..$($Snap.commit)"   # commits only in the snapshot
git -C $ODWT rev-list --count "$($Snap.commit)..HEAD"   # commits missing from the index
```

Read the outcome, do not memorise it:

- `ancestor` with `0` commits missing from the index: the snapshot is on the current history and
  up to date with HEAD. Indexed paths and line ranges are still worth re-reading against the checked-out
  file before acting.
- `ancestor` with a non-zero count of commits missing from the index: the index lags HEAD. Use it to
  locate code and to recall prior structure, then re-read the checked-out file.
- `diverged`, or commits only in the snapshot: the index was taken from a different line of work.
  Treat indexed project knowledge as evidence of what once existed, never as current behavior.

When the index itself must agree with the pointer, cross-check it read-only; the printed commit must
equal `$SNAP`:

```bash
sqlite3 "file://$KB_ROOT/opendesigner/index/opendesigner.sqlite?mode=ro" \
  "SELECT value FROM metadata WHERE key='commit';"
```

The same `metadata` table carries `snapshot` (root-relative), `chunk_lines` and `overlap`. A stale index
is reported, never repaired as a side effect of a repository task. When the two disagree, the index is
in a half-switched state and it, not the manifest, is what retrieval actually reads: state both commits
in the report and treat the disagreement as a blocker rather than choosing one silently.

### Refreshing the OpenDesigner index (external write, explicit authorization only)

`ai-knowledge-update` is the supported way to move the OpenDesigner snapshot and its FTS5 index to a
committed Git state. It is a Fedora-only writer action:

```bash
# refresh from the current committed HEAD
ai-knowledge-update

# refresh from an explicit locally available Git ref
ai-knowledge-update --ref origin/develop
```

The command resolves the ref inside the OpenDesigner checkout, exports that commit's tracked in-scope
text files into an immutable snapshot directory — an existing snapshot is reused and its recorded sha256
digests re-verified — builds the new FTS5 database in a temporary file inside `index/`, validates that
temporary file (`integrity_check`, `quick_check`, commit match, chunk count, distinct path count, no empty
chunks, FTS5 probes) and only then archives the previous database under `index/previous/`, moves the
temporary file into place and switches `active-snapshot.json`. The same validation runs again against the
installed database to produce the report, which prints the resolved commit, the indexed file and chunk
counts, the index size and `OPENDESIGNER INDEX: PASS`. `.updater.lock` with `flock(LOCK_EX | LOCK_NB)`
rejects a concurrent run.

- The ref must already resolve locally (`git rev-parse --verify` in the repository); the updater does
  not fetch, so pass a ref that exists in this clone.
- The launcher resolves the updater at `$HOME/LocalAI/tools/opendesigner-snapshot.py` regardless of
  `LOCALAI_KNOWLEDGE_ROOT`: the tools stay in the platform-local checkout while the data they write may
  sit on the shared volume.
- The updater snapshots a fixed OpenDesigner checkout (`Path.home() / "OpenDesigner-develop"` in
  `tools/opendesigner-snapshot.py`), not the worktree the calling session happens to be in. When they
  differ, report the snapshot's own provenance instead of assuming the index covers this worktree.
- This writes outside the repository, into the private knowledge base. Run it only with explicit
  user authorization, never as part of normal development work and never to make a stale index
  fresh mid-task. During a repository task the knowledge base is read-only: report the staleness
  instead.
- Re-indexing the other domains stays a separate, explicit step (`python3 "$OD_KB_TOOLS/knowledge-index.py"`
  and the domain index builders), also outside normal development work and Fedora-only.
- Never run `ai-knowledge-update` as part of validating the retrieval commands in this file. It is a
  writer action, not a reader, and it mutates the knowledge base.
- Known defect at LocalAI `e698283`, measured on 2026-12-26: `tools/opendesigner-snapshot.py` imports
  `resolve_ref` from `kbroot` and then defines its own `resolve_ref(ref)` at module level, so the import
  is shadowed. `write_active()` calls `resolve_ref(path, strict=True)` and raises
  `TypeError: resolve_ref() got an unexpected keyword argument 'strict'` after the new database has
  already replaced the active one. The run exits non-zero, `active-snapshot.json` keeps the previous
  commit, and the rollback in `activate()` does not restore the archived database because its guard
  `not INDEX_DB.exists()` is false once the replacement has landed. The result is a half-switched
  index: the database covers one commit while the manifest names another.
- Because of that defect, a non-zero exit from `ai-knowledge-update` does not mean nothing changed.
  Run the manifest/index cross-check after any updater run, report a mismatch as a blocker, and never
  hand-edit `active-snapshot.json` to repair one.

### Index builders are not retrieval

`occt-index.py`, `qt6-index.py`, `knowledge-index.py`, `reference-index.py` (cpp17 + cmake) and
`opendesigner-index.py` rebuild the databases above and replace them in place under the configured
knowledge root. Never run them as part of normal development work; rebuilding an index requires explicit
permission. For the OpenDesigner index do not call `opendesigner-index.py` directly: `ai-knowledge-update`
(implemented by `opendesigner-snapshot.py`) is the route that also exports the snapshot, validates the
new database and switches `active-snapshot.json` atomically. `knowledge-index-v01.py` and
`index/lessons-v01.sqlite` are superseded — use `knowledge-index.py` and `lessons.sqlite`. The remaining
scripts in the LocalAI `tools/` directory (sandbox, verifier, ollama, review and
`update-tiel-knowledge.sh`, which installs the agent profile into `~/.vibe-tiel/AGENTS.md`) are not
knowledge-retrieval tools; their interfaces were not reviewed here.

`knowledge-index.py` collects lesson files by recursive search under the configured knowledge root
(`ROOT.rglob("known-pitfalls.md")`, read from source). So when `LOCALAI_KNOWLEDGE_ROOT` points at a shared
copy, a lesson appended only to the tracked checkout is invisible to a re-index pointed at that copy: the
tracked file and the root's copy must agree before re-indexing.

### Continuous learning

- Record a lesson only after it has been verified by an executed build, test or probe in the current
  session. Assumptions, plausible explanations and unexecuted plans are never recorded as knowledge.
- Required content per lesson: lesson ID and title, root cause, applicable version(s), the solution
  or correct pattern, limitations including where it does not apply, and validation evidence (the
  exact command and the observed result).
- Where: append to the domain's `knowledge/<domain>/known-pitfalls.md` in the LocalAI checkout, which is
  the tracked source of truth, in the heading form the indexer requires — two to six `#`, then
  `<PREFIX>-NNN: Title`, unique ID, non-empty body. The ID prefix sets the domain (`OCCT`, `QT`, `CPP`,
  `CMAKE`, `OD`, `WORKFLOW`); the file location is convention only (measured: the CPP and two WORKFLOW
  lessons currently live in `occt/known-pitfalls.md`). `knowledge-index.py` asserts unique IDs and the
  presence of OCCT-001..023, CPP-001..003, QT-001..005 and WORKFLOW-001..003, so new lessons must extend
  the numbering, never renumber it.
- Writing that file is a knowledge-base write: Fedora only, and only with explicit permission. When
  `LOCALAI_KNOWLEDGE_ROOT` points at a shared copy, that copy must carry the same text before
  `knowledge-index.py` runs, or the lesson will not be indexed.
- Re-indexing is a separate, explicit step (`python3 "$OD_KB_TOOLS/knowledge-index.py"`), not part of
  a coding task. Until it runs, a new lesson is plain text and not searchable.
- Repository tasks do not write to the knowledge base without explicit permission. Propose the verified
  lesson text in `docs/LOCAL_AI_PROGRESS.md` for human review instead, and keep the two records distinct:
  the handover is the in-repo record, the knowledge base is the cross-session record.

### Constraints

- Fully offline. No external AI APIs, no embedding models, no vector databases: retrieval is SQLite
  FTS5 plus plain text, so it behaves identically for any local model.
- No hardcoded machine-specific paths. The knowledge root comes from `LOCALAI_KNOWLEDGE_ROOT` or the
  `~/LocalAI/knowledge` default; the LocalAI checkout is referenced as `$HOME/LocalAI` on Fedora and
  `$HOME`-relative in PowerShell. Never write another machine's absolute path into instructions, scripts
  or reports, and never hard-code a knowledge-root path into a command that could have been pointed
  elsewhere.
- A configured knowledge root that is missing or unusable is a reported blocker. Never fall back to the
  default root, to another volume, or to a second copy of the knowledge base to keep a command running.
- Fedora is the only supported knowledge-base writer; Windows is a read-only consumer and its commands
  stay marked unverified until executed on Windows.
- The knowledge base is read-only during repository tasks, and its indexes are not rebuilt as a side
  effect of development work. Refreshing the OpenDesigner index is a separate action through
  `ai-knowledge-update`, authorized explicitly by the user.
- Instruction files carry no snapshot identity. Any statement about the OpenDesigner index must cite
  the commit resolved from `active-snapshot.json` in the current session.
