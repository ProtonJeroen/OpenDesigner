# B3-Q3.4e — Reference acceptance

**B2-F003 closed on 2026-12-15.** The [approved migration and final acceptance](#approved-migration-and-final-acceptance)
passed the complete pinned quality route. Earlier sections preserve the failed
runs and their diagnostic evidence.

## Initial run

2026-12-14 UTC, Codex CLI 0.177.4, `/home/jeroen/OpenDesigner-develop`,
`refactor/v0.5.7-b3q3-header-analysis` at
`9a6d89e8c39e491291ca1dc95832f56ae44e259e`, clean start.

**Acceptance failed. B2-F003 remains open.** The pinned quality route returned
1 at the metrics gate. The [Q3.4d.4 focused gates](B3_Q3_4D4_RESULTS.md)
did not include this check. All results below come from this validation run.

## Mandatory finding

One `protected_path_removal` finding covers two `test_tolerance` rows.
The gate compares a multiset of file and hash pairs after accounting for moves.
The detector hashes the whitespace-normalized code left on the entire line
after masking comments and strings. It sees edits to other expressions on a
line containing a tolerance API. I reproduced each hash using
`boundaries.code_only` and `boundaries._tolerance_hash` on the two revisions.

| File under tests/experimental | 5367987 and baseline | 9a6d89e | Change on the protected line |
| --- | --- | --- | --- |
| SectionFaceDomain.cpp | 20, bd8fca67acda | 20, da0b46ed06a3 | The classifier takes a point. `number(x)` became `number(point.x)`. `BRep_Tool::Tolerance(face)` is unchanged. |
| SectionPrismDomainsTest.cpp | 77, ec87e8e89392 | 94, a823a7ed9cdf | `double first,last` gained value initializers. The reversed pcurve, `BRep_Tool::Tolerance(e)` and refusal assertion are unchanged. |

The old rows are absent under the identity policy. **No tolerance relaxation
was found.** This does not authorize a waiver. The two replacement rows and
two new test uses of existing edge tolerances at SectionCapCorrespondenceTest.cpp
line 93 (f9ef67da6ea5) and SectionMetamorphicTest.cpp line 119 (0ae6b9675585)
produce the informational addition group. Test-tolerance totals went from
844 to 846. Two other informational findings report test and tooling file counts
107 → 109 and 1 → 4.

All other protected file/hash multisets matched exactly, including geometric
tolerance (408), certification (88), kernel safety (9), validity (29), atomic
refusal (11) and tolerance prose (50). Tool versions matched the baseline.
Metrics reported zero measurement or worker failures and the same 13 unmeasured
files. Declaration-only headers and standalone Qt include-context limitations
remain separate from analyzer selection.

## Reference commands

The existing warm Release/Ninja build used the pinned Ubuntu 24.04.5 image
`4d711e1527b58464fd696d78e7c612b78c5568ad2c32c23721c12fcb95c0baf2`.
Clang and clang-tidy 18.1.3, CMake 3.28.3, Python 3.12.3, Qt 6.4.2,
Boost 1.83 and OCCT 7.9.3 were available. The [nullguard1 backport](B3_Q3_4D1_RESULTS.md)
reported upstream ba3447601c435bb2b24ad9e3c8d146c578f00568 and binary SHA-256
`d4a4a76ecc8d666c389a120a077f78e1490e302719b91e733a1009a201527f51`.
`clang-tidy --list-checks` returned 243 enabled checks.

```bash
export OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest
export OPENDESIGNER_CI_RUN_ID=b3-q34e
export OPENDESIGNER_CI_SANITIZER_LOGS=/tmp/b3-q34e-quality
ci/local-ci.sh quality >/tmp/b3-q34e-quality.log 2>&1
```

The existing logs variable mounts quality reports. The route staged tracked
sources, configured both quality contexts and Box Shadow ON, built with
`cmake --build /build -j 4`, passed the 60 self-tests and stopped at
`python3 tools/quality/quality.py check --compile-db /build/compile_commands.json --workers 4 --out /logs/metrics.json`.
Wall 159.462 s including configure/build. No separate build wall was captured.
The runner chains stages with `&&`. Warnings, tidy and format below ran separately
on that same build. They cannot change the exit status of the route.

The remaining host actions used unique run IDs with the same image, staged
tree and build. The following commands show the equivalent inner invocations
for `ci/local-ci.sh container-action`. Project CLI calls set
`OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt`.
The Git revision probe printed a linked-worktree lookup error inside the
container. The tracked manifest and content fingerprints supplied the selection
inputs. Git change tests ran in temporary repositories.

```bash
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --gate --out /build/b3-q34e/full-warnings.json
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --gate --out /build/b3-q34e/full-tidy.json
python3 tools/quality/quality.py format --compile-db /build/compile_commands.json --out /build/b3-q34e/full-format.json
```

## Regression and ownership evidence

| Command | Result |
| --- | --- |
| `python3 tools/quality/quality.py selftest --out /logs/selftest.json` | 60/60 in the official route |
| `python3 tools/quality/test_local_runner.py` | 8/8, 3.546 s |
| `python3 tools/quality/test_selection.py` | 28/28, 8.074 s |
| `ci/test-container-cleanup.sh opendesigner-ci-occt793-q34d:latest` | 8/8, 75.464 s on host |

**96 quality regressions passed.** The 36 additional cases used no project
manifest and set `OPENDESIGNER_TEST_LOCAL_RUNNER=/build/b3-q34e/local-ci.sh` to a
byte-identical copy of the runner excluded from staging. Combined command wall
12.048 s. A nonfatal Python ResourceWarning referenced the fixture .clang-tidy
read in tidy.py. R01 compares real selected and full header identities.
R17 confirms that substituting an unrelated unit in the fixture loses the
expected mandatory detection. Ownership checks covered success, command failure,
timeout, TERM, KILL recovery, concurrent isolation, unrelated-container survival
and no remaining self-test containers.

Additional temporary Git fixtures ran `python3 /build/b3-q34e/workflow_cases.py`
using the earlier Q3.4b harness with a fresh output directory. Six workflows,
24 CLI calls, 2.355 s. Each ran `select --changed-from <base> --out <manifest>`,
then `warnings` and `tidy` with `--selection <manifest> --gate`, then advisory
`format --selection <manifest>`. Each used its own compilation database and JSON
output. No tracked baseline was changed.

| Case | Select / warnings / tidy / format |
| --- | --- |
| Clean header only, unchanged A.cpp | 0 / 0 / 0 / 0 |
| Mandatory finding attributed to A.h by both analyzers | 0 / 1 / 1 / 0 |
| Rename and valid deletion, each with full fallback | 0 / 0 / 0 / 0 |
| Deleted header with surviving include | 2 / 2 / 2 / 0 |
| Missing command recorded in both synthetic baselines | 2 / 2 / 2 / 0 |

## Real header selection and fallback

Each scenario used one shared manifest. These are the inner commands, with
`name`, `input` and `jobs` from the scenario table. The timing wrapper
`python3 /build/b3-q34b/time_capture.py /build/b3-q34e/<name>-<mode>.time`
recorded the actual arguments, exit, monotonic command wall and maximum child
RSS for each fresh invocation, including the supplemental full stages.

```bash
q=(python3 tools/quality/quality.py)
db=(--compile-db /build/compile_commands.json --workers "$jobs")
prefix=/build/b3-q34e/$name
"${q[@]}" select --only "$input" "${db[@]}" --out "$prefix-select.json"
for mode in warnings tidy; do
  "${q[@]}" "$mode" --selection "$prefix-select.json" --gate "${db[@]}" --out "$prefix-$mode.json"
done
```

The real compilation database had 418 rows. The CMake change produced
`full-fallback` for exactly `changed build/analyzer inputs: CMakeLists.txt`.
The active list matched all 150 inventory units less the single explicitly
inactive `tests/CommandPanelCrossScreenTest.cpp`. Qt Widgets 6.4.2 is below
the required 6.11. The ordinary unscoped analyzers retain the baseline-known
missing command for that path. The selection-aware analyzers report inactivity
and analyze the supported contexts.

Two direct project controls used `python3 tools/quality/quality.py select
--compile-db /build/compile_commands.json --only <path> --out /build/b3-q34e/<name>.json`.
Changing the inactive TU returned 2 and required a supported configuration
(inactive, 0.705 s). The nonexistent `tests/experimental/NoSuchObserverHeader.h`
returned 2 before discovery (missing, 0.427 s).

### Measured selection and analyzer costs

| Name and input | Jobs | Units / contexts | Discovery s | Planner s | Select wall s | Warnings s | Tidy s | Peak child KiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| leaf, src/ProfileSweepSelection.h | 2 | 2 / 14 | 105.085 | 105.258 | 105.366 | 45.067 | 306.398 | 635548 |
| core, src/CadViewport.h | 4 | 58 / 195 | 104.480 | 104.600 | 104.683 | 277.667 | 1714.633 | 803212 |
| helper, tests/CommandPanelTestHelpers.h | 2 | 5 / 5 | 130.449 | 130.652 | 130.773 | 17.734 | 138.099 | 665008 |
| fallback, CMakeLists.txt | 4 | 149 / 362 | 98.667 | 98.772 | 98.847 | 428.308 | 2260.250 | 803520 |

All 12 commands exited 0. No selected analyzer failures, crashes or new mandatory
findings. Active and conservative header consumer lists agreed. Each analyzer's
selection integrity value matched the input manifest. There were no exclusions,
selection errors or unexpected fallback reasons. Tidy reported 0, 5, 0 and 70
new informational identities respectively. Fallback and unscoped identity sets
matched exactly for both warnings (41) and tidy (925). Expanded contexts produce
more occurrences (242 warnings and 75,080 tidy diagnostics).

Planner times include discovery. Peak memory is the largest child high-water
mark across each row's three commands. The measurements used warm build artifacts
and independent discovery per scenario. CAD tests and analyzer jobs overlapped
on a 16-logical-CPU host. The walls measure this run under contention.

## Supplemental unscoped results

| Stage | Exit | Wall s | Peak child RSS KiB | Report |
| --- | ---: | ---: | ---: | --- |
| Warnings | 0 | 171.675 | 396908 | 123 occurrences, 41 identities, zero new |
| Tidy | 0 | 1306.935 | 801208 | 25,493 occurrences, 925 signatures, 1,077 mandatory-tier occurrences and 24,416 informational. Zero new mandatory, 70 new informational identities |
| Advisory format | 0 | 11.298 | 115696 | 219 files, 218 deviating, 37,501 deviating lines, zero errors |

Both unscoped analyzer reports list only the inactive Qt missing command under
failures. Neither reports an analyzer crash. No mandatory diagnostic was found
in the eleven Section implementations/tests or BoxShadowObservation.cpp.
The production and test coverage expansion did not require a tool-version
downgrade or baseline changes. No formatting was applied.

## CAD suite

The suite used the same reference build immediately after the quality build
completed. This kept the experimental targets enabled and avoided rewriting
the database during measurement. The test command matched the runner's
Release/Xvfb invocation with the parent shell preserving the exit code.

```bash
OPENDESIGNER_CI_RUN_ID=b3-q34e-cad ci/local-ci.sh container-action bash -c \
  "xvfb-run -a -s '-screen 0 1280x1024x24 +extension GLX' ctest --test-dir /build -C Release --output-on-failure -j 2; status=\$?; echo 'ctest exit status: '\${status}; exit \${status}"
```

**189 passed, one timed out, exit 8** in 1854.44 s (host 1854.773 s).
`source-independence-revolutions` reached 60.02 s during concurrent analyzer
work. The HiDPI counterpart passed in 88.01 s under its own registered budget.
The initial log is `/tmp/b3-q34e-cad.log`. No test timeout was scaled.

| Affected or related CTest | Result | Seconds |
| --- | --- | ---: |
| experimental-whole-section-lines | PASS | 5.02 |
| box-shadow-observer-failures | PASS | 0.05 |
| experimental-box-move-shadow-validation | PASS | 8.58 |
| move-face-box-shadow-observation | PASS | 8.33 |
| experimental-box-provisional-preview | PASS | 6.29 |
| move-face-geometry | PASS | 1.05 |
| move-face-preview-reuse | PASS | 9.99 |
| face-history-persistence | PASS | 38.79 |
| surface-intersection-experiment | PASS | 18.75 |

After all analyzer containers exited, the same command with run ID
`b3-q34e-retry` and `-j 1 --rerun-failed` replacing `-j 2` ran only
`source-independence-revolutions`. **1/1 passed in 7.87 s**, host 8.183 s,
exit 0, same build, Xvfb settings and 60 s limit. Every registered test thus
has passing evidence. The first run remains a timeout. Contention is plausible,
but the retry alone does not establish cause.

## Preservation, timing and decision

Compared all nine baseline JSONs and their README byte for byte with both
`9a6d89e` and pre-Q3 `aeb847d`. Production src/, .clang-tidy and gate.py
also match those revisions. No implementation, policy, budget or configuration
changes in this task. `ci/local-ci.sh cleanup` exited 0 and
`podman ps -a --format '{{.Names}} {{.Status}}'` returned no containers.
Reports and timings remain under `/tmp/opendesigner-ci-build/b3-q34e` and
`/tmp/b3-q34e-quality`. These local artifacts are separate from this report.

The CSV test field sums captured validation command walls including the 15
selector/analyzer/format calls, additional suites, controls, workflow fixtures,
ownership, CAD and retry. Concurrent commands overlap. The mixed quality route
(159.462 s) is recorded separately above because its build and test stages were
not timed individually. CLI elapsed time uses the two UTC timestamps.

No physical Kubuntu or Fedora KDE/Wayland, mixed-DPI, opt-in HiDPI framebuffer,
Qt 6.11 cross-screen, sanitizer or hosted Actions validation was run. Xvfb
HiDPI cases are automated checks only. The optional Git revision probe and
baseline-carried metric gaps remain visible.

**Next decision for the maintainer** — review the two protected-line identity
changes under the existing tolerance policy before authorizing any correction.
Then rerun the complete reference route and schedule CAD separately from heavy
analyzer jobs. Keep B2-F003 open until full acceptance. No push, PR or Q4 work.

## Fresh-build repeat

2026-12-15 UTC, Codex CLI 0.177.4, same branch and worktree. Clean starting
HEAD `fc92301` adds seven documentation files or updates to `9a6d89e`.
The tracked implementation, test, build and policy inputs are identical.
This is a new timed run. The previous temporary build and results were absent.

**FAIL, exit 1.** With the same pinned image ID and analyzer SHA as above,
`ci/local-ci.sh quality` reproduced the mandatory removal group and the three
informational findings in 443.951 s. The new build completed at the default
four-job limit, with Box Shadow and required quality contexts ON. The route
passed 60/60 self-tests. Metrics recorded no worker or measurement failures.
The 13 baseline-carried unmeasured files remain. No standalone build-command
wall was captured. The mixed route is timed separately from the test total.

I compared the new metrics JSON against the committed inventory and reproduced
both old and new hashes from the source revisions. The [line-level explanation](#mandatory-finding)
applies unchanged. No other protected category gained or lost a file/hash pair.
The staged and working copies of all nine JSONs and their README matched
`aeb847d`, `9a6d89e` and `fc92301` byte for byte. `git diff --exit-code aeb847d
-- .clang-tidy src tools/quality/gate.py tools/quality/boundaries.py` was clean.
The pinned binary again listed 243 checks and the measured versions matched.

### Commands and controls

The commands above use the same flags in the repeat, with `b3-q34e2` in
place of `b3-q34e` for run IDs and artifact paths. The original timing wrapper
was unavailable. A temporary Python driver timed each analyzer and selector
invocation with time.monotonic and resource.getrusage(RUSAGE_CHILDREN),
saving the argument vector, exit, wall and child peak RSS in
`/build/b3-q34e2/*.time`. No project script was edited.

- `python3 tools/quality/test_local_runner.py` passed 8/8 in 3.152 s and
  `python3 tools/quality/test_selection.py` passed 28/28 in 8.708 s under the
  same fixture setup above. Including toolchain checks, command wall was
  12.448 s. Total quality regressions passed **96/96**.
- `ci/test-container-cleanup.sh opendesigner-ci-occt793-q34d:latest` passed
  **8/8** in 74.436 s.
- A temporary driver used SelectionTests and the same six Git fixture sequences
  above. All 24 CLI exit codes matched the table. Both analyzers attributed
  the mandatory fixture to A.h. A missing command listed in both fixture
  baselines still returned 2. Both direct project probes returned 2, including
  the explicit Qt Widgets 6.4.2 below 6.11 explanation. Combined workflow and
  probe wall was 2.982 s.

### Isolated reference CAD suite

The previous full run had timed out on one test. This time the full CAD command
ran after the quality route exited and before the supplemental analyzer jobs.
The same image, stage, build and registered budgets were used throughout.

```bash
OPENDESIGNER_CI_RUN_ID=b3-q34e2-cad ci/local-ci.sh container-action bash -c \
  'xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX" ctest --test-dir /build -C Release --output-on-failure -j 2; status=$?; echo "ctest exit status: $status"; exit "$status"'
```

**190/190 passed in one run**, 766.14 s (host 766.583 s), exit 0.
The previous timeout, source-independence-revolutions, passed in 20.42 s with
its original 60 s ceiling. The HiDPI case passed in 35.07 s. These results
support running the two workloads separately. They do not prove the cause
of the previous timeout.

| Experimental test | PASS, seconds |
| --- | ---: |
| experimental-whole-section-lines | 3.61 |
| box-shadow-observer-failures | 0.04 |
| experimental-box-move-shadow-validation | 5.39 |
| move-face-box-shadow-observation | 2.84 |
| experimental-box-provisional-preview | 3.51 |
| surface-intersection-experiment | 11.87 |

### Fresh analyzer results

The four scenario commands used the inputs and job counts in the initial table,
reusing one manifest per scenario. The analyzer jobs overlapped each other
after CAD finished. All 15 selector, analyzer and format commands exited 0.
The combined analyzer container wall was 2514.024 s. The database had 418 rows.

| Scope | Units / contexts | Discovery s | Planner s | Select wall s | Warnings s | Tidy s | Peak child KiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Leaf | 2 / 14 | 80.793 | 80.902 | 80.969 | 36.994 | 260.046 | 619276 |
| Core | 58 / 195 | 89.109 | 89.225 | 89.291 | 256.128 | 1451.954 | 786228 |
| Helper | 5 / 5 | 111.777 | 111.977 | 112.082 | 15.984 | 122.036 | 649208 |
| Full fallback | 149 / 362 | 89.387 | 89.493 | 89.562 | 392.129 | 2031.989 | 785828 |

The active and conservative header lists agreed. Both consumers used the
original manifest integrity value in every case. The CMake input selected
every active unit and explicitly reported the one inactive Qt unit. No
selection errors, hidden exclusions, analyzer crashes or new mandatory analyzer
findings occurred. Every tidy report confirmed 243 enabled checks. The core
gate had five new informational identities and fallback had 70.

The three stages skipped by the official route were measured separately.
Unscoped warnings and tidy passed in 125.475 and 1120.476 s. Each retained
only the known missing cross-screen command under failures. The full and
fallback identity sets were identical (41 compiler warnings and 925 tidy
signatures). The unscoped tidy gate reported 70 new informational identities.
Advisory format completed in 10.471 s, 218 of 219 files deviating, zero errors.
No diagnostic corrections or formatting were applied.

### Repeat decision

The original metrics blocker remains the only mandatory finding. Keep B2-F003
open pending review of the two protected identities and a passing full route.
No tolerance waiver, policy edit or baseline regeneration. No physical desktop,
mixed-DPI, optional framebuffer, Qt 6.11 runtime, sanitizer or hosted CI run.
The optional Git revision probe in the staged checkout still emits the known
lookup error. The actual change fixtures use working Git repositories.

`env OPENDESIGNER_CI_RUN_ID=b3-q34e2 ci/local-ci.sh cleanup` exited 0.
`podman ps -a --format '{{.Names}} {{.Status}}'` returned no containers.
The timing row uses elapsed UTC including the interval between quality and CAD
launches. Test seconds sum the 15 measured inner commands and the host walls for
additional regressions, ownership, workflow controls and CAD, without counting
the combined analyzer container again. Concurrent command walls overlap.

## Protected-line follow-up

B3-Q3.4e.1, 2026-12-15 UTC. Clean start at `cc93894` on
`refactor/v0.5.7-b3q3-header-analysis`. **One of two hashes restored.**
Metrics still exits 1. B2-F003 remains open.

In SectionFaceDomain.cpp a local const reference binds `x` to `point.x`.
The original classifier line now measures `bd8fca67acda` at line 21
(baseline line 20, previously `da0b46ed06a3`). It passes the same forward
face and `BRep_Tool::Tolerance(face)` to BRepTopAdaptor_FClass2d. The single
ExactPoint interface, reversed-face Y adjustment, exact conversion and
classification are intact.

### One row proposed for approval

The detector hashes the entire masked line. The following is the complete
difference between the protected fixture lines in 5367987 and cc93894.
SectionPrismDomainsTest.cpp remains byte-identical to cc93894.

```diff
--- 5367987/tests/experimental/SectionPrismDomainsTest.cpp
+++ cc93894/tests/experimental/SectionPrismDomainsTest.cpp
@@ -77 +94 @@
-    auto pcurve=clone(box);auto e=TopoDS::Edge(TopExp_Explorer(pcurve.top,TopAbs_EDGE).Current());double first,last;auto line=Handle(Geom2d_Line)::DownCast(BRep_Tool::CurveOnSurface(e,pcurve.top,first,last));require(!line.IsNull(),"missing pcurve fixture");Handle(Geom2d_Line) reverse=new Geom2d_Line(line->Location(),line->Direction().Reversed());b.UpdateEdge(e,reverse,pcurve.top,BRep_Tool::Tolerance(e));refuse("inconsistent-pcurve-orientation",pcurve);
+    auto pcurve=clone(box);auto e=TopoDS::Edge(TopExp_Explorer(pcurve.top,TopAbs_EDGE).Current());double first{},last{};auto line=Handle(Geom2d_Line)::DownCast(BRep_Tool::CurveOnSurface(e,pcurve.top,first,last));require(!line.IsNull(),"missing pcurve fixture");Handle(Geom2d_Line) reverse=new Geom2d_Line(line->Location(),line->Direction().Reversed());b.UpdateEdge(e,reverse,pcurve.top,BRep_Tool::Tolerance(e));refuse("inconsistent-pcurve-orientation",pcurve);
```

The two local doubles are range outputs, never read by the fixture. Their
initializers cannot affect the reversed line, top face, edge, or the fourth
argument `BRep_Tool::Tolerance(e)` to UpdateEdge. Moving the declaration to
another line would also change the protected hash. Restoring it verbatim
reintroduced both mandatory initialization warnings in a disposable copy.

**Proposed migration only, no baseline writes.** Limit approval to replacing
this one API row in `docs/quality-baseline/metrics.json` under
`detail.protected_paths.test_tolerance`, using the sanctioned generation
workflow with a one-row diff check. Keep its file, kind, layer and inventory
count. Leave all other rows, including unrelated informational additions, alone.

```diff
      "file": "tests/experimental/SectionPrismDomainsTest.cpp",
-     "hash": "ec87e8e89392",
+     "hash": "a823a7ed9cdf",
      "kind": "api",
      "layer": "test",
-     "line": 77
+     "line": 94
```

### Focused execution

```bash
export OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest
export OPENDESIGNER_CI_RUN_ID=b3-q34e1
ci/local-ci.sh stage
ci/local-ci.sh container-action cmake --build /build --target OpenDesignerSectionVerifierExperiment OpenDesignerQualityCoverage -j4
ci/local-ci.sh container-action ctest --test-dir /build -R '^experimental-whole-section-lines$' --output-on-failure -j2
ci/local-ci.sh container-action env OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt python3 tools/quality/quality.py tidy --only tests/experimental/SectionFaceDomain.cpp tests/experimental/SectionPrismDomainsTest.cpp --compile-db /build/compile_commands.json --workers 2 --gate --out /build/b3-q34e1-tidy.json
ci/local-ci.sh container-action env OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt python3 tools/quality/quality.py check --compile-db /build/compile_commands.json --workers 4 --out /build/b3-q34e1-metrics.json
```

- Incremental build passed (4.273 s). Whole-section CTest passed 1/1
  (3.65 s, host 3.893 s). Tidy passed both files with 243 checks, no mandatory
  findings or failures, 17 informational identities (19.590 s).
- Metrics failed (110.746 s) with exactly one removed row as above, three
  informational groups and no worker or measurement failures. All other
  protected categories matched by file/hash multiplicity. All nine baseline
  JSONs and their README matched cc93894 byte for byte.
- For runtime comparison, a temporary container driver used the two compilation
  commands in /build/compile_commands.json and the link command from
  `ninja -t commands OpenDesignerSectionVerifierExperiment`, substituting
  temporary sources, objects and output executable. It held current fixtures
  fixed and compared original expression/declaration forms, cc93894 and this
  change. It recorded each tolerance once at the call site and passed that
  value on. The three executions produced identical ordered hexadecimal
  floating-point traces for 792 face probes and one edge update each.
  All observed tolerances were 1e-7 in the fixtures' model length units
  (millimetres), with no scaling or conversion. The planar probe coordinates,
  classifier states, reversed pcurve origin and direction matched. Each
  inconsistent orientation was rejected at source B-Rep validation. These are
  fixture measurements, not hardcoded replacement thresholds.
- A separate temporary copy restored only the uninitialized declaration.
  `clang-tidy -quiet -config-file /work/.clang-tidy <copy> -- <database flags> -I/work/tests/experimental`
  reported cppcoreguidelines-init-variables at 94:106 and 94:112. This was
  a diagnostic control, not a gated repository change. Temporary builds and
  executions used measured inner walls for the CSV, excluding wrapper overhead.
  The control took 17.501 s. No task containers remained.
- No detector, suppressions, production source, gate or baseline changes.
  Full acceptance, unrelated suites, sanitizer, physical GUI, KDE/Wayland,
  HiDPI and Qt 6.11 validation were outside this focused task.

## Approved migration and final acceptance

B3-Q3.4e.2, 2026-12-15 UTC. Clean start at `432916a` on
`refactor/v0.5.7-b3q3-header-analysis` in `/home/jeroen/OpenDesigner-develop`.
Codex CLI 0.177.4.

### Maintainer decision and verification

The maintainer explicitly approved only the preceding one-row migration
in `docs/quality-baseline/metrics.json`. This was a task-specific exception
to the usual generation workflow. No baseline was regenerated.

| File in detail.protected_paths.test_tolerance | Before | After |
| --- | --- | --- |
| tests/experimental/SectionPrismDomainsTest.cpp | ec87e8e89392 at 77 | a823a7ed9cdf at 94 |

The measured masked code at line 94 gave the approved hash. The baseline
still contains 844 test-tolerance rows. I compared the parsed file against
the starting JSON with only that row replaced, and its raw bytes against
the original with only the hash and line tokens substituted. Both comparisons
passed. The other eight baseline JSONs and README matched the starting Git
blobs byte for byte. All ten staged copies matched the worktree.

I also evaluated the same new measurement with the unchanged protected-path
gate against both baselines. The old row produced the one expected mandatory
removal. The approved row left zero removals. All 408 geometric tolerances,
88 certification gates, 11 atomic refusals, nine kernel safety entries,
29 validity requirements and 50 tolerance prose entries matched by file,
hash and multiplicity. The two additional test API uses in the cap and
metamorphic fixtures remain visible as informational additions. No source,
detector, threshold, filter, checker configuration or exit policy changed.

### Commands and evidence

```bash
export OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest
export OPENDESIGNER_CI_RUN_ID=b3-q34e12
export OPENDESIGNER_CI_SANITIZER_LOGS=/tmp/b3-q34e12-quality
podman image inspect "$OPENDESIGNER_CI_IMAGE" --format '{{.Id}}'
ci/local-ci.sh quality >/tmp/b3-q34e12-quality.log 2>&1
cmp ci/local-ci.sh /tmp/opendesigner-ci-build/b3-q34e2/local-ci.sh
OPENDESIGNER_CI_RUN_ID=b3-q34e12-reg ci/local-ci.sh container-action \
  env OPENDESIGNER_TEST_LOCAL_RUNNER=/build/b3-q34e2/local-ci.sh \
  bash -c 'set -e; sha256sum "$(command -v clang-tidy)"; clang-tidy --list-checks|grep -c "^    "; python3 tools/quality/test_local_runner.py && python3 tools/quality/test_selection.py'
ci/test-container-cleanup.sh "$OPENDESIGNER_CI_IMAGE"
```

The same pinned image and nullguard1 analyzer SHA recorded above were verified.
The installed configuration listed 243 checks. The route used its existing
Release build with required quality contexts and Box Shadow enabled.
`cmake --build /build -j 4` refreshed the coverage attestation. The 60 route
self-tests, eight runner tests (3.165 s) and 28 selection tests (8.601 s)
passed, **96/96** overall. The fixture command including analyzer identity
checks took 12.211 s. The separate ownership suite passed **8/8** in 74.534 s.

### Scope of retained evidence

The [isolated CAD run](#isolated-reference-cad-suite) at `fc92301` passed
**190/190** on the first attempt under Xvfb with normal registered budgets.
I verified the retained log contained 190 distinct passing test numbers and
exit 0. That run covered the `9a6d89e` implementation, including the
experimental whole-section and Box Shadow tests. The only subsequent
non-documentation change through `432916a` was the local coordinate reference
in SectionFaceDomain.cpp. The [focused follow-up](#protected-line-follow-up)
built and tested that change, including the 1/1 whole-section pass, two-file
tidy and matching numerical traces. This baseline-only task did not rerun CAD.

I checked the retained header manifests and matching analyzer receipts from
the fresh-build repeat. Leaf, core and helper selected 2/14, 58/195 and 5/5
units/contexts. Full fallback selected 149/362, with one explicitly inactive
Qt unit. The workflow controls above demonstrated mandatory detection, rename
and deletion handling and unresolved coverage exit 2. These real project
measurements are historical. The permanent selection regressions ran again
during this task.

### Decision

**PASS. B2-F003 closed on 2026-12-15.** The official route completed all
stages and returned 0 in 909.378 s. This supersedes the earlier blocked
decisions. Both the shared-manifest selection checks and the unscoped route
retain the existing failure and severity policies.

| Official stage | Result |
| --- | --- |
| Metrics | Zero mandatory, three informational groups, no measurement or worker failures. The same 13 files lack metric records. |
| Compiler | Zero new findings, 123 occurrences across 41 identities |
| Clang-tidy | 243 checks, zero new mandatory findings, 70 new informational identities. The 25,493 raw occurrences include 1,077 mandatory-tier occurrences already covered by policy. |
| Advisory formatting | 219 files, 218 deviating, zero errors. No formatting applied. |

Both unscoped analyzers recorded 150 units and zero crashes. Their sole failure
entry was the known missing compile command for CommandPanelCrossScreenTest.cpp.
The pinned Qt 6.4.2 environment cannot exercise this Qt 6.11 target. Tool
versions matched the metrics baseline. Physical Kubuntu/Fedora KDE/Wayland,
mixed-DPI and optional framebuffer validation, sanitizer and hosted GitHub
execution remain outside the scope of this acceptance.

`ci/local-ci.sh cleanup` exited 0 for run IDs `b3-q34e12` and
`b3-q34e12-reg`. The final `podman ps -a --format '{{.Names}} {{.Status}}'`
inventory was empty. The timing row counts the combined quality command once
alongside the two additional validation commands. No separate build wall was
captured. The quality runner's logs directory name does not imply a sanitizer run.
