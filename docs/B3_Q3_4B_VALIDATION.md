# B3-Q3.4b — Final reference-container validation

2026-12-14 UTC; worktree `/home/jeroen/OpenDesigner-develop`; branch
`refactor/v0.5.7-b3q3-header-analysis`; validation HEAD
`e9d5039d8ef88fd40895c736170371d4a1ed98be`, initially clean. Codex CLI 0.177.4.
Task start was captured as the first action at `2026-12-14T14:33:30.483Z`.
All results below were executed in this session; earlier Q3.4/Q3.4a results are
historical and are not substituted for current validation.

**Acceptance BLOCKED; B2-F003 remains OPEN.** The unchanged full reference quality
route exits **2**: eleven newly configured Boost TUs crash clang-tidy 18.1.3, and
BoxShadowObservation.cpp has three new mandatory finding identities. The 96 quality
regressions and eight ownership checks pass. Header dependency selection, successful
leaf/helper gates, mandatory diagnostic detection and safe refusal checks pass;
they do not override the full-route failure. No code, checker, baseline, timeout or
mandatory policy was changed to obtain a passing result.

## Reference route, image and toolchain

Exact full route (host `/usr/bin/time` captures actual command wall/RSS):

```bash
/usr/bin/time -f 'wall_seconds=%e peak_rss_kib=%M' -o /tmp/b3-q34b-quality.time env OPENDESIGNER_CI_RUN_ID=b3-q34b OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest OPENDESIGNER_CI_SANITIZER_LOGS=/tmp/b3-q34b-quality ci/local-ci.sh quality > /tmp/b3-q34b-quality.log 2>&1
```

**FAIL exit 2, 1,004.41 s**. Existing reference build preserved, maximum `-j4`;
configure/generate and `cmake --build /build -j 4` passed, refreshing the one
metadata target without a model-source rebuild. Build time was not isolated from
the route. No CTest ran. The misleadingly named `SANITIZER_LOGS` is the existing
runner's quality-artifact mount; no sanitizer route was executed.

Image `opendesigner-ci-occt793-q34a:latest` has ID
`7b12644cf1c9cd74d96b252384e807ab975f160a9eb028915eec51304a1e28f2`. This is the
prior reference image plus the already delivered Boost dependency layer, matching
the e9d5039 quality recipe. No rebuild/install/toolchain substitution this session.
Verified inside it: Ubuntu 24.04.5, GCC 13.3.0, Clang/clang-tidy/clang-format
18.1.3, CMake 3.28.3, Python 3.12.3, Ninja 1.11.1, Qt 6.4.2, OCCT 7.9.3
(`/opt/occt-7.9.3/lib/libTKernel.so.7.9.3`), Boost 1.83
(`libboost-dev 1.83.0.1ubuntu2`, `libboost1.83-dev 1.83.0-2.1ubuntu3.3`).
The measurement's complete `tool_versions` dictionary equals the committed
metrics baseline: **zero version differences**. No version-sensitive downgrade
accounts for the reported mandatory findings.

Inner full-route commands are unchanged:

```bash
python3 tools/quality/quality.py selftest --out /logs/selftest.json
python3 tools/quality/quality.py check --compile-db /build/compile_commands.json --workers 4 --out /logs/metrics.json
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --out /logs/warnings.json --gate
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --out /logs/tidy.json --gate
python3 tools/quality/quality.py format --compile-db /build/compile_commands.json --out /logs/formatting.json
```

| Stage | Current result |
| --- | --- |
| Selftests | 60 PASS / 0 FAIL |
| Metrics/architecture | PASS, 0 mandatory / 0 informational; measurement/worker failures 0; 13 baseline-carried unmeasured files |
| Warnings | PASS, 123 occurrences / 41 identities, 0 new findings; one known missing command for the inactive Qt TU |
| Tidy | FAIL exit 2; 24,847 occurrences / 866 signatures, M 1,081 / I 23,766; 3 new mandatory / 8 informational identities; 11 new crashes plus the known inactive Qt missing command |
| Formatting | Not reached by the route because tidy failed; supplemental advisory command below PASS |

The full no-scope legacy analyzers still report their baseline-known Qt missing
command (149 attempted, 148 configured). The configured selection manifests instead
report that TU as inactive with bound evidence. Neither behavior waives the eleven
new `clang-tidy exit -11` failure strings: the baseline's old `no compile-database
entry` strings are different failures and the gate correctly blocks them.

## Blocking findings and crash reproduction

All eleven Boost experiment sources fail clang-tidy with signal 11:
SectionCapCorrespondence, SectionCapCorrespondenceTest, SectionEvidenceConsumer,
SectionFaceDomain, SectionMetamorphicTest, SectionPrismDomains,
SectionPrismDomainsTest, SectionPrismVerifier, SectionPrismVerifierTest,
SectionVerifier and SectionVerifierTest (all `.cpp` under `tests/experimental/`).
The actual sources/commands are present; this is analyzer failure, not a remaining
missing compile-context classification.

A one-TU reproduction uses the same real command/working directory and unchanged
checker configuration. It also returns **-11**, 17.902 s:

```bash
/usr/bin/clang-tidy -quiet -config-file /work/.clang-tidy /work/tests/experimental/SectionVerifier.cpp -- -DHAVE_FREETYPE -DHAVE_OPENGL_EXT -DHAVE_TK -DHAVE_XLIB -DOCC_CONVERT_SIGNALS -isystem /opt/occt-7.9.3/include/opencascade -O3 -DNDEBUG -std=gnu++20
```

Working directory `/build`. Raw stderr identifies:

```text
ASTMatcher: Processing 'modernize-use-constraints' against:
FunctionTemplateDecl boost::multiprecision::abs
/usr/include/boost/multiprecision/detail/default_ops.hpp:2313–2318
clang::tidy::modernize::UseConstraintsCheck::check(...)
```

The raw backtrace is `/tmp/opendesigner-ci-build/b3-q34b/crash-repro.stderr`;
command/timing/return code are in `crash-repro.json`. This single-TU call overlapped
other independent analysis jobs; no unloaded-machine performance claim is made.
No checker was disabled and no header filter was altered. A failed informational
checker still makes the measurement incomplete; infrastructure exit 2 takes
precedence over mandatory exit 1.

New mandatory identities in `tests/experimental/BoxShadowObservation.cpp`:

| Check | Lines | Recorded diagnostic |
| --- | --- | --- |
| `bugprone-empty-catch` | 63, 102, 134 | empty catch statements hide issues; to handle exceptions appropriately, consider re-throwing, handling, or avoiding catc |
| `bugprone-narrowing-conversions` | 32, 77 | narrowing conversion from constant 'float' to 'double' |
| `cert-err58-cpp` | 9 | initialization of 'latest' with thread_local storage duration may throw an exception that cannot be caught |

An independent completed observer-only check uses the real supported context:

```bash
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --only tests/experimental/BoxShadowObservation.cpp --workers 4 --gate --out /build/b3-q34b/observer-tidy.json
```

It returns **exit 1**, 14.618 s, with zero analyzer failures and the same three
mandatory/four informational new identities (80 total occurrences, 22 signatures).
Thus the observer gate blocks independently even if the Boost checker crash is
resolved. Its command/timing receipt is `observer-tidy.time.json`.

These are emitted findings requiring review/correction, not claims that a runtime
fault was reproduced. The formerly absent observer context exposes them under the
unchanged mandatory policy. No annotation, baseline entry or exception was added.
Reports from crashed TUs are incomplete; the visible findings are not a complete
inventory of their possible debt.

## Regression and actual workflow evidence

The full route runs the 60 selftests once. Remaining 36 run with:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34b-regressions OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action python3 /build/b3-q34b/extra_regressions.py
```

| Exact inner command | Result | Wall s |
| --- | --- | ---: |
| `python3 tools/quality/test_local_runner.py` | 8 PASS / 0 FAIL | 3.185 |
| `python3 tools/quality/test_selection.py` | 28 PASS / 0 FAIL | 7.890 |

Thus **96 PASS / 0 FAIL**, without repeating a passing suite. The runner is copied
byte-identically to `/build/b3-q34b/local-ci.sh` and supplied through the existing
`OPENDESIGNER_TEST_LOCAL_RUNNER` override because staging excludes `ci/`.
Permanent tests include header diagnostic/negative controls, full-versus-selected
fixture equivalence, stale manifests, multiple contexts, unknown scope, conditional
coverage, infrastructure precedence and the nine Q3.4a cases. The full route's
selftest wall time was not isolated; the separately timed 36 commands total
11.075 s.

Additional actual Git/CLI workflow sequences use existing SelectionTests fixtures
with real compiler/tidy execution, not substituted measurements. Transport:
`env OPENDESIGNER_CI_RUN_ID=b3-q34b-workflow
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh
container-action python3 /build/b3-q34b/workflow_cases.py`.
For each: commit the source change in a temporary Git repository, run `select
--changed-from <base> --out <manifest>`, then `warnings|tidy --selection <manifest>
--gate --out <report>`, then advisory `format --selection <manifest> --out <report>`.
All use the fixture's real `--compile-db`; baseline modifications are only in the
throwaway fixtures. No project baseline is modified.

| Workflow case | Result | Select / warnings / tidy / format exits |
| --- | --- | --- |
| header-clean | PASS | 0 / 0 / 0 / 0 |
| header-mandatory | PASS | 0 / 1 / 1 / 0 |
| rename | PASS | 0 / 0 / 0 / 0 |
| delete-valid | PASS | 0 / 0 / 0 / 0 |
| delete-broken | PASS | 2 / 2 / 2 / 0 |
| missing-known-context | PASS | 2 / 2 / 2 / 0 |

The header cases change only A.h, selecting unchanged A.cpp. Mandatory diagnostics
are attributed to the header. Rename/deletion use full fallback without invoking
removed paths. Broken deletion and genuine missing context refuse with exit 2.
The missing-context case deliberately records the analyzer failure in both fixture
baselines: both gates still return 2 because selection completeness is not a
baseline-known-failure exemption. The six cases comprise 24 actual CLI calls and
are supplemental evidence, not additional permanent regression-test names.

## Real selection and analyzer performance

Frozen configured corpus: **149 measured TUs, 417 DB rows, 148 active TUs with
361 distinct command contexts**, one explicit inactive Qt TU. Shared manifests are
created once per scenario and consumed by both analyzers. Exact commands:

```bash
python3 tools/quality/quality.py select --only src/ProfileSweepSelection.h --out /build/b3-q34b/leaf.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py warnings --selection /build/b3-q34b/leaf.json --gate --out /build/b3-q34b/leaf-warnings.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py tidy --selection /build/b3-q34b/leaf.json --gate --out /build/b3-q34b/leaf-tidy.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py select --only src/CadViewport.h --out /build/b3-q34b/core.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34b/core.json --out /build/b3-q34b/core-warnings.json --gate
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34b/core.json --out /build/b3-q34b/core-tidy.json --gate
python3 tools/quality/quality.py select --only tests/CommandPanelTestHelpers.h --out /build/b3-q34b/helper.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py warnings --selection /build/b3-q34b/helper.json --gate --out /build/b3-q34b/helper-warnings.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py tidy --selection /build/b3-q34b/helper.json --gate --out /build/b3-q34b/helper-tidy.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py select --only CMakeLists.txt --out /build/b3-q34b/fallback.json --compile-db /build/compile_commands.json --workers 4
python3 tools/quality/quality.py warnings --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34b/fallback.json --out /build/b3-q34b/fallback-warnings.json --gate
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers 4 --selection /build/b3-q34b/fallback.json --out /build/b3-q34b/fallback-tidy.json --gate
```

| Scenario | TUs / contexts | Reported discovery s | Planner total s | Select command s | Warnings s / exit | Tidy s / exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| leaf | 2 / 14 | 65.797 | 65.902 | 65.967 | 34.318 / exit 0 | 259.357 / exit 0 |
| core | 58 / 195 | 66.046 | 66.159 | 66.231 | 248.672 / exit 0 | 1174.597 / exit 0 |
| helper | 5 / 5 | 65.255 | 65.370 | 65.437 | 7.741 / exit 0 | 42.979 / exit 0 |
| fallback | 148 / 361 | 66.015 | 66.124 | 66.194 | 353.228 / exit 0 | 1738.580 / exit 2 |

Leaf/core/helper have status `selected`, zero coverage errors and no fallback
reasons; active/conservative consumer counts are 2/58/5. Full fallback has status
`full-fallback`, zero selection errors, and exactly `changed build/analyzer inputs:
CMakeLists.txt`. It selects every configured active TU/context. All four keep the
full 149-TU inventory and the inactive record; it is not silently dropped.
Leaf, core and helper analyzers have zero failures. Core tidy reports 0 new
mandatory/four informational identities. Full fallback's warning gate passes;
its tidy run returns **2** on the same eleven new Boost crashes and three mandatory
eight informational identities. That selected run attempts all 148 active TUs
and has 11 failures; it does not attempt the inactive Qt TU. Gate codes in the table
are actual inner CLI codes; temporary batch harnesses merely return nonzero when
any child fails. Selection completeness does not turn a crashing analyzer into a
passing gate.

Conditions: existing built tree, warm filesystem caches, no persistent dependency
cache. Selectors repeat discovery independently and run sequentially; leaf/helper
gates overlap each other, core/full expanded gates run concurrently, and the full
route overlaps part of this matrix. Host reports 16 logical CPUs and MemTotal 49,180,796 KiB (about 46.9 GiB). Each command retains four workers; model builds stay at -j4, no CTest is run.
These are loaded wall measurements, not isolated/cold-cache benchmarks. The
planner's discovery field includes final context assembly/fingerprinting; no
separate pure reverse-traversal timing is exposed. Host `/usr/bin/time` RSS measures
the Podman client, not container RAM.

Container memory was sampled every five seconds from 2026-12-14T14:43:48.471174+00:00 to 2026-12-14T15:19:58.430124+00:00 (424 samples). Monitoring begins partway through validation; these are sampled maxima, not guaranteed true peaks or summed worker RSS.

| Container | Maximum observed memory |
| --- | ---: |
| `opendesigner-ci-b3-q34b` | 2.4GB |
| `opendesigner-ci-b3-q34b-core` | 2.436GB |
| `opendesigner-ci-b3-q34b-crash` | 530MB |
| `opendesigner-ci-b3-q34b-fallback` | 2.447GB |
| `opendesigner-ci-b3-q34b-format` | 31.59MB |
| `opendesigner-ci-b3-q34b-observer` | 377MB |
| `opendesigner-ci-b3-q34b-scenarios` | 2.354GB |

Fresh command wrappers additionally measured maximum-child RSS: core warnings/tidy 398,372/814,116 KiB; fallback warnings/tidy 397,432/812,992 KiB. These are child-process high-water values, not the sum of concurrent analyzer workers. No resource value is inferred from an earlier task.

## Inactive coverage and safe refusal

Every real manifest explicitly reports
`tests/CommandPanelCrossScreenTest.cpp`: Qt Widgets 6.4.2 below 6.11. Source root,
DB, cache, source/producer configuration, descriptor and Qt package/version hashes
are bound by `quality-coverage.json`. Missing/contradictory/stale evidence cannot
create the exception. CLI selection and analyzer logs print `INACTIVE` with that
path/reason. No other absent command is inferred inactive.

Actual project refusal, after loading the current bound metadata:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34b-inactive OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action env OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt python3 /build/b3-q34b/time_capture.py /build/b3-q34b/inactive.time.json python3 tools/quality/quality.py select --compile-db /build/compile_commands.json --only tests/CommandPanelCrossScreenTest.cpp --out /build/b3-q34b/inactive.json
```

**Expected exit 2**, 0.545 s; the program explicitly says the changed TU needs its
supported configuration. Inactive-only headers, nonexistent headers, stale metadata
and unknown contexts are also verified in the final permanent suites/workflow
cases. No clean header-coverage claim is made for inactive Qt 6.11 configurations.

## Formatting, cleanup, preservation and limits

The failed official route skips formatting. This independent supplemental command
retains its advisory semantics and does not apply formatting:

```bash
python3 tools/quality/quality.py format --compile-db /build/compile_commands.json --out /build/b3-q34b/formatting.json
```

**PASS exit 0**, 9.852 s: 217 files, 216 deviating, 37,210 deviating lines,
zero errors. The transport is the same task-owned reference image with corpus
manifest; `/build/b3-q34b/formatting.time.json` records its exact inner command.
This does not relabel the failed full route as passing.

Ownership command: `ci/test-container-cleanup.sh opendesigner-ci-occt793-q34a:latest`:
**8 PASS / 0 FAIL**, 74.49 s; normal/failing completion, timeout, TERM, KILL sweep,
concurrent ownership and unrelated-control preservation all pass. Logs and times
are `/tmp/b3-q34b-cleanup.{log,time}`.

After all reference commands complete, `podman ps -a --filter name=opendesigner-ci-b3-q34b --format '{{.Names}} {{.Status}}'` succeeds with empty output. The resource monitor is stopped and exits 0; no task-owned container remains.

All ten tracked baseline files compare byte-for-byte unchanged to validation HEAD;
production/test C++, CMake, quality implementation, .clang-tidy, CI and gate policies
are unchanged. Only the validation/audit/roadmap/refactoring/navigation/progress
records and append-only task CSV change. No private document was read, moved,
modified or committed. No numerical tolerance, assertion or budget was weakened.

Remaining platform limitations: real Qt>=6.11 cross-screen execution is inactive
under the pinned Qt 6.4.2 image; no physical KDE/Wayland/HiDPI or mixed-DPI acceptance
was run. CAD CTest and sanitizer suites are intentionally not run for this
quality-only task. The 13 zero-record metric files remain nine declaration-only
headers and four existing Qt standalone-header include-context gaps, a separate
metrics topic. The staged linked-worktree .git pointer still emits an optional
revision-probe message; the manifest defines the corpus and content fingerprints
bind staged inputs. Failed Git change discovery is not treated as an empty diff.

## Acceptance decision and next step

**Do not close B2-F003.** Functional header coverage and refusal evidence pass, but
full reference acceptance fails on analyzer crashes and mandatory observer findings.
The safe gate behavior itself is working: infrastructure failures remain exit 2,
new mandatory findings remain blocking, and known failures do not waive new ones.
The expanded core/fallback results above are evaluated independently; a passing
subset cannot override the failed route.

Next recommended step: separately authorize corrective investigation of the pinned
clang-tidy UseConstraintsCheck/Boost crash and review/correction of the three
observer finding identities, preserving all gate policies. Do not blanket-exclude
the experiments or baseline away crashes. Then rerun affected failed checks with
fresh evidence before closure. No corrective implementation, push, PR, merge or Q4
is started here. Task end/duration are captured immediately before the single CSV
append; the start is recorded above. Context compactions remain `not measured`
unless reported by the session.
