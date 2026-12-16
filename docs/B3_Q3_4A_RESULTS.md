# B3-Q3.4a header coverage correction

2026-12-14 UTC; worktree `/home/jeroen/OpenDesigner-develop`; branch
`refactor/v0.5.7-b3q3-header-analysis`; baseline `abef375`. Codex CLI 0.177.4.
Task start captured as the first action: `2026-12-14T12:48:57.783Z`.
The [corrective design](B3_Q3_4A_DESIGN.md) was persisted before implementation;
its prerequisite and CLI-reporting refinements also preceded their code changes.

**The 13 missing-context findings are resolved for the reference quality
configuration: twelve real contexts supplied, one toolkit-gated TU explicitly
inactive.** All **96 quality regressions PASS / 0 FAIL** in the reference image.
Real project header-only compiler/tidy gates both pass. Genuine missing coverage
and inactive-only changes continue to return exit 2. This does not claim that
Qt 6.11 runtime tests passed on Qt 6.4.2, or that all platform configurations ran.
B3-Q3 delivery/B2-F003 implementation acceptance remains for maintainer review.

## Design and implementation

- Eleven Boost experiment TUs use their existing real target, enabled by installing
  `libboost-dev` in the reference quality layer and workflow. No invented commands.
- BoxShadowObservation.cpp uses its existing enabled target. Quality configure
  sets `OPENDESIGNER_ENABLE_BOX_SHADOW=ON`, exporting the real include paths and
  eliminating the two inactive BoxShadowObservation.h resolution uncertainties.
  Ordinary local runner routes explicitly keep OFF unless requested otherwise.
- The actual cross-screen target's Qt<6.11 CMake branch supplies the only supported
  inactive record. An absent command, disabled tests or baseline-known failure is
  never proof of intentional inactivity. The full 149-TU corpus remains visible.
- CMake's `OpenDesignerQualityCoverage` build target writes a hash-bound sidecar
  next to compile commands: DB, CMakeCache, configured descriptor, source CMakeLists,
  producer/writer and configured Qt package/version files. The planner verifies
  these inputs, conflicts, schema and the specific supported toolkit condition.
  Missing metadata grants no exception; stale/malformed evidence is an error.
- Selection schema 2 exposes `corpus_units` and `inactive_units`; CLI output also
  prints inactive paths and reasons. Discovery/fallback selects configured active
  units. Changed inactive TUs and headers without active consumers still refuse.
  Nonexistent headers fail before scanning; duplicate missing-context messages
  are collapsed without removing the underlying failure.
- Opt-in `OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON` refuses missing tests, export,
  Box Shadow or actual Boost headers before quality measurement, including stale
  cached include directories. Ordinary configurations keep optional-target behavior.

No C++ production changes, gate.py edits, metric-policy changes, baseline JSON
regeneration, threshold/worker/time-limit changes or advisory-formatting changes.
The separate four Qt metrics-header attribution failures are not repaired here.

## Reference image and build

A dependency-only image layer was built from the existing reference image:

```dockerfile
FROM opendesigner-ci-occt793:latest
RUN apt-get update && apt-get install -y --no-install-recommends libboost-dev && rm -rf /var/lib/apt/lists/*
```

Exact build: `podman build -f /tmp/b3-q34a-image/Containerfile -t
opendesigner-ci-occt793-q34a:latest /tmp/b3-q34a-image`.
Image ID `7b12644cf1c9cd74d96b252384e807ab975f160a9eb028915eec51304a1e28f2`.
Installed `libboost-dev 1.83.0.1ubuntu2` and
`libboost1.83-dev 1.83.0-2.1ubuntu3.3`. No OCCT rebuild or compiler/toolkit upgrade.
Canonical Containerfile/Quality workflow now install the same package.

Initial version verification passed in 12.24 s with:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34a OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest OPENDESIGNER_CI_BOX_SHADOW=ON ci/local-ci.sh versions
```

Verified GCC 13.3.0, Clang/tidy/format 18.1.3, CMake 3.28.3, Ninja 1.11.1,
Python 3.12.3, Qt 6.4.2, OCCT 7.9.3 under `/opt/occt-7.9.3`, zero system OCCT
packages. Final stable configuration/build commands:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34a OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action cmake -S /work -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DOPENDESIGNER_ENABLE_BOX_SHADOW=ON -DOPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON
env OPENDESIGNER_CI_RUN_ID=b3-q34a OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action cmake --build /build -j4
```

Both **PASS exit 0**; tool-reported command wall times 0.384 s and 0.437 s.
Existing objects were preserved; the final build refreshed metadata/autogen state.
All 405 compilation/link steps had completed in the preceding incremental build.

That preceding command, `env OPENDESIGNER_CI_RUN_ID=b3-q34a
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh build`,
**failed exit 127 after those 405 successful steps**, 277.34 s. The agent edited
the runner while its shell was waiting; the shell resumed at a shifted file offset
and attempted `zer_tests`. This live-wrapper-edit mistake is recorded as a failed
command, not a passing build. The runner was then frozen during all validation;
the fresh final build command passed. No source/assertion/budget weakening.

Two combined final configure/version/timing wrapper requests were rejected before
process creation because automatic approval review exceeded its deadline. No
safety finding was reported. A narrower explicit CMake `container-action` was
subsequently approved and completed, resolving that execution blocker. No pending
reference-approval blocker remains; the earlier async question is superseded by
successful reviewed commands. No approval was bypassed.

## Regression results

Final transport: `env OPENDESIGNER_CI_RUN_ID=b3-q34a-regressions
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh
container-action python3 /build/b3-q34a/regressions.py`. The temporary driver runs
all three commands sequentially, records each status and monotonic wall time, and
fails if any command fails. Inner commands and actual counts:

| Exact command in `/work` | Result | Wall s |
| --- | --- | ---: |
| `python3 tools/quality/quality.py selftest --out /build/b3-q34a/selftest.json` | 60 PASS / 0 FAIL | 0.984 |
| `python3 tools/quality/test_local_runner.py` | 8 PASS / 0 FAIL | 2.758 |
| `python3 tools/quality/test_selection.py` | 28 PASS / 0 FAIL | 7.136 |

Reference test-command total: 10.877 s. Runner testing uses the existing
`OPENDESIGNER_TEST_LOCAL_RUNNER=/build/b3-q34a/local-ci.sh` override, supplying a
byte-identical host runner because staging excludes `ci/`. No fake measurements
are substituted in the real compiler/tidy selection integration tests.

All original 19 selection cases remain, plus nine focused cases: current CMake
attestation and clean real gates/CLI disclosure; no metadata despite a known
baseline failure; stale cache/database/producer/toolkit/descriptor; active/inactive
conflicts; malformed/unknown/duplicate records; inactive TU/inactive-only header
and genuinely missing context; nonexistent-header preflight; supported configuration
activation; quality prerequisite rejection. Tests use synthetic tracked sources,
actual CMake metadata production and real g++/clang-tidy. They check clean exit 0,
new mandatory header diagnostics exit 1, missing coverage exit 2, negative controls,
full/selected fixture equivalence and unchanged baseline/digest/version precedence.

Earlier same-session host checks passed 60 selftests, 8 runner cases and 28
selection cases before the final reporting-only CLI refinement. Host commands were `python3 tools/quality/quality.py selftest --out
/tmp/b3-q34a-host-selftest.json`, `python3 tools/quality/test_local_runner.py`,
and `python3 tools/quality/test_selection.py`. Host command walls: runner 2.86 s,
selection 7.31 s; host selftest wall not measured (worker IPC was escalated). An earlier
26-case selection pass predates activation/prerequisite refinements. A preliminary
96-case reference pass preceded the CLI disclosure assertion; the table above is
the final repeated pass after that relevant source change. Counts are not combined
across runs. `py_compile`, `bash -n ci/local-ci.sh` and `git diff --check` pass.

## Real project header gates and coverage

The configured database has **417 rows, 148/149 measured units represented and
361 distinct measured contexts**. `quality-coverage.json` records only
`tests/CommandPanelCrossScreenTest.cpp` as inactive: Qt Widgets 6.4.2 <6.11.
The twelve formerly missing real commands are present; no measured path is removed.

Transport: `env OPENDESIGNER_CI_RUN_ID=b3-q34a-gates
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh
container-action python3 /build/b3-q34a/project_gates.py`, exporting
`OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt`.
Exact commands invoked:

```bash
python3 tools/quality/quality.py select --only src/ProfileSweepSelection.h --out /build/b3-q34a/leaf.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py warnings --selection /build/b3-q34a/leaf.json --gate --out /build/b3-q34a/warnings.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py tidy --selection /build/b3-q34a/leaf.json --gate --out /build/b3-q34a/tidy.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py select --only tests/experimental/BoxShadowObservation.h --out /build/b3-q34a/observer.json --compile-db /build/compile_commands.json --workers 4
```

| Stage | Exit | Wall s |
| --- | ---: | ---: |
| leaf-select | 0 | 59.041 |
| warnings | 0 | 21.767 |
| tidy | 0 | 141.371 |
| observer-select | 0 | 58.803 |

Leaf result: **selected**, two real consumers
`src/SketchProfileExtrusionTools.cpp` and `src/SketchProfileRevolutionTools.cpp`,
**14 contexts**, zero coverage errors, zero fallback reasons. Warnings: zero
diagnostics/failures. Tidy: 4,361 occurrences, 41 signatures (70 Tier M / 4,291
Tier I), all historical: **0 new mandatory / 0 new findings**, zero failures.
No changed production header was needed; explicit header-only `--only` exercises
the same approved planner as a header-only change list.

Observer header: **selected**, three active/conservative consumers
`src/MoveFace.cpp`, `tests/MoveFaceTest.cpp`,
`tests/experimental/BoxShadowObservation.cpp`; zero errors/fallbacks. This confirms
that supported enabled contexts resolve both previous include uncertainties.
These probes ran sequentially with warm filesystem caches. They preceded only the
reporting-loop refinement; selector, metadata, compiler/tidy engine and gate logic
were identical. Final regressions then verified the new CLI disclosure. No repeated
project analyzer sweep was needed for that reporting-only change.

Actual project refusal, after the final CLI change:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34a-inactive OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action env OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt python3 /build/b3-q34a/time_capture.py /build/b3-q34a/inactive.time.json python3 tools/quality/quality.py select --compile-db /build/compile_commands.json --only tests/CommandPanelCrossScreenTest.cpp --out /build/b3-q34a/inactive.json
```

**Exit 2**, 0.311 s: changed TU is inactive and requires its supported configuration;
CLI prints its path and Qt reason. Final reference cases R20/R24 independently
prove that baseline-known failures, truly absent commands and inactive-only changed
headers cannot return clean compiler/tidy success. No blanket-ignore mechanism.

## Metrics, cleanup and remaining scope

Current `quality.py check --compile-db /build/compile_commands.json --workers 4
--out /build/b3-q34a/metrics.json`: exit 0, 105.821 s,
measurement failures 0, worker failures
0, unmeasured files 13.
The exact inner command is recorded in `/build/b3-q34a/metrics.time.json`; it uses the same
owned-container transport with the corpus manifest and unchanged baseline gate.
The gate reports **0 mandatory / 0 informational findings**. Unmeasured files
fall from 31 to 13 after supplying Boost: nine declaration-only headers plus the
four previously diagnosed Qt header-reference-context gaps; all 13 are carried
from the unchanged baseline. No metric identity/baseline policy changed.

`ci/test-container-cleanup.sh opendesigner-ci-occt793-q34a:latest`: exit
0, 74.337 s; **8 PASS / 0 FAIL**; the exact summary is in
`/tmp/b3-q34a-cleanup.log`. It ran concurrently with the independent metrics pass.
Final task-container inventory: `podman ps -a --filter name=opendesigner-ci-b3-q34a --format
'{{.Names}} {{.Status}}'` exits 0 with empty output; no task container remains.

The staged linked-worktree `.git` pointer causes a pre-existing “not a git
repository” message from the optional revision probe. Staged analysis uses the
tracked-file corpus manifest; the fingerprint's revision is explicitly absent.
Observed gate statuses above are actual process statuses, not inferred from that
message. Source revision evidence comes from the host checkout. Staging that pointer
is a separate hygiene limitation; no Git history or dependency coverage is inferred
from it. Temporary artifacts are `/tmp/b3-q34a-*` and
`/tmp/opendesigner-ci-build/b3-q34a/`; regenerate manifests after source/config
changes. Timing helpers use `time.monotonic`; no container `/usr/bin/time` install.

Not run: CAD CTest, sanitizer, full no-scope warning/tidy sweep of every newly
configured experimental body, manual GUI, physical KDE/Wayland/HiDPI or mixed-DPI
acceptance, and the real Qt>=6.11 cross-screen runtime leg. Current Qt 6.4.2 cannot
validate that leg; tests of supported activation use synthetic CMake fixtures.
No all-platform or full-corpus analyzer-debt acceptance is claimed. The nine
metrics declaration-only headers and separate four Qt header-attribution gaps
remain as documented. Unknown wrappers/response/module options, unresolved includes,
orphan/inactive-only headers and genuinely missing contexts retain explicit refusals.

## Preservation, files and handover

All ten tracked baseline files compare byte-for-byte unchanged to `abef375`;
`src/`, C++ tests, gate.py, analyzer configuration, numeric tolerances and time/worker
budgets are unchanged. Historical timing CSV bytes are preserved; exactly one new
measured task row is appended at completion. No private document was touched.

Changed files and purpose:

- `CMakeLists.txt`, `cmake/QualityCoverage.cmake`, `cmake/WriteQualityCoverage.cmake`:
  actual inactive target branch, required quality context mode and bound evidence.
- `ci/Containerfile`, `ci/local-ci.sh`, `.github/workflows/quality.yml`: genuine
  Boost/Box contexts, ordinary OFF defaults and quality prerequisite opt-in.
- `tools/quality/configuration.py`, `selection.py`, `quality.py`, `test_selection.py`:
  strict evidence reader, disclosed configured scope, preflight/dedup and focused
  regressions. Compiler/tidy measurement and baseline gate implementations unchanged.
- `tools/quality/README.md`, `docs/LOCAL_CI.md`, design/results, refactoring plan,
  progress/navigation handover and task CSV: usage, evidence, status and timing.

Next step: maintainer review/acceptance of the corrective implementation and
configured-scope contract, preserving its refusal cases. Do not silently add more
inactive categories. No Q4 work, push, PR or merge. Local commit only.
Task end and actual duration are captured immediately before the CSV append;
context compactions stay `not measured` unless reported by the session.
