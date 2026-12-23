# B3-Q3.4 resumed reference-container validation

Snapshot 2026-12-14 UTC; Codex CLI 0.177.4; worktree
`/home/jeroen/OpenDesigner-develop`; branch
`refactor/v0.5.7-b3q3-header-analysis`; starting commit
`64e844477dd5bf959cdcd560f08f00159c0c8497`, initially clean.
This record supersedes the blocked reference result in that commit. All results
below were executed in this resumed session unless explicitly marked historical.

**Reference quality route: PASS (exit 0). All 87 quality regressions: 87 PASS,
0 FAIL. B3-Q3 changed-header acceptance and B2-F003 remain open:** the real corpus
still lacks 13 supported compilation contexts, and every real-corpus header probe
correctly refuses complete coverage with exit 2. Validation execution is complete;
this is not delivery acceptance. Implementation, baselines and policies are preserved.

## Reference environment and build

Escalated rootless Podman access succeeds on the Kubuntu host. The existing image
`opendesigner-ci-occt793:latest` has ID
`6505451291ad5ebd0a3a98cc2b622c452aa3d863b3ae94495250dbca06e7d76d`,
created 2026-12-06. No image rebuild, install or runtime reconfiguration occurred.
Verified inside it: Ubuntu 24.04 reference environment, GCC 13.3.0,
Clang/clang-tidy/clang-format 18.1.3, CMake 3.28.3, Ninja 1.11.1,
Python 3.12.3, Qt 6.4.2, OCCT 7.9.3 under `/opt/occt-7.9.3`,
`libTKernel.so.7.9`, zero system OCCT packages. Python clang bindings report
209 cursor kinds. The checked-in OCCT archive/commit pins remain unchanged.

The existing reference build directory was empty. It was configured and built
without cleaning any build tree; all **517/517 Ninja steps PASS**, maximum `-j4`.
The quality route's subsequent configure/build completed with no work to do.

Host commands, from the worktree (each timed with host `/usr/bin/time -f
'wall_seconds=%e peak_rss_kib=%M' -o /tmp/b3-q34-resume-<name>.time`):

| Exact command | Result | Wall seconds |
| --- | --- | ---: |
| `env OPENDESIGNER_CI_RUN_ID=b3-q34-resume ci/local-ci.sh versions` | configure and toolchain verification PASS | 1.50 |
| `env OPENDESIGNER_CI_RUN_ID=b3-q34-resume ci/local-ci.sh build` | build PASS, 517 steps | 322.23 |
| `env OPENDESIGNER_CI_RUN_ID=b3-q34-resume OPENDESIGNER_CI_SANITIZER_LOGS=/tmp/b3-q34-resume-quality ci/local-ci.sh quality` | full route PASS, exit 0 | 810.89 |
| `ci/test-container-cleanup.sh` | 8 PASS, 0 FAIL, exit 0 | 74.52 |

Logs are `/tmp/b3-q34-resume-{configure,build,quality,cleanup}.log`.
The variable named `SANITIZER_LOGS` is the runner's existing quality-report mount;
no sanitizer command was run. Host time's RSS measures the Podman client process
family, **not container memory**; no build/quality container memory peak is claimed.

## All 87 regressions and full quality results

The unchanged full quality route executes these exact commands inside `/work`,
with `OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt`:

```bash
python3 tools/quality/quality.py selftest --out /logs/selftest.json
python3 tools/quality/quality.py check --compile-db /build/compile_commands.json --workers 4 --out /logs/metrics.json
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --out /logs/warnings.json --gate
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --out /logs/tidy.json --gate
python3 tools/quality/quality.py format --compile-db /build/compile_commands.json --out /logs/formatting.json
```

All five stages completed successfully. Selftests: **60 PASS / 0 FAIL**, including
the three worker cases that previously failed with sandbox `PermissionError`.
Parallel/serial measurement equivalence, injected worker fallback and worker-log
cleanup all pass; no pool requirements or assertions were changed.

The other **8 runner + 19 selection = 27 PASS / 0 FAIL** were run in the same
reference image with this host command:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34-regressions ci/local-ci.sh container-action bash -c 'export OPENDESIGNER_TEST_LOCAL_RUNNER=/build/b3-q34-resume/local-ci.sh; python3 tools/quality/test_local_runner.py && python3 tools/quality/test_selection.py; status=$?; exit ${status}'
```

Staging deliberately excludes `ci/`. Before this run, `ci/local-ci.sh` was copied
byte-for-byte to `/tmp/opendesigner-ci-build/b3-q34-resume/local-ci.sh` and supplied
through the suite's existing override. Both copies have SHA256
`609d2c0a1e1dcb86dd78515270b861ffcaf674c6ade1f91c6960decdbf4adcc9`.
No staging rule or runner implementation was modified. Host command wall time
**7.00 s**; unittest times **3.147 s** (8) and **3.380 s** (19).
Logs: `/tmp/b3-q34-resume-regressions.log` and `.time`.

The selection suite uses real g++, clang-tidy and clang-format. It verifies
mandatory header diagnostics (exit 1), full/selected header finding equivalence,
workflow dispatch, the expansion-disabled negative control, rename/deletion,
missing contexts, inactive coverage, stale manifests, multiple contexts,
infrastructure precedence, baseline identity/digest/version semantics and advisory
formatting. Its negative control must miss the expected diagnostic; the enclosing
regression passes only when that loss is detected.

A separate clean-header probe reused `SelectionTests`' temporary fixture, changed
`src/A.h` to `#pragma once` plus `inline int f() { return 7; }`, planned it and ran
both real CLI gates with `--selection`, `--gate` and JSON outputs. Result:
`selected`, only unchanged `src/A.cpp`, zero coverage errors, warnings **0**, tidy
**0**, measured **0.314 s**. This is supplementary evidence, not an 88th permanent
regression. Temporary fixture cleanup completed.

Full-corpus reports under `/tmp/b3-q34-resume-quality/`:

| Stage | Verified result |
| --- | --- |
| Metrics | gate 0 mandatory / 0 informational; measurement failures 0; worker failures 0; 31 unmeasured files, all carried from baseline |
| Warnings | 123 occurrences / 41 identities; 0 correctness-class identities; 0 new findings; 13 known missing-context failures |
| Tidy | 24,762 occurrences / 859 signatures; Tier M 1,064 / Tier I 23,698; 0 new mandatory / 2 new informational findings; 13 known missing-context failures |
| Formatting | 217 files, 216 deviating, 37,210 deviating lines, 0 errors; advisory exit 0 |

The two new informational tidy findings are
`readability-function-cognitive-complexity` at
`tests/SelectionContextTest.cpp` and `tests/SourceIndependenceTest.cpp`.
A passing no-scope gate carries known missing-context failures. Changed-header
selection errors remain independent infrastructure failures; existing analyzer
baseline exemptions cannot certify complete dependency discovery.

## Real-corpus selection and timing

The configured database has **405 rows**, **136/149 measured units represented**,
**349 distinct measured contexts**, and **32 units with multiple contexts**.
The complete build does not generate entries for conditionally omitted targets.

Four sequential probes ran after the build and quality route, without concurrent
build/analyzer work. Filesystem caches were already warm; no cold-cache or
cold-image performance is claimed. Each probe independently repeats discovery;
there is no persistent cache. Exact command for each table input:

```bash
python3 tools/quality/quality.py select --compile-db /build/compile_commands.json --only <input> --out /build/b3-q34-resume/<scenario>.json
```

Transport: `env OPENDESIGNER_CI_RUN_ID=b3-q34-probes ci/local-ci.sh container-action
python3 /build/b3-q34-resume/probes.py`. That temporary driver invokes the four
commands in table order, records their nonzero statuses, and retains all manifests.
All select **149 units / 349 available contexts**, status `error`.

| Scenario / input | Active and conservative consumers | Discovery s | Planner total s | Command wall s | Peak RSS KiB | Exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| leaf: `src/ProfileSweepSelection.h` | 2 | 57.737 | 57.836 | 57.906 | 49,124 | 2 |
| core: `src/CadViewport.h` | 58 | 56.746 | 56.842 | 56.909 | 49,080 | 2 |
| helper: `tests/CommandPanelTestHelpers.h` | 5 | 56.915 | 57.012 | 57.077 | 49,148 | 2 |
| fallback: `CMakeLists.txt` | — | 56.764 | 56.861 | 56.925 | 49,040 | 2 |

The image has no `/usr/bin/time`; an initial probe-driver launch failed before
any select command. The corrected temporary driver uses a fresh Python timing
wrapper per command (`time.monotonic()` and
`resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss`). RSS is the child-process
high-water value, not summed concurrent container memory. Planner timing is its
existing `timings` field; no isolated reverse-traversal timing is exposed.
The planner's reported discovery interval also includes final context assembly
and fingerprinting; it is not an isolated dependency-compiler benchmark. Full
route individual analyzer timings were not measured separately.

The four manifests have exactly equal `units` and `contexts` (asserted by the
analysis driver and a separate artifact comparison). Therefore the common expanded
analyzer workload was run **once**, using the leaf manifest; separate repeated
analyzer timings for each equivalent scenario were intentionally not collected.
Host transport:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34-selected ci/local-ci.sh container-action python3 /build/b3-q34-resume/selected_analyzers.py
```

Exact commands invoked inside the container:

```bash
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34-resume/leaf.json --out /build/b3-q34-resume/selected-warnings.json --gate
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34-resume/leaf.json --out /build/b3-q34-resume/selected-tidy.json --gate
```

| Expanded analyzer | Wall seconds | Peak child RSS KiB | Exit | Findings / retained failures |
| --- | ---: | ---: | ---: | --- |
| Warnings | 215.224 | 379,612 | 2 | 242 occurrences / 41 identities; 0 new findings; 13 known failures |
| Tidy | 1,589.252 | 793,024 | 2 | 74,343 occurrences / 859 signatures; Tier M 2,328 / Tier I 72,015; 0 new mandatory / 2 informational; 13 known failures |

Both wrote complete available-context reports and retained the manifest's 26
coverage errors. **Exit 2 takes precedence over the analyzer gate's zero status**;
these are successful validations of safe refusal, not passing header-coverage
gates. No new analyzer failure was observed. All warning identities and tidy
identity/message-digest pairs, and both failure lists, equal the no-scope reports
(asserted from current artifacts). Extra occurrences reflect repeated contexts,
not extra diagnostic identities. The driver records each analyzer status rather
than short-circuiting on the first expected coverage refusal. It adds no context,
exclusion, baseline or gate exemption.

This explains the cost of conservative fallback: even the two-consumer leaf
header runs 349 available command contexts, with the selected tidy pass taking
about 26.49 minutes. That figure is the measured 1,589.252 s divided by 60, not an
estimated optimized runtime. No fan-in cap, cache, worker or timeout policy was
changed to hide the cost.

Raw manifests, logs, timing wrappers and compact summaries are under host
`/tmp/opendesigner-ci-build/b3-q34-resume/` (container `/build/b3-q34-resume/`).
These are temporary evidence, not new permanent tooling. No private document was
staged, inspected, moved or modified.

## Coverage defects and fallback reasons

Each real header probe has **26 error strings**, representing **13 missing TUs**
(two stage-specific errors per unit), and **15 fallback reasons**:

- Eleven Boost experiment TUs under `tests/experimental/`: SectionVerifier,
  SectionEvidenceConsumer, SectionVerifierTest, SectionMetamorphicTest,
  SectionCapCorrespondence, SectionCapCorrespondenceTest, SectionPrismVerifier,
  SectionPrismVerifierTest, SectionFaceDomain, SectionPrismDomains,
  SectionPrismDomainsTest (all `.cpp`). `find_path` cannot find
  `boost/multiprecision/cpp_int.hpp`, so their real target is omitted.
- `tests/CommandPanelCrossScreenTest.cpp`: target requires Qt >= 6.11; reference
  Qt is 6.4.2. Runtime assertions rely on the newer offscreen screen configuration.
- `tests/experimental/BoxShadowObservation.cpp`: its target is disabled by
  `OPENDESIGNER_ENABLE_BOX_SHADOW=OFF`.
- Thirteen `incomplete dependency discovery` reasons accompany missing entries.
  The other two reasons are `/work/src/MoveFace.cpp` and
  `/work/tests/MoveFaceTest.cpp`: unresolved literal `BoxShadowObservation.h`
  includes in inactive `#ifdef OPENDESIGNER_ENABLE_BOX_SHADOW` branches. The
  disabled target does not export its `tests/experimental` include directory.

The CMake-input scenario adds `changed build/analyzer inputs: CMakeLists.txt`,
for **16 fallback reasons**, with the same 26 errors. Active header coverage
2/58/5 does not repair global context incompleteness.

Historical Q3.3 reported 27 errors/16 reasons for a leaf probe. Its
`tests/FaceSelectionTest.h` input is absent in this checkout, not a verified orphan.
That extra invalid-input error/reason explains the difference structurally;
current valid-path probes reproduce 26/15. The old Q3.3 manifest remains unavailable,
so its exact contents are not claimed recovered. A nonexistent header currently
triggers full discovery before refusal, an avoidable cost and confusing diagnostic.

The **31 metrics unmeasured files** are a different inventory. A diagnostic driver
reused exactly `metrics.measure_corpus`'s current argument selection and
`metrics.parse_unit`/`measure_translation_unit`, printing libclang errors and record
counts without changing flags or the engine. Command:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34-diagnostics ci/local-ci.sh container-action bash -c 'python3 /build/b3-q34-resume/metric_diagnostics.py && python3 /build/b3-q34-resume/clean_probe.py; status=$?; exit ${status}'
```

Its reference TU is `src/BRepCertification.cpp`. Verified breakdown:

| Count | Observation |
| ---: | --- |
| 9 | Declaration-only headers, zero function/class definitions and no libclang errors: ChamferGeometry, DeleteFaceGeometry, FaceTransformGeometry, FilletGeometry, ModelingOperation, MoveFaceGeometry, PlanarFaceDeletion, SketchProfileExtrusion, SketchProfileRevolution (all `src/*.h`) |
| 4 | Missing Qt include paths in the current standalone metrics reference context: `src/MainWindow.h` (`QMainWindow`), `src/NativeDocument.h` (`QColor`), `src/SketchProjectionPanel.h` (`QDialog`), `tests/MainWindowTestHelpers.h` (`QAbstractButton`) |
| 18 | Eleven Boost TUs above plus SectionCapCorrespondence.h, SectionExact.h, SectionFaceDomain.h, SectionPrismDomains.h, SectionPrismVerifier.h, SectionTiming.h, SectionVerifier.h; all fail on missing `boost/multiprecision/cpp_int.hpp` |

Thus nine zero-record files are expected declarations; **22 have verified include
failures**. The current metrics engine does not promote these libclang diagnostics
to measurement failures; it retains them as unmeasured files. This is existing
B1 coverage behavior, not a newly clean parse. No current policy was changed.

## Targeted corrections proposed; not implemented

1. Supply real configured contexts for all 149 measured TUs. Add the needed Boost
   headers to a separately reviewed reference-analysis environment; configure a
   genuine Box Shadow enabled analysis build and retain both enabled/disabled
   contexts with provenance. Build generated inputs before discovery. Do not copy
   flags from neighboring TUs, fabricate DB entries, shrink the corpus or baseline
   away missing contexts. A default full build alone cannot solve this.
2. Resolve the Qt 6.11-only TU explicitly. Investigate whether a real CMake analysis
   target can compile it against Qt 6.4.2 while preserving its runtime gate. This
   compatibility is **not verified** here. Otherwise a supported supplemental Qt
   >=6.11 configuration is needed, with truthful toolchain provenance; it cannot
   be called Qt 6.4.2 reference evidence. Keep exit 2 until supported coverage exists.
3. For inactive Box Shadow lexical edges, use genuine feature-enabled search paths
   and compiler dependency evidence. Preserve conservative inactive reachability
   and refuse unresolved coverage; do not silently discard the inactive includes.
4. Preflight added/modified header existence and supported scope before the global
   scan. Deduplicate missing-context presentation by path while retaining discovery
   and assembly stage provenance. Preserve all 13 failures and infrastructure exit
   precedence. Deleted/renamed paths must keep their approved conservative behavior.
5. Address the four Qt metrics headers through supported consuming contexts with
   deterministic, deduplicated attribution; report parse diagnostics separately
   from legitimate declaration-only zero records. This is a separate metrics
   coverage correction, not permission to change metrics identities or baselines in
   this validation task. Reconcile attribution and gate effects before implementation.
   Implemented as B3-Q4 (`docs/B3_Q4_METRICS_COVERAGE.md`, 2026-12-19): per-header
   consuming contexts with reported attribution, diagnostics separated from
   declaration-only zero records, host-verified with `unmeasured_files` 9 -> 0 and
   every metric identical. That work is uncommitted and unreviewed at this record;
   the container re-measurement and baseline regeneration stay open.
6. Existing runner-test override suffices for reference validation despite `ci/`
   staging exclusion. If made a permanent integration route, supply its required
   runner file explicitly without including private files or changing the corpus.

Any future correction needs its own authorized scope and regression evidence:
complete context coverage, the same header diagnostic/negative controls, unchanged
identity/digest/version gates, and fresh timings after natural fan-in selection is
restored. No Q3.5 work has started.

## Preservation, cleanup, limits and timing

All ten tracked files under `docs/quality-baseline/` were compared byte-for-byte
with `64e8444`: zero differences. The complete tracked diff contains only the
five documentation files listed below; implementation, C++ tests, CMake, quality
engine, workflows, analyzer configuration and gate policies remain unchanged.
`git diff --check` passes. Changed files: this validation record,
`docs/REFACTORING_PLAN.md`, `docs/LOCAL_AI_HANDOVER.md`,
`docs/LOCAL_AI_PROGRESS.md`, and the append-only `docs/LOCAL_AI_TASK_TIMES.csv`.

`ci/test-container-cleanup.sh`: **8 PASS / 0 FAIL** for normal completion, command
failure, bounded timeout, SIGTERM, SIGKILL recovery, concurrent ownership, unrelated
control preservation and no owned container left running. Final task inventory:
`podman ps -a --filter name=opendesigner-ci-b3-q34 --format
'{{.Names}} {{.Status}}'` succeeds with empty output after all validation ends:
no task reference/regression/probe/diagnostic/selected container remains.
The two late process-inspection attempts returned “no such container” because the
respective analysis had already completed and `--rm` removed its container; these
are inventory observations, not analyzer failures.

Not run: CAD CTest (the requested 87 are quality regressions, not CAD application
legs), sanitizer, manual GUI, physical Fedora/Kubuntu KDE/Wayland, HiDPI or mixed-DPI
acceptance. No GUI behavior changed. Unsupported wrappers/response/module options,
unresolved includes, orphan/inactive-only headers and missing contexts retain the
approved explicit refusal semantics. No tolerance, assertion, worker limit, timeout,
gate identity or policy was weakened. No source fixes, push, PR, merge or Q3.5.

Task start was recorded as the first tool action at
`2026-12-14T11:10:44.440Z`. End and actual elapsed duration are recorded immediately
before the append-only CSV row. CLI: `codex-cli 0.177.4`. Build command **322.23 s**;
27-case regression command **7.00 s**; 60 selftest wall time was not isolated from
the **810.89 s** full quality route. Lifecycle **74.52 s** is reported separately.
No historical timing row was rewritten. No context compaction has been reported;
CSV uses `not measured` for that field.

Historical session at `3ffbdd0`: Podman was blocked creating
`/run/user/1000/libpod` in the sandbox; host regressions 84/87 with three worker
permission failures. That prior CSV row remains unchanged. This session resolves
the execution blocker through approved escalation and does not retroactively label
those historical tests as passing.

## Superseded by B3-Q4.3 (2026-12-19)

This record's open item - "the real corpus still lacks 13 supported compilation
contexts" - is closed for the header half by B3-Q4 and accepted in B3-Q4.3. Measured
in the pinned reference container, `ci/local-ci.sh quality` in the
`opendesigner-ci-occt793-q34d:latest` image (the `quality` action configures
`OPENDESIGNER_CI_BOX_SHADOW=ON OPENDESIGNER_CI_QUALITY_CONTEXTS=ON`, which
`cmake/QualityCoverage.cmake` refuses without Boost.Multiprecision headers):
self-tests **64 passed / 0 failed**, `check` gate **0 mandatory / 3 informational**,
`unmeasured_files []`, **69/69 header contexts**, 9 `declaration_only_files`, 1
`parse_diagnostic`, `quality exit status: 0`. The same code measured in the older
`opendesigner-ci-occt793:latest` image with `REQUIRE_QUALITY_CONTEXTS=OFF` still
reports 18 unmeasured `tests/experimental/Section*` files and 2 parse diagnostics,
which is the dependency-policy half of B1-F006 staying open. Full evidence, commands
and timings are in `docs/B3_Q4_METRICS_COVERAGE.md`; the numbers above were executed
in the B3-Q4.3 session and are read back from `/tmp/b3q4/quality-route.log` and
`/tmp/b3q4/quality-route-logs/metrics.json`, whereas the 87 regressions listed above
remain historical.
