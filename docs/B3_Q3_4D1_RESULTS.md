# B3-Q3.4d.1 — LLVM analyzer backport execution record

## Delivery status

2026-12-14; branch `refactor/v0.5.7-b3q3-header-analysis`, starting commit
`2f579fa` (initially clean), Codex CLI0.177.4. The authorized analyzer backport
is implemented and validated. **All eleven analyses now complete; their strict
quality gate exits1 on fourteen newly measurable mandatory identities.** The
observer gate still exits1 on its existing three mandatory identities. B2-F003
remains OPEN. No production/test C++, observer repair, baseline regeneration,
checker/filter/coverage/gate change, push, PR or Q4 work.

The corrective design remains [Q3.4c](B3_Q3_4C_INVESTIGATION.md). The implementation
is restricted to the analyzer build/distribution, CI integration, controls and
documentation. This is not a clean full-quality acceptance claim.

## Exact provenance and binary identity

Base LLVM18.1.3 tag object `ae96967dcb2001160069230bbb94d549384b28c1` resolves to
commit `c13b7485b87909fcf739f62cfa382b55407433c0`. The upstream correction is
[ba3447601c435bb2b24ad9e3c8d146c578f00568 / PR92019](https://github.com/llvm/llvm-project/commit/ba3447601c435bb2b24ad9e3c8d146c578f00568),
fixing [LLVM91872](https://github.com/llvm/llvm-project/issues/91872). Commit/tag
metadata and the checker hunk were read from the GitHub API this session. The base
checker source was fetched at the exact release commit, and its header checksum
also matches Ubuntu's installed checker header.

Only this analysis change is applied in UseConstraintsCheck.cpp:

```cpp
TheType = Dep.getQualifierLoc().getTypeLoc();
if (TheType.isNull())
  return std::nullopt;
```

The patch does **not** copy the upstream `unless(isExpansionInSystemHeader())`
matcher exclusion. A positive system-header control proves that the patched
checker still traverses and diagnoses eligible functions there. The upstream
system-header documentation change is also omitted. The builder verifies that
the complete source delta is exactly the committed two-line insertion.

| Input/output | SHA-256 |
| --- | --- |
| Pristine checker source | bfff87863eb5ce3d5f7ae6522f0c943143230deb3cacc7ad93f7d8a18b0464dc |
| Checker header | a333fb0d5c7db205dbc071c3dd21f2333b61551e9956761fd8bac3d9a8338c66 |
| Null-guard patch | 466073a51cad8b4e1b4635fd3fb3d8568222d64f8739d54dd29de149298306fc |
| Patched checker source | 9fc71053934d01dbcd196660055df976d0b39db71b9841991c07c267df9f6280 |
| Final executable | d4a4a76ecc8d666c389a120a077f78e1490e302719b91e733a1009a201527f51 |

Identity `opendesigner-clang-tidy-18.1.3-nullguard1`; binary size14,199,816 bytes;
installed path `/opt/opendesigner-clang-tidy-18.1.3-nullguard1/bin/clang-tidy`.
The real `--version` output is:

```text
Ubuntu LLVM version 18.1.3
  Optimized build.
OpenDesigner backport: opendesigner-clang-tidy-18.1.3-nullguard1
Upstream: ba3447601c435bb2b24ad9e3c8d146c578f00568 (null guard only)
```

[Committed provenance snapshot](B3_Q3_4D1_ANALYZER_PROVENANCE.json) records every
link-library hash, compiler hash, source/patch identity, package pins and final
build receipt. The base version still describes the actual Ubuntu LLVM library;
our label identifies the patch. The quality engine's version parser/policy is
unchanged; its base-version field alone does not distinguish this backport, so
use the full banner and locked SHA/provenance for identity. No version string was
spoofed to bypass a mismatch. Mandatory findings remain mandatory in real gates.

## Reproducible build and local/GitHub integration

The shared recipe is [ci/clang-tidy-backport](../ci/clang-tidy-backport/README.md).
Ubuntu's pinned `libclang-18-dev` already ships the static checker archives.
Compile the corrected checker and metadata entry point, replace exactly one
archive member in a private copy, then relink every checker module against the
stock core/helper/Clang/LLVM libraries. Every other modernize archive member is
verified byte-identical. This retains Ubuntu's existing toolchain patches and
builds one analyzer object, not the entire LLVM compiler. No installed archive or
distribution executable is overwritten. No parallel compilation exceeds -j4;
the analyzer build is serial.

All seven packages are pinned to `1:18.1.3-1ubuntu1`: clang-18, clang-tidy-18,
libclang-18-dev, libclang-cpp18, libclang-cpp18-dev, libllvm18 and llvm-18-dev.
The source, patch, generated source and final binary have locked SHA checks.
Cached prefixes are verified against actual input/binary hashes; a forged cache
that updates its own sidecar checksum still fails the independent binary lock.
No alternate analyzer/cache fallback is allowed. SOURCE download has bounded
retries/timeouts and an offline source-cache option with identical hash checks.

`ci/Containerfile` and GitHub's Quality workflow run the identical installer,
lock and builder, with the same /opt prefix. Both must produce the locked binary.
Local runner image-context staging now includes the recipe. GitHub cache identity
uses the recipe hash, validates restored inputs/binary every run, runs synthetic
controls, places the prefix on GITHUB_PATH, prints full identity and includes
provenance in existing quality-report artifacts. Hosted runners may have newer
LLVM18 preinstalled: the installer explicitly permits the reviewed downgrade to
the exact pins. No external artifact was published and **GitHub execution was not
run**; the workflow wiring was checked locally, not remotely certified.

A second independent build used another build directory and recipe mount, fetched
source fresh from upstream, and produced the exact same executable hash. The
production Containerfile's final analyzer layer was then applied verbatim to the
existing pinned reference image, avoiding an unrelated OCCT rebuild. Its final
binary and complete build-input manifest equal that independent build. The full
Containerfile from Ubuntu was not rebuilt in this task.

Final image `opendesigner-ci-occt793-q34d:latest`, ID
`4d711e1527b58464fd696d78e7c612b78c5568ad2c32c23721c12fcb95c0baf2`.
Base image remains `opendesigner-ci-occt793-q34a:latest`, ID7b12644c...;
Ubuntu24.04.5, Clang/tidy18.1.3, CMake3.28.3, Python3.12.3, Qt6.4.2, OCCT7.9.3,
Boost1.83 are retained. The final image uses PATH to select the patched analyzer;
the stock `/usr/bin/clang-tidy-18` remains available for negative controls.

## Actual validation

Full validator: **28 PASS / 0 FAIL**, 119.334 seconds. It comprises
11 real syntax checks, 11 real tidy executions, minimal syntax/stock-crash/patched
controls, ordinary positive controls on stock/patched and a patched positive
system-header control. Expected stock SIGSEGV counts as a successful negative
control, not successful stock analysis. Per-process timeout600s; two TUs at most
concurrently. Both complete available-check inventories (**537**) and project
configured inventories (**243**) equal stock. No config, filter or project flag
was overridden; `-system-headers` appears only in the synthetic traversal test.

| tests/experimental/ file | compiler exit | compiler seconds | patched tidy exit | tidy seconds |
| --- | ---: | ---: | ---: | ---: |
| SectionCapCorrespondence.cpp | 0 | 2.469 | 0 | 19.249 |
| SectionCapCorrespondenceTest.cpp | 0 | 2.281 | 0 | 17.838 |
| SectionEvidenceConsumer.cpp | 0 | 2.332 | 0 | 18.319 |
| SectionFaceDomain.cpp | 0 | 2.323 | 0 | 18.433 |
| SectionMetamorphicTest.cpp | 0 | 2.352 | 0 | 19.328 |
| SectionPrismDomains.cpp | 0 | 2.274 | 0 | 18.054 |
| SectionPrismDomainsTest.cpp | 0 | 1.954 | 0 | 16.097 |
| SectionPrismVerifier.cpp | 0 | 2.451 | 0 | 19.105 |
| SectionPrismVerifierTest.cpp | 0 | 1.916 | 0 | 15.484 |
| SectionVerifier.cpp | 0 | 2.342 | 0 | 18.389 |
| SectionVerifierTest.cpp | 0 | 2.306 | 0 | 18.161 |

CI controls-only mode also passed6/6 in0.880s from the shared recipe mount and
6/6 in0.912s from the image's installed recipe. These follow validator CLI and
packaging integration changes; the eleven passing TU tests were not repeated.
Integrity checks **3/3 PASS**,0.715s: valid cache accepted, forged cached binary
with amended sidecar rejected, corrupt downloaded/cached source rejected before
compilation. Shell syntax and Quality workflow YAML parsing PASS. Staged whitespace checking
is clean for ordinary files. The unified patch necessarily has a one-space blank
context line; Git flags that as trailing whitespace. Verified it is only the
required context marker, checked the patch separately with per-command
`core.whitespace=-blank-at-eol`, and kept its audited bytes/hash unchanged.
No repository whitespace setting or gate policy was changed.

Quality regressions: **60 selftests +8 runner +28 selection =96 PASS /0 FAIL**,
final successful command durations0.897s,2.952s,7.365s (11.214s sum).
The first staged invocation ran60/60 successfully but runner/selection failed
because ci/ is excluded and the full-tree manifest leaked into synthetic fixture
repositories. Corrected invocation supplies a byte-identical current runner via
OPENDESIGNER_TEST_LOCAL_RUNNER and removes the manifest only for those fixture
suites. Final36/36 pass without changing tests or repeating the passing60.
Initial failed command times0.069/4.536s remain recorded; they are not erased.

Actual quality CLI gates with the real DB, baseline and unchanged source:

| Analyzer/scope | Exit | Analyzer failures | Gate result | Seconds |
| --- | ---: | ---: | --- | ---: |
| Stock, SectionVerifier.cpp | 2 | 1 | Crash remains measurement failure | 11.714 |
| Patched, all eleven | 1 | 0 |14 new M /56 new I identities | 105.956 |
| Patched, BoxShadowObservation.cpp | 1 | 0 |3 new M /4 new I identities | 13.528 |

The eleven-file report contains649 occurrences /70 identities,23 M occurrences
and626 I occurrences. This is newly measurable debt, not a clean gate or14 proven
runtime defects. **No finding was suppressed, corrected or baselined.** The new
mandatory identities require separate triage; locations below come from the
actual report, whose compact line list can contain repeated lines for variables:

| File (tests/experimental/) | Check | Reported lines |
| --- | --- | --- |
| SectionCapCorrespondence.cpp | cppcoreguidelines-init-variables | 95 |
| SectionEvidenceConsumer.cpp | cppcoreguidelines-init-variables | 76 |
| SectionFaceDomain.cpp | bugprone-easily-swappable-parameters | 16, 29 |
| SectionMetamorphicTest.cpp | bugprone-narrowing-conversions | 89 |
| SectionMetamorphicTest.cpp | cert-err58-cpp | 23, 24 |
| SectionPrismDomains.cpp | bugprone-implicit-widening-of-multiplication-result | 8 |
| SectionPrismDomains.cpp | cppcoreguidelines-init-variables | 54 |
| SectionPrismDomainsTest.cpp | cppcoreguidelines-init-variables | 77 |
| SectionPrismVerifier.cpp | bugprone-easily-swappable-parameters | 97 |
| SectionPrismVerifier.cpp | bugprone-implicit-widening-of-multiplication-result | 29 |
| SectionPrismVerifier.cpp | bugprone-narrowing-conversions | 60 |
| SectionPrismVerifierTest.cpp | cppcoreguidelines-init-variables | 89 |
| SectionVerifier.cpp | cppcoreguidelines-init-variables | 97 |
| SectionVerifierTest.cpp | cert-err58-cpp | 25 |

Observer identities remain bugprone-empty-catch cpp63/102/134,
bugprone-narrowing-conversions cpp32/77, cert-err58-cpp cpp9; no observer source
change. Selection CLI still explicitly prints the inactive Qt>=6.11 cross-screen
TU on Qt6.4.2. The regression suites retain missing-context/failure exit2 controls.
No old missing-context failure or baseline entry was repurposed to excuse a crash.

## Commands and build costs

The shared reproducible commands (also in the recipe README) are:

```bash
sudo apt-get update
sudo bash ci/clang-tidy-backport/install-deps.sh
python3 ci/clang-tidy-backport/build.py \
 --prefix /opt/opendesigner-clang-tidy-18.1.3-nullguard1 \
 --build-dir /tmp/clang-tidy-backport-build
python3 ci/clang-tidy-backport/validate.py \
 --analyzer /opt/opendesigner-clang-tidy-18.1.3-nullguard1/bin/clang-tidy \
 --repo "$PWD" --compile-db build-audit/compile_commands.json \
 --out /tmp/clang-tidy-nullguard-validation
```

Actual local build commands used `podman run --rm` with the recipe subtree mounted
read-only, the existing staged source /work and build /build. No private documents
were mounted. Initial helper image installed pinned llvm-18-dev/libclang-cpp18-dev
into the existing reference image. Main build runs:

```text
python3 /recipe/build.py --prefix /build/b3-q34d/analyzer
 --build-dir /build/b3-q34d/build --source-cache /source
python3 /different-recipe/build.py --prefix /build/b3-q34d/reproduced
 --build-dir /build/b3-q34d/independent-build
python3 /recipe/validate.py --analyzer /build/b3-q34d/analyzer/bin/clang-tidy
 --repo /work --compile-db /build/compile_commands.json --out /build/b3-q34d/validation
```

Production final layer integration used a temporary Containerfile containing
`FROM opendesigner-ci-occt793-q34a:latest` followed by the unchanged final
analyzer section of ci/Containerfile, and a copied recipe context:

```bash
/usr/bin/time -f 'wall_seconds=%e peak_rss_kib=%M' \
 -o /tmp/b3-q34d-image-reviewed.time \
 podman build -t opendesigner-ci-occt793-q34d:latest \
 -f /tmp/b3-q34d-context/Containerfile /tmp/b3-q34d-context
```

| Build receipt | Measured seconds |
| --- | ---: |
| Initial successful relink, incomplete metadata banner; discarded | 6.854 |
| Correct metadata relink | 7.041 |
| Independent fresh-download/relocated build | 7.610 |
| First image layer: total / analyzer recipe |17.620 /7.566 |
| CI controls packaging image: total / analyzer recipe |16.990 /7.377 |
| Final installer-reviewed image: total / analyzer recipe |41.230 /7.371 |

Final image total includes apt/network/install work. Client max RSS427988KiB is
not a container compiler-peak claim; CPU cost and cold-cache LLVM rebuild cost
were not measured. The executable is14.2MB; existing stock development archives
are required to reproduce the relink. No application binary or OCCT rebuild.
Early setup attempts failed before a final artifact existed (incorrect LLVM .so
path, omitted stock IncludeCleaner link helper); one ownership mismatch on new
rootless build artifacts was repaired. Their wall times were not measured.
The metadata fix uses LLVM's extra-version-printer hook because clangTidyMain
exits internally on --version. No analysis behavior besides the null guard changes.

For quality commands the host prefix was:
`env OPENDESIGNER_CI_RUN_ID=<unique-b3-q34d-id>
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest ci/local-ci.sh container-action`.
Actual commands inside /work:

```text
python3 /build/b3-q34d/regressions.py
python3 /build/b3-q34d/extra-regressions.py
python3 /build/b3-q34d/gates.py
```

These retained receipts list exact inner commands: quality.py selftest --out
/build/b3-q34d/selftest.json, test_local_runner.py, test_selection.py; and
`quality.py tidy --only <the receipt-table files> --compile-db
/build/compile_commands.json --workers 2 --out <report> --gate`. The stock gate scopes SectionVerifier.cpp and selects
`PATH=/usr/bin:/bin`; observer scopes its one file. Corpus manifest is
/work/quality-corpus-manifest.txt for project CLI commands. Fixture suites use
no inherited manifest and the copied runner override. No parser/analyzer mocks
were used for the real TU and CLI gate evidence.

Receipts/scripts/raw diagnostics are in /tmp/opendesigner-ci-build/b3-q34d and
/tmp/b3-q34d-*.log. The report tables and provenance snapshot persist the important
results beyond those ephemeral files. Final task cleanup command
`env OPENDESIGNER_CI_RUN_ID=b3-q34d ci/local-ci.sh cleanup` returns0;
`podman ps -a --format '{{.Names}} {{.Status}}'` is empty. Base images and existing
build directories are retained; only task-created containers were removed.

## Changed files, limits and next step

Changed implementation: ci/clang-tidy-backport lock, patch, builder, installer,
metadata entry point, two fixtures, real validator and recipe README; Containerfile,
local image-context staging and Quality workflow. Documentation: this execution
record, provenance snapshot, local CI instructions, audit/refactoring/navigation
status, progress snapshot and append-only CLI timing. No AGENTS/CLAUDE standing
rule changes. All ten baseline files (nine JSON plus README), src/, tests/,
quality implementation, CMake, analyzer configuration and budgets remain unchanged.

Risks: this is a reviewed vendor backport, not pristine LLVM18.1.3; its checks are
not universally proven correct by the selected tests. Shared-library ABI and exact
Ubuntu package availability are prerequisites; different rebuild inputs/artifacts
fail closed and require review, not automatic pin updates. Keep the upstream
system-header skip out. Workflow execution on an actual hosted runner remains
unverified; source fetch and complete shared final-layer build were tested locally.
Cache directory/key/verification and synthetic controls are wired for that future
run. Cold OCCT/full-image and remote CI costs were not measured.

Intentionally not run: full pinned quality route, eight ownership checks, CAD
CTest, sanitizer, physical KDE/Wayland/HiDPI/mixed-DPI or Qt>=6.11 runtime.
The96 quality tests did run in this session. BoxShadowObservation and the fourteen
new experimental identities remain unresolved; the full gate cannot be called
clean. A newer LLVM release, blanket baseline update, source exclusion or disabling
the checker is not part of this delivery.

Next step: maintainer review of this local backport, then separately authorized
observer hardening and triage/correction of the fourteen newly measurable
experimental mandatory identities. Only after that, perform fresh complete
reference acceptance before closing B2-F003. Stop after local commit/report.
