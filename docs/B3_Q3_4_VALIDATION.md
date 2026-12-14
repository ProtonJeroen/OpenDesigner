# B3-Q3.4 reference-container validation

2026-12-14; Codex CLI 0.177.4; `/home/jeroen/OpenDesigner-develop`;
branch `refactor/v0.5.7-b3q3-header-analysis`; starting HEAD
`3ffbdd09efa90406b39231cd955139c4646843e7`, initially clean.

**Result: blocked; B3-Q3 acceptance remains open.** The full reference quality
route was attempted but could not start a container. Supplemental Kubuntu
validation executed all 87 regression cases: 84 passed, three failed. No pinned
container result is claimed for this session. No implementation was changed.

## Migration and reference environment

The visible host reports Ubuntu 26.10, with `kubuntu-desktop` 1.503,
GCC 15.3.0, LLVM clang-tidy/clang-format 22.1.8, Python 3.14.8 and Qt 6.11.2.
Python clang bindings import successfully, unlike the Q3.3 host observation.
The host `/opt/occt-7.9.3/include/opencascade/Standard_Version.hxx` reports
`OCC_VERSION_COMPLETE "7.9.3"`; the existing Kubuntu build cache points at that
installation and this worktree. This is host evidence only.

The installed Podman package is `5.8.6+ds1-2`. All attempted Podman commands,
including `podman --version`, `podman info --format json`, `podman images` and
`podman ps -a`, fail before operation with:

```text
Failed to obtain podman configuration: mkdir /run/user/1000/libpod: read-only file system
```

This establishes a session filesystem restriction, not a defect in Kubuntu or
proof that the reference image is absent. No permission bypass, package install,
runtime reconfiguration or image rebuild was attempted. The initial session
`/tmp` contained none of the earlier OpenDesigner CI artifacts, so the Q3.3
manifest and old reference build database could not be inspected.

Checked-in reference definitions remain Ubuntu 24.04 / OCCT 7.9.3 at
`/opt/occt-7.9.3`, source commit
`a016080bf6738d6aeae020badee4e888ad1540a5`, archive SHA256
`c533f2667b59921bd6bd40ce82e7b9900b0289ccc731af5fdeeba097de80ef0f`.
The running image, its kernel libraries, Qt 6.4.2 and analyzer versions could
not be verified. Host header version and checked-in pins do not substitute for
that verification.

## Commands and regression results

Commands ran from the worktree. Timings use `/usr/bin/time` with elapsed seconds
and maximum resident set size; test commands had separate output/time files under
`/tmp/b3-q34-*`.

| Command | Current-session result | Wall seconds |
| --- | --- | ---: |
| `env OPENDESIGNER_CI_RUN_ID=b3-q34 ci/local-ci.sh quality` | exit 1 before configure/build/analyzers; empty captured log | 0.16 |
| `python3 tools/quality/test_local_runner.py` | 8 PASS, 0 FAIL, exit 0 | 2.89 |
| `python3 tools/quality/quality.py selftest --out /tmp/b3-q34-selftest.json` | 57 PASS, 3 FAIL, exit 1 | 1.05 |
| `python3 tools/quality/test_selection.py` | 19 PASS, 0 FAIL, exit 0 | 2.81 |

Runner unittest time was 2.829 s; selection unittest time was 2.735 s.
The three selftest failures are parallel measurement equivalence, worker-failure
fallback expectations, and worker stderr cleanup expectations. A direct
`metrics.measure_corpus(..., workers=2)` synthetic diagnostic reproduced two
`PermissionError: [Errno 1] Operation not permitted` worker failures, followed by
serial fallback. The failed selftests still observed identical/stable measurements,
all files covered, and zero leftover worker logs. Their required clean-pool
expectations failed; no assertion or worker requirement was changed. Do not
attribute this to a Python 3.14 product defect without an unrestricted reproduction.

The 19 selection tests use real g++ and clang-tidy. R1 verifies both gates exit 1
for a mandatory diagnostic in an unchanged includer's changed header, and compares
full-versus-selected header identities. R17 exercises manifest generation and both
CLI gates; its negative control substitutes unrelated `B.cpp` and demonstrates
that both gates then miss the header diagnostic (exit 0). Rename/delete,
missing/malformed context, inactive coverage, stale manifests, multiple contexts,
gate precedence and advisory formatting cases passed on the host.

An additional clean-header probe instantiated the existing `SelectionTests`
fixture, replaced only its temporary `src/A.h` body with
`inline int f() { return 7; }`, generated the manifest and called the real
`warnings` and `tidy` CLI dispatch with `--selection`, `--gate` and JSON outputs.
Selection was `selected`, exactly `src/A.cpp`, no errors; both gates exited 0.
Probe wall time 0.36 s, peak RSS 89,204 KiB. Together with R1/R17 this demonstrates
successful header-only analysis and mandatory rejection on this host, not in the
required reference image. Temporary fixture files were cleaned by the test helper.

## Investigation of Q3.3's 27 errors and 16 fallback reasons

The measured corpus is 149 translation units. The existing native database
`/home/jeroen/build/OpenDesigner-kubuntu/compile_commands.json` contains 418 rows;
32 measured units have multiple distinct contexts. It lacks only
`tests/experimental/BoxShadowObservation.cpp` among measured units.

The default reference configuration additionally omits
`tests/CommandPanelCrossScreenTest.cpp` (requires Qt >= 6.11) and the eleven Boost
experiment units: SectionVerifier, SectionEvidenceConsumer, SectionVerifierTest,
SectionMetamorphicTest, SectionCapCorrespondence, SectionCapCorrespondenceTest,
SectionPrismVerifier, SectionPrismVerifierTest, SectionFaceDomain,
SectionPrismDomains and SectionPrismDomainsTest, all `.cpp` under
`tests/experimental/`. Box Shadow is OFF by default. These are legitimate build
conditions but the approved selection contract still requires every measured
unit's compilation context. A full configure/build does not supply disabled units.

`selection.plan()` emits both `no compile-database entry` during discovery and
`missing compile-database context` during final context assembly per absent unit.
Thus 13 omitted units account for 26 error strings, not 26 distinct missing units.
Each also contributes one `incomplete dependency discovery` fallback reason.

Correction to Q3.3's narrative: `tests/FaceSelectionTest.h` is absent, untracked,
and not referenced in this checkout; it is not an existing orphan header. Passing
that path to `--only` can produce the extra unvalidated-header error/fallback but
cannot validate a real leaf header. The current planner accepts nonexistent
header input far enough to scan the entire corpus before refusing it.

The host leaf probe reproduced two further fallback reasons:
`src/MoveFace.cpp` and `tests/MoveFaceTest.cpp` each have an inactive include of
`BoxShadowObservation.h`. Its directory is not available in the disabled feature's
compile context, so the lexical resolver records an unresolved include. These
two uncertainties plus 13 incomplete-discovery reasons and the nonexistent-header
reason reconcile the historical 16. The 27/16 breakdown is a source-based
reconstruction supported by the host probe, not a re-read or rerun of the lost
Q3.3 manifest. Exact old artifact contents remain unverified.

These are coverage/configuration integration problems. Removing corpus members,
inventing compilation flags, treating full fallback as complete coverage, or
baseline regeneration would violate the approved contract. No such workaround
was applied. A separate corrective scope must establish supported real contexts
for the full measured corpus before reference changed-header acceptance.

## Selection performance

Supplemental host measurements use the existing configured/built Kubuntu tree,
with no rebuild, cache flush, persistent dependency cache or compiler flag edits.
The first probe has an uncontrolled filesystem-cache state; later probes follow
sequentially with increasingly warm filesystem caches. Each planner independently
discovers all configured measured contexts; these are not cold-image benchmarks.

```bash
python3 tools/quality/quality.py select \
  --compile-db /home/jeroen/build/OpenDesigner-kubuntu/compile_commands.json \
  --only <input> --out /tmp/b3-q34-<scenario>.json
```

| Scenario / input | Active / conservative consumers | Selected units / contexts | Discovery s | Planner total s | Command wall s | Peak RSS KiB | Exit |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Leaf: `src/ProfileSweepSelection.h` | 2 / 2 | 149 / 361 | 40.006 | 40.118 | 40.18 | 48,044 | 2 |
| Core: `src/CadViewport.h` | 58 / 58 | 149 / 361 | 40.327 | 40.438 | 40.50 | 48,188 | 2 |
| Helper: `tests/CommandPanelTestHelpers.h` | 5 / 5 | 149 / 361 | 40.166 | 40.278 | 40.34 | 47,852 | 2 |
| Full fallback: `CMakeLists.txt` | not applicable | 149 / 361 | 40.143 | 40.256 | 40.32 | 48,068 | 2 |

All four manifests have status `error`, the same two missing-context errors and
three fallback reasons from the disabled Box Shadow feature. The configuration
scenario adds a fourth reason, `changed build/analyzer inputs: CMakeLists.txt`.
The compiler proves active consumers of each real header, but full-corpus context
completeness is still refused. Planner total includes discovery and fingerprinting;
no standalone reverse-traversal timing is exposed. These runs measure selection,
not the subsequent warning/tidy analyzer execution.

Peak RSS is the `/usr/bin/time` process-family high-water observation, not summed
concurrent container memory. Reference-container discovery/selection/analyzer
timings are **not measured**. Full host analyzer timings were not collected:
all real-corpus manifests retain infrastructure errors, and this host toolchain
cannot supply the requested baseline-comparable reference evidence.

## Gate invariants, cleanup and remaining work

All ten tracked files under `docs/quality-baseline/` were compared byte-for-byte
against starting HEAD with zero differences. No baseline regeneration, C++,
CMake, analyzer configuration, timeout, selection policy or gate identity edits.
The passing runner/selection cases verify historical digest and version rules,
mandatory exit 1, infrastructure exit 2 precedence, and advisory formatting on
the supplemental host. Full baseline gates did not run in the reference image.

`env OPENDESIGNER_CI_RUN_ID=b3-q34 ci/local-ci.sh cleanup` returned 0, but
`podman ps -a --filter name=opendesigner-ci-b3-q34` failed with the same runtime
error. Successful cleanup is therefore **not verified**. No container was launched
by the attempted route: `container_ownership_free_name()` fails at its preliminary
`podman ps` pipeline under `set -e`/`pipefail`, before `podman run`. That helper
suppresses Podman's stderr, explaining the quality command's empty failure log.
The explicit cleanup path has no captured cidfile in its new invocation; its zero
status cannot establish daemon inventory health. No unrelated container was touched.

Not run: reference configure/build, metrics/warnings/tidy/format gates, reference
60+19 regressions, container ownership lifecycle tests, CTest, sanitizer, GUI,
physical KDE/Wayland/HiDPI and mixed-DPI checks. The requested 87 cases are quality
regressions (60+19+8), not the separate CAD CTest suite. No full host CTest run was
performed. Full reference route, reference performance and cleanup acceptance
remain blocked; corpus-context integration and the historical invalid probe remain
unresolved. Next step: run the existing route in a session with functioning rootless
Podman, retain the manifests, then separately authorize the context integration
correction without weakening coverage. Stop here after the local documentation
commit; no push, PR or further implementation.

Task timing: the first action did not capture a start timestamp. Per AGENTS.md,
task start/end/duration are recorded as `not measured`, rather than reconstructed.
Build time is `not measured` (no compiler build ran). Executed regression-command
wall times total 6.75 s; the additional clean-header probe is separately 0.36 s.
The append-only CSV row attributes execution to Codex CLI and marks the task blocked.
