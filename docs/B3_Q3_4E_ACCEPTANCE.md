# B3-Q3.4e — Reference acceptance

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
