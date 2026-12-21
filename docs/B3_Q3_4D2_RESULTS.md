# B3-Q3.4d.2 — Observer hardening execution record

## Status and scope

2026-12-14; branch `refactor/v0.5.7-b3q3-header-analysis`, baseline `94ad93f`,
initially clean; Codex CLI0.177.4. Approved observer corrections implemented.
**Focused observer regression and four existing geometry/receipt/history tests
PASS; observer/compiler gates PASS;96 quality regressions PASS.** The14 newly
measurable experimental mandatory identities are inventoried/classified, not
fixed. Their actual gate remains1. **B2-F003 OPEN; stop for maintainer approval.**

Design authority: [Q3.4c corrective design](B3_Q3_4C_INVESTIGATION.md).
The [analyzer backport](B3_Q3_4D1_RESULTS.md) remains unchanged, with all243 checks,
filters, coverage and exit policies preserved. No production src/ edit, geometry
engine/certificate/tolerance change, baseline regeneration, push, PR or Q4 work.
Only the observer module/support, its callers/tests, optional test registration,
and a required staged-source presence correction change implementation.

## Corrective implementation

- Namespace `thread_local Record` is replaced by guarded block-local record
  initialization. Potentially throwing construction runs within a catch boundary;
  a failed initialization leaves no usable record and can be retried on the same
  thread. The namespace status is `constinit` trivial storage with no allocation.
- Status reports sticky failure bits for construction, storage initialization,
  observation, reporting, invalid offset, publication, delivery and read. Access,
  failure recording and explicit clearing never allocate. Clearing bits preserves
  data/availability/count. A new success does not erase historical failure bits.
- `last(Record&) noexcept` returns false on unavailable data or failed copy and
  leaves the complete output unchanged. Successful reads use copy-then-noexcept
  swap. Both existing GUI-test readers now require a successful read; production
  never consumes Record. Caller-owned Record construction remains outside this API.
- Publication prepares a complete record before committing it by swap; a static
  assertion requires Record to be nothrow-swappable. Count advances only after
  commit. Publication/initialization failure marks data unavailable, without
  exposing an old/partially updated sample. Internal last successful storage is
  preserved on copy failure. An intentionally bypassed observer still leaves the
  previous sample/count alone, as before.
- Every formerly empty catch records a meaningful stage failure. The Unresolved record/text is prepared during guarded construction. An
  observation catch performs scalar updates and a proven non-throwing swap only;
  it makes no further allocation attempt. Failed preparation or reuse of an
  already-consumed failure reserve marks Reporting and disables publication. Failure status stays
  available even when strings, allocation or stream delivery fail. Delivery occurs
  after publication; logging failure cannot revoke committed data or advance count
  again, and both throwing and nonthrowing stream failures are detected.
- `-std::numeric_limits<double>::infinity()` preserves the old negative-infinity
  sentinel exactly, without float-to-double macro conversion.
- Event offset is checked against current detail count and representability in
  the vector's actual difference_type before conversion or iterator addition.
  Invalid/truncated detail ranges refuse only the observer sample. The small
  tagged-extent helper makes offset/bound argument order explicit. No large
  allocation is needed to test an unrepresentable bound.
- Existing timing RAII restores enabled/detailed flags; regression checks cover
  constructor failures after flag changes, owned/borrowed sessions and invalid
  offset refusal. Existing borrowed timing data is checked in the injected
  constructor failure scenario. No BRepTiming implementation was changed.

Failure injection reuses OPENDESIGNER_BOX_SHADOW_TEST_FAULT. Existing throw and
unresolved behavior remains; storage/construction/reporting/publication/read
points support focused tests. Actual C++ allocation denial additionally exercises
constructor handling, allocation-free observation fallback, publication and read copy failure.
The focused executable's allocation override is confined to that executable;
it is not linked into the application or other model tests. Storage initialization
failure is injected because the pinned short default string does not allocate;
no claim is made to have forced an allocation inside that specific string ctor.

## Validation and exact commands

Reference image `opendesigner-ci-occt793-q34d:latest`, ID
`4d711e1527b58464fd696d78e7c612b78c5568ad2c32c23721c12fcb95c0baf2`,
Ubuntu24.04.5 / Clang-tidy18.1.3 nullguard1 / CMake3.28.3 / Python3.12.3 /
Qt6.4.2 / OCCT7.9.3 / Boost1.83. Patched analyzer SHA remains
`d4a4a76ecc8d666c389a120a077f78e1490e302719b91e733a1009a201527f51`.
No image/package/compiler rebuild. Existing build directories retained.

Commands below use the host prefix
`env OPENDESIGNER_CI_RUN_ID=<unique-b3-q34d2-id>
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest ci/local-ci.sh`.
All builds <=-j4 and CTest <=-j2; no full local CTest suite.

```bash
# stage after intent-to-add registers the new test/helper in the corpus manifest
ci/local-ci.sh stage
# same reference-image/run-id prefix as above, plus these environment values:
OPENDESIGNER_CI_BOX_SHADOW=ON OPENDESIGNER_CI_QUALITY_CONTEXTS=ON ci/local-ci.sh configure
ci/local-ci.sh container-action cmake --build /build \
 --target OpenDesignerBoxShadowObservationTests OpenDesignerMoveFaceTests OpenDesignerCylindricalMoveTests -j4
ci/local-ci.sh container-action cmake --build /build --target OpenDesignerQualityCoverage -j4
ci/local-ci.sh container-action ctest --test-dir /build \
 -R '^box-shadow-observer-failures$' --output-on-failure -j2
ci/local-ci.sh container-action bash -c 'xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX" \
 ctest --test-dir /build -R "^(move-face-box-shadow-observation|move-face-preview-reuse|move-face-geometry|face-history-persistence)$" \
 --output-on-failure -j2; test_status=$?; exit "$test_status"'
```

Configure PASS11.77s; initial incremental target build PASS17.61s; coverage
attestation PASS0.25s. Focused assertions were extended in two targeted rebuilds
(PASS1.95/1.99s). Final review moved all Unresolved text preparation outside
observation catches; that substantive observer change was rebuilt (PASS3.85s)
and all five affected tests rerun. No registered timeout or assertion weakened.

**Final5/5 PASS /0 FAIL**, CTest45.67s /host45.98s:

| CTest | Seconds | Evidence |
| --- | ---: | --- |
| face-history-persistence |34.89 | Existing model history/save/Undo behavior |
| move-face-preview-reuse |7.06 | Existing preview receipt/certificate reuse |
| move-face-box-shadow-observation |2.88 | Enabled/disabled exact geometry, Part identity, receipt reuse, confirmation, Undo/Redo, changed/repeated/invalid input, bypass and injected throw/Unresolved |
| move-face-geometry |0.83 | Existing geometry assertions |
| box-shadow-observer-failures |0.04 | Focused allocation, status, atomicity, range, delivery and TLS checks |

The focused test proves normal certification; actual C++ allocation denial with
only the original failed allocation in the observation path; constructor/report-
preparation failure handling; restored timing flags/data; prebuilt Unresolved
fallback; consumed-reserve refusal; failed publication; complete-field output
atomicity on failed reads and retry; zero/end/past-end/unrepresentable/truncated
event offsets; throwing and nonthrowing delivery failures; and per-thread storage
initialization failure/retry/isolation. It verifies source/candidate B-Rep bytes
unchanged. This is representative boundary fault coverage, not proof of every
allocator/kernel failure mode.

Preliminary focused runs also passed (CTest0.03/0.04/0.04s), and an earlier
four-test model run passed45.88s /host46.19s. They are retained as iteration
receipts, not substituted for the final five-test run. No passing engine suite
was rerun for observer-only edits.

### Real quality and coverage gates

Project calls set
`OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt`:

```text
python3 /work/tools/quality/quality.py tidy --only tests/experimental/BoxShadowObservation.cpp tests/experimental/BoxShadowObservationTest.cpp --compile-db /build/compile_commands.json --workers 2 --out /build/b3-q34d2/allocationfree-tidy.json --gate
python3 /work/tools/quality/quality.py warnings --only tests/experimental/BoxShadowObservation.cpp tests/experimental/BoxShadowObservationTest.cpp --compile-db /build/compile_commands.json --workers 2 --out /build/b3-q34d2/allocationfree-warnings.json --gate
```

Both **PASS exit0**,14.585/2.033s; zero analyzer failures/new mandatory identities,
compiler warnings0. All three original mandatory observer identities disappear:
empty catches cpp63/102/134, narrowing cpp32/77, non-block TLS initialization cpp9
(locations refer to94ad93f). Included baseline-known header diagnostics are still
measured: the two-file tidy report has96 occurrences /24 identities,11 total M
occurrences and85 I occurrences, zero **new** M and9 new I identities. It is not
reported as zero raw mandatory-tier diagnostics. No dependency was excluded.

The earlier two-file gate (14.673/2.014s) and subsequent targeted test-only gates
also passed. Both affected TUs were remeasured after the final allocation-free
catch refinement; the numbers above are the final-source results. The header
selection was likewise refreshed against that final source:

```text
quality.py select --only tests/experimental/BoxShadowObservation.h tests/experimental/BoxShadowObservationDetail.h --workers 2 --compile-db /build/compile_commands.json --out /build/b3-q34d2/allocationfree-headers.json
```

**PASS exit0**,58.324s; four active consumers /ten contexts:
src/MoveFace.cpp, tests/MoveFaceTest.cpp, observer implementation and focused test.
Zero errors/fallbacks, full150-TU inventory, one explicit inactive Qt>=6.11 TU.
The real DB now has418 rows, extending the prior corpus by the new test command;
no existing TU/context is removed. A nonexistent changed header probe
`select --only tests/experimental/NoSuchObserverHeader.h --compile-db
/build/compile_commands.json --out /build/b3-q34d2/missing-header.json` returns
**expected2**,0.104s. Header coverage/refusal and baseline gate policy remain strict.
Earlier identical selections (59.161/57.271s) were refreshed because subsequent
source refinements invalidate the source fingerprint.

Quality regression harness /build/b3-q34d2/regressions.py executes:

```text
python3 tools/quality/quality.py selftest --out /build/b3-q34d2/selftest.json
python3 tools/quality/test_local_runner.py
python3 tools/quality/test_selection.py
```

**60+8+28=96 PASS /0 FAIL**,0.956/2.858/7.299s. Fixture suites receive no inherited
project manifest; runner uses the existing override with a byte-identical current
ci/local-ci.sh copied to /build/b3-q34d2/local-ci.sh. After the staging-copy private-file exclusions were finalized, the current runner
suite passed8/8 again (2.707s unittest /3.01s host command). The passing60/28 were
not repeated for observer-only edits or these copy flags; engine sources stayed
unchanged.

### Separately classified experimental findings

Fresh eleven-file real gate: **exit1**,106.228s, zero analyzer failures,14 M/56 I
identities (649 occurrences,23 M/626 I). Exact mandatory counts, locations and
message digests equal94ad93f. All affected sources remain byte-identical.
[Fourteen-identity classification](B3_Q3_4D2_DIAGNOSTIC_CLASSIFICATION.md) records
every location, count, warning/TierM severity, assessment and proposed correction.
No experimental finding was fixed, downgraded, suppressed or baselined. Assessment
is not approval to ignore a generic guideline diagnostic. B2-F003 remains OPEN.

## Invocation issues resolved without policy changes

1. Initial quality commands exited1 before analysis: new tracked backport C++
   fixtures/main from94ad93f were absent because staging excluded all ci/.
   stage_source now copies that complete recipe subtree, retaining the full
   tracked manifest. No source entry or dependency is removed. GitHub already has
   a full checkout; no workflow change needed. This minimal CI correction is
   necessary to run the unchanged corpus gate, not a repair to any of the14 findings.
2. A targeted model build does not execute CMake's ALL coverage-attestation target.
   The stale descriptor/DB mismatch was correctly detected by the planner; it
   returned coverage errors and expanded scope to the full corpus. That unintended
   partial tidy sweep was stopped (137), with no final result or PASS claim.
   Building OpenDesignerQualityCoverage refreshed actual evidence; final scoped
   gates have zero coverage errors. Do not waive stale metadata or change policies.
3. Direct xvfb-run was container PID1. Xvfb was alive but the wrapper never received
   its readiness signal; no CTest process/test ran. The task-owned container was
   stopped (137 after178.94s). Keeping a parent shell and preserving the test exit
   resolved startup, with all four real tests then passing. No test timeout changed.

Logs/scripts/reports are retained locally under /tmp/opendesigner-ci-build/b3-q34d2
and /tmp/b3-q34d2-*.log/.time. quality_cases.json, final_checks.json,
atomic_final_checks.json, allocationfree_checks.json, regressions.json and CTest receipts record exact commands,
inner exits and measured durations; initial discovery-failure receipts are retained
separately. Timings are actual warm incremental command walls, not estimates or
cold-build benchmarks. Blocked/incomplete invocations are distinguished above.

## Preservation, limitations and next step

Changed files: observer .cpp/.h, new offset helper and focused test;
MoveFaceTest's two read sites; CMake optional test target/registration; local CI
staging presence fix; this result/classification, CI/audit/refactoring/navigation/
progress docs and append-only task timing. No src/ production file, other
experimental source, quality engine/configuration, analyzer recipe, gate policy or
baseline file changed. All ten baseline files (nine JSON plus README) are byte-
identical to94ad93f. New tests extend supported configured coverage; none removed.

Not run: full pinned quality route or whole-CAD CTest, ownership8, sanitizer,
physical Kubuntu/Fedora KDE/Wayland/HiDPI/mixed-DPI, Qt>=6.11 runtime or hosted
GitHub. The headless GUI tests above are executed evidence, not physical desktop
acceptance. Previously reported metric declaration/Qt-header limitations remain
unchanged. All14 experimental identities remain blocking pending approved work.
Private/untracked .odc untouched; history tests use existing synthetic fixtures.

Final task-owned container cleanup/inventory is recorded in the handover; build
and base images/directories preserved. CLI timing records this session only, with
measured configure/build/test receipts and unmeasured values explicitly marked.
Next: maintainer review of observer hardening and separate14-identity proposals;
only after approved corrections and fresh complete reference acceptance can
B2-F003 close. No push, PR, Q4 or further implementation after this report.
