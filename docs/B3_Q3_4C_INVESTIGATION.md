# B3-Q3.4c — Full-corpus analyzer investigation and proposed correction

## Status and provenance

Investigation complete on 2026-12-14; **corrections await maintainer approval**.
Branch `refactor/v0.5.7-b3q3-header-analysis`, starting commit
`4d95442bfb485d514c2b5ef0b8510fabefca88b8`, initially clean. This delivery changes
only documentation. B2-F003 remains **OPEN** and the full reference route remains
blocked by analyzer failures. No correction or fresh full-route PASS is claimed.

This session individually reproduced all eleven crashes and the observer findings;
compared the actual pre-Q3 implementation with matched compilation commands;
and classified the diagnostics below. The preceding full-route, 96 quality-test
and eight ownership-test results belong to [Q3.4b](B3_Q3_4B_VALIDATION.md), not
this session. Approved scope/design remains [Q3 design](REFACTORING_PLAN.md#22-b3-q3--changed-header-analysis-approved-and-implemented) and
[Q3.4a corrective design](B3_Q3_4A_DESIGN.md).

Pinned image `opendesigner-ci-occt793-q34a:latest`, ID
`7b12644cf1c9cd74d96b252384e807ab975f160a9eb028915eec51304a1e28f2`:
Ubuntu 24.04.5, Clang/clang-tidy 18.1.3, GCC 13.3.0, CMake 3.28.3, Python 3.12.3,
Qt 6.4.2, OCCT 7.9.3, Boost 1.83 (`libboost-dev 1.83.0.1ubuntu2`,
`libboost1.83-dev 1.83.0-2.1ubuntu3.3`). Verified in-container this session;
no package install, image rebuild or dependency substitution. Codex CLI 0.177.4.

## Controlled historical comparison

Pre-Q3 means `aeb847d153d501210d5415b21df32f62d23c0621`, immediately before
the Q3 design commit `c8db175`; first Q3 implementation is `64e5015`.
`git diff --name-only aeb847d 4d95442 -- src tests .clang-tidy docs/quality-baseline
 tools/quality/corpus.py tools/quality/gate.py` is empty. Source, tests, analyzer
configuration, baseline JSONs, flag parsing and baseline gate policy are identical.

An archive of tracked historical files was extracted to
`/tmp/opendesigner-ci-build/b3-q34c/pre-src` (container `/build/b3-q34c/pre-src`),
without checking out or mutating this worktree. A historical corpus manifest was
made from `git ls-tree -r --name-only aeb847d`. No private .odc was used.
Two real CMake configurations were generated, not synthesized databases:

| Configuration | DB rows | Affected files with commands | Result |
| --- | ---: | ---: | --- |
| Pre-Q3 original image, default options | 405 | 0/12 | Configure PASS, 0.757 s |
| Pre-Q3 Boost image, Box option ON | 417 | 12/12 | Configure PASS, 0.794 s |
| Current existing configured reference DB | 417 | 12/12 | All normalized command rows equal pre-Q3 matched DB |

Normalization replaces only each source root with `@SRC@` and each build root
with `@BUILD@`, then compares Counters of `(file, directory, shlex.split(command))`.
All 417 rows, including flags/order/macros, agree for matched configurations.
The original default database differs in flags for existing observer consumers
as well as omitting twelve rows (322 current-only / 310 old-only normalized rows).
It is not a twelve-row-only change. Each affected file has exactly one command.

The Boost experimental target and supported opt-in Box observer target already
existed pre-Q3. Without Boost development headers, the experiment target was
conditionally absent; Box Shadow was OFF by default. Q3.4a enabled the real
prerequisites/target for the quality route. The thirteenth old coverage gap is
Qt>=6.11 cross-screen code, explicitly inactive on Qt6.4.2, not a crash victim.
These are newly measured **existing defects**, not changed C++ or a flag regression.

The historical `tidy.measure` was run unmodified on its own archived source,
configuration and database, jobs=1. Original configuration: 12 missing-command
failures, zero analyzer executions, legacy baseline gate **0** (0.191 s).
That status is historical baseline-carried failure behavior, **not healthy coverage**.
Matched configuration: eleven `clang-tidy exit -11` failures, gate **2**,
three new mandatory observer identities, four new informational identities.
Its entire finding list equals the current observer-only CLI report: **80
occurrences / 22 identities**, same counts, lines, tiers and message digests.
Included header diagnostics are retained; 15 mandatory-tier occurrences include
baseline-known header findings. The three newly mandatory identities are six
occurrences in BoxShadowObservation.cpp, not the whole raw report.

Q3 tidy adapter changes support multiple contexts, explicit entry cwd, diagnostic
paths containing spaces and relative-path attribution. They neither change checker
selection nor fix Boost. Old and new commands use the same parse_args_for and
`clang-tidy -quiet -config-file <root>/.clang-tidy <absolute-source> -- <flags>`.
Old inherited cwd vs current database cwd makes no difference here: source and
include arguments are absolute, and the historical run reproduces the failure.
Failure wording adds `context 1` today; failure-string comparison is unchanged.
The old spelling also exits 2 in the matched historical gate, so this is not merely
new wording turning a known failure into an apparent new crash.

## Individual reproduction receipts

Each current-source tidy invocation ran serially with **all 243 enabled checks**,
no command-line check overrides or diagnostic suppression. Python subprocess
return `-11` means SIGSEGV (shell wrappers may express signal 11 as 139).
All eleven crash matcher/frame signatures have the same normalized SHA-256:
`3465c1fb955dba8cd2e498933af70ab94dbd84cf427397dbdb718d47e987490b`.
The signature preserves ASTMatcher/bound-node text and checker symbol, dropping
only its trailing numeric frame offset; raw per-file stderr is retained locally.
Every compiler column is a separate real `clang++ -fsyntax-only` execution using
the same parsed DB flags. No production binary rebuild was needed.

| tests/experimental/ file | tidy exit | tidy seconds | compiler exit | compiler seconds |
| --- | ---: | ---: | ---: | ---: |
| SectionCapCorrespondence.cpp | -11 | 11.933 | 0 | 2.403 |
| SectionCapCorrespondenceTest.cpp | -11 | 11.433 | 0 | 2.268 |
| SectionEvidenceConsumer.cpp | -11 | 11.484 | 0 | 2.338 |
| SectionFaceDomain.cpp | -11 | 11.534 | 0 | 2.380 |
| SectionMetamorphicTest.cpp | -11 | 11.885 | 0 | 2.399 |
| SectionPrismDomains.cpp | -11 | 11.283 | 0 | 2.234 |
| SectionPrismDomainsTest.cpp | -11 | 10.833 | 0 | 2.040 |
| SectionPrismVerifier.cpp | -11 | 12.036 | 0 | 2.438 |
| SectionPrismVerifierTest.cpp | -11 | 10.682 | 0 | 1.876 |
| SectionVerifier.cpp | -11 | 11.634 | 0 | 2.397 |
| SectionVerifierTest.cpp | -11 | 11.485 | 0 | 2.270 |
| BoxShadowObservation.cpp | 0 | 13.187 | 0 | 1.698 |

Raw tidy total: 139.408 s; compiler syntax checks:
**12 PASS / 0 FAIL**, 26.740 s. Historical
matched measurement including gate/version capture: 140.046 s,
expected gate 2. Observer-only current CLI: **exit 1**, zero analyzer failures,
three new mandatory/four informational identities. An initial direct CLI attempt
omitted the staged manifest environment and failed in Git corpus discovery before
analysis; supplying the standard manifest corrected the invocation. No passing
analyzer result is inferred from that initial harness failure.

### Exact common crash

```text
<eof> parser at end of file
ASTMatcher: Processing 'modernize-use-constraints' against:
  FunctionTemplateDecl boost::multiprecision::abs :
  </usr/include/boost/multiprecision/detail/default_ops.hpp:2313:1, line:2318:1>
function: FunctionDecl ... : <...:2314:1, line:2318:1>
return: DependentNameTypeLoc : <...:2314:33, col:162>
clang::tidy::modernize::UseConstraintsCheck::check(
  clang::ast_matchers::MatchFinder::MatchResult const&) + 155
```

This is one checker defect reached through eleven TUs, not eleven independent
source faults. `modernize-use-constraints` is Tier I, but its process crash
invalidates measurement and must still yield exit 2. No complete clang-tidy result
can be claimed for those eleven files or the other enabled checks in their crashed
processes. Syntax checking alone does not establish semantic correctness.

LLVM [issue 96472](https://github.com/llvm/llvm-project/issues/96472) has the same
Boost abs matcher and is explicitly marked a duplicate of
[91872](https://github.com/llvm/llvm-project/issues/91872). The upstream
[fix ba344760 / PR92019](https://github.com/llvm/llvm-project/commit/ba3447601c435bb2b24ad9e3c8d146c578f00568)
identifies a null TypeLoc from `Dep.getQualifierLoc().getTypeLoc()` and adds a
null check. Its other hunk skips system-header expansions. The
[19.1.0 release notes](https://releases.llvm.org/19.1.0/tools/clang/tools/extra/docs/ReleaseNotes.html)
record this change. This is source-level upstream evidence, not a locally tested
replacement analyzer. No assertion is made that an arbitrary newer analyzer passes
our complete corpus.

A small local version of the upstream regression pattern compiles (exit0,
0.030 s) and crashes pinned tidy (exit-11, 0.236 s), with normal project config:

```cpp
#include <type_traits>
namespace PR91872 {
enum expression_template_option {value1,value2};
template <typename T> struct number_category {static const int value=0;};
constexpr int number_kind_complex=1;
template <typename T,expression_template_option E> struct number {using type=T;};
template <typename T> struct component_type {using type=T;};
template <class T,expression_template_option E>
inline typename std::enable_if<number_category<T>::value==number_kind_complex,
  component_type<number<T,E>>>::type::type abs(const number<T,E>& v){return {};}
}
```

It needs neither Boost nor OCCT to trigger the defective nested dependent-return
handling. This reduces the cause beyond dependency availability alone.

## Mandatory finding classification

| Identity / occurrences | Evidence and classification | Targeted proposed correction |
| --- | --- | --- |
| `bugprone-empty-catch`, cpp63/102/134 | Intentional exception isolation, with a real observability gap. Constructor failure disables observer; nested failure-report allocation can fail silently; destructor publication/logging can fail silently. These catches protect production semantics and must not rethrow. No runtime geometry corruption was reproduced. | Handle each catch with a meaningful allocation-free per-thread failure-stage/status update. Keep catch-all boundaries noexcept; no logging/allocation from fallback. Report unavailable observer data explicitly through diagnostic consumers. |
| `bugprone-narrowing-conversions`, cpp32 | `double high=-INFINITY`: macro is float infinity. clang++18 and GCC13 probes show conversion equals negative double infinity exactly. This occurrence is a numerical false positive on the pinned IEEE toolchain, not evidence of lost precision. | Use typed `-std::numeric_limits<double>::infinity()`; preserve sentinel/comparison semantics and all numeric tolerances. |
| Same identity, cpp77 | `details.begin()+s.eventBegin`: size_t unsigned long to iterator difference_type signed long. Pinned limits: 18446744073709551615 vs 9223372036854775807. This is a legitimate unchecked conversion/bounds invariant, although no oversized allocation or failing real run was reproduced. A catch cannot protect invalid iterator arithmetic. | Before conversion/addition require offset <= details.size() and representability in difference_type; otherwise mark observer unavailable and return. Then explicitly convert checked offset. Consider a typed offset captured safely at construction; do not cast unchecked. |
| `cert-err58-cpp`, cpp9 | Namespace-scope `thread_local Record latest`; string default member `shadow="Bypassed"` makes Record not nothrow-default-constructible. Both reference compilers report that trait false; default Record made zero operator-new calls in the measured probe. Portable exception-boundary defect, not demonstrated current allocation failure/termination. | Eliminate potentially throwing non-block TLS construction. Prefer a trivially initialized per-thread status plus guarded block-local record storage. Catch initialization/publication/copy failures at actual diagnostic boundaries; avoid shared cross-thread storage. |

The narrowing identity has two **different message digests**, `17032150b4ce` and
`8677a4ec00cc`. The compact gate's first sample message describes infinity only;
classifying line77 as infinity would miss the actual offset issue. Empty-catch
digest `92cce5157c78`, CERT digest `40bf14186324`. All remain Tier M under the
unchanged policy, including the infinity occurrence pending a source correction.
No blanket baseline exception or diagnostic downgrade follows from classification.

[C++ exception rules](https://eel.is/c++draft/except.terminate) specify termination
when non-block static/thread initialization exits by exception;
[block-local initialization](https://eel.is/c++draft/stmt.dcl) can propagate and be
retried. **Actual synthetic reference probe result differs from the simple
termination expectation:** both non-block TLS and block-local TLS throwing
constructors were caught by a surrounding try on first access (exit42); a terminate
handler with exit86 was not reached. This session therefore does not claim a
reproduced TLS termination fault or resolve compiler conformance/deferred-init
behavior. The type trait, source exception boundary and CERT diagnostic justify
portable hardening independently of that inconclusive runtime probe.

Existing `MoveFaceTest::boxShadowObservation` covers injected observer throw and
Unresolved verdict, exact candidate geometry, receipt/confirmation, Part identity,
Undo/Redo and bypass (source inspected, **not run this session**). It does not
exercise constructor allocation failure, nested reporting failure, log failure,
TLS initialization failure or invalid event offset. Those require focused tests.
Existing diagnostics from included BRepTiming.h and BoxShadowValidator.h remain
visible and baseline-carried; this task neither silently drops headers nor expands
the proposed source-repair scope to unrelated baseline debt.

## Corrective design for approval — not implemented

1. **Analyzer correction first:** prepare an auditable vendor backport to pinned
   LLVM18.1.3 of the null-TypeLoc guard and upstream regression, with checksum/source
   provenance. Do **not** copy the upstream `isExpansionInSystemHeader` exclusion
   hunk: dependent headers must still be traversed. Preserve all 243 enabled checks,
   header filters, target flags, dependencies and gate exits. Retain the null-guard
   fixture outside system headers and a real Boost-header case. Keep a positive
   ordinary enable_if-to-constraints diagnostic control to prove the checker still
   works. This is a proposed reference-toolchain patch requiring explicit approval;
   pristine18.1.3 remains the tested toolchain today. If the null guard alone is
   insufficient, investigate further rather than excluding files. A broad toolchain
   upgrade is a separate decision and validation exercise. Do not spoof analyzer
   versions/provenance or bypass existing version-mismatch handling in gate.py.
2. **Observer hardening as a separate focused change:** add a trivially initialized,
   allocation-free thread-local failure mask/enum for constructor, observation,
   reporting and delivery failures. Each catch must actually record a failure;
   adding an inert statement to silence empty-catch is not a correction. Acquire
   potentially throwing Record storage within guarded block scope, not non-block
   TLS. Keep fallback operations noexcept without strings, streams or heap use.
   Review `last()` as well as `count()`/Trace: returning Record copies can allocate.
   Specify a diagnostic API that can signal unavailable data; do not merely move
   throwing initialization into an unguarded accessor. Preserve existing behavior
   for successful samples and per-thread independence. Prepare publication before
   mutating the last successful record and completion count, using proven noexcept
   swap/move commit where applicable; expose logging failure separately. Restore
   BRepTiming state on every path. No candidate, preview certificate or modeling
   acceptance change is allowed.
3. **Small numeric/index corrections:** typed infinity at cpp32; checked event
   offset before any iterator arithmetic at cpp77. Exercise zero, end, truncated
   detail vector and a nonrepresentable synthetic offset without huge allocation.
   Refuse only the observer sample when invalid. Keep the narrowing check enabled.
4. **Acceptance before closure:** focused fault tests for each observer boundary,
   allocation/reporting/logging failures and thread independence; rerun the
   existing Box observer production-equivalence test with the supported option.
   Verify the three identities disappear by real full-config analysis, retaining
   all include diagnostics and unchanged baseline JSONs. Re-run all eleven affected
   real compiler/tidy gates, the minimal crash and positive checker controls, then
   the pinned full quality route plus 96 quality regressions/eight ownership checks.
   Revalidate header-only selection/gates, fallback, missing-context exit2 and
   explicit inactive Qt reporting using the established Q3.4b scenarios. A remaining
   analyzer crash/missing context must still return2, new mandatory findings1.
   B2-F003 can close only after all reference acceptance criteria pass.

No item above is implemented or pre-approved by this investigation. The evidence
supports a narrow analyzer repair and observer hardening, not suppressions,
dependency/TU exclusions, baseline regeneration or weaker policies.

## Commands, receipts and limitations

Host artifact root `P=/tmp/opendesigner-ci-build/b3-q34c`; container root
`/build/b3-q34c`. Staged current source `/work`; scripts write receipts only into
that existing external build mount, not the worktree. Commands actually executed:

```bash
env OPENDESIGNER_CI_RUN_ID=b3-q34c-stage ci/local-ci.sh stage
# Historical configure: default image first, Boost reference image second.
env OPENDESIGNER_CI_RUN_ID=b3-q34c-pre-default \
 OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793:latest \
 ci/local-ci.sh container-action cmake -S /build/b3-q34c/pre-src \
 -B /build/b3-q34c/pre-default -G Ninja -DCMAKE_BUILD_TYPE=Release \
 -DOPENDESIGNER_BUILD_TESTS=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
env OPENDESIGNER_CI_RUN_ID=b3-q34c-pre-matched \
 OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest \
 ci/local-ci.sh container-action cmake -S /build/b3-q34c/pre-src \
 -B /build/b3-q34c/pre-matched -G Ninja -DCMAKE_BUILD_TYPE=Release \
 -DOPENDESIGNER_BUILD_TESTS=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
 -DOPENDESIGNER_ENABLE_BOX_SHADOW=ON
```

For each following command the host used
`env OPENDESIGNER_CI_RUN_ID=<unique-b3-q34c-id>
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34a:latest ci/local-ci.sh container-action`:

```bash
python3 /build/b3-q34c/individual.py
python3 /build/b3-q34c/historical.py matched
python3 /build/b3-q34c/probes.py
python3 /build/b3-q34c/minimal.py
bash -c 'export OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt;
 python3 /work/tools/quality/quality.py tidy --only tests/experimental/BoxShadowObservation.cpp --compile-db /build/compile_commands.json --out /build/b3-q34c/observer-gate.json --gate'
# default adapter uses OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793:latest:
python3 /build/b3-q34c/historical.py default
```

Individual script exact invocation recipe (repeat for each file in receipt table):

```python
import corpus, shutil, subprocess
source = '/work/tests/experimental/SectionVerifier.cpp'
entry = corpus.read_compile_db('/build/compile_commands.json')[source]
command = [shutil.which('clang-tidy'), '-quiet', '-config-file',
           '/work/.clang-tidy', source, '--', *corpus.parse_args_for(entry, source)]
proc = subprocess.run(command, cwd=entry['directory'], capture_output=True,
                      text=True, timeout=600)
```

All eleven Boost commands share these exact parsed flags:
`-DHAVE_FREETYPE -DHAVE_OPENGL_EXT -DHAVE_TK -DHAVE_XLIB -DOCC_CONVERT_SIGNALS
-isystem /opt/occt-7.9.3/include/opencascade -O3 -DNDEBUG -std=gnu++20`.
Box flags from its actual target: `-DHAVE_FREETYPE -DHAVE_OPENGL_EXT -DHAVE_TK -DHAVE_XLIB -DOCC_CONVERT_SIGNALS -DOPENDESIGNER_ENABLE_BOX_SHADOW -DQT_CORE_LIB -DQT_NO_DEBUG -I/work/tests/experimental -I/work/src -isystem /opt/occt-7.9.3/include/opencascade -isystem /usr/include/x86_64-linux-gnu/qt6/QtCore -isystem /usr/include/x86_64-linux-gnu/qt6 -isystem /usr/lib/x86_64-linux-gnu/qt6/mkspecs/linux-g++ -O3 -DNDEBUG -std=gnu++20 -fPIC`. Compiler
commands substitute `clang++ -fsyntax-only` with the same source and flags.
Minimal commands: `clang++ -std=c++20 -fsyntax-only /build/b3-q34c/minimal.cpp`
and `clang-tidy -quiet -config-file /work/.clang-tidy /build/b3-q34c/minimal.cpp
-- -std=c++20`. Historical script puts archived tools/quality first on sys.path,
sets its historical manifest, builds that corpus, reads its configured DB and
calls unmodified `tidy.measure(..., only=<the twelve paths>, jobs=1)`, then
`gate.check_list(..., class_key='tier', current_versions=corpus.tool_versions(),
failures=report['failures'])` against archived tidy.json. The script wrapper exits0;
the actual recorded gate result is2. No mocked compiler/analyzer/parser is used.

Receipts: individual.json plus twelve raw .stdout/.stderr pairs, compiler.json
and twelve compiler stderr files; historical-default.json/historical-matched.json;
observer-gate.json; command-comparison-{default,matched}.json; minimal.json and
raw stack; scripts/semantic fixtures under the same root. Host logs
`/tmp/b3-q34c-*.log`. They are local, ephemeral supporting receipts; durable
conclusions, exact signatures, reproduction pattern and commands are in this file.

Versions were checked with /etc/os-release, Python/CMake/clang-tidy --version,
qmake6 -query QT_VERSION, dpkg-query for Boost and Standard_Version.hxx. The
first kernel version probe used rg, absent in the image (exit127); a Python read
confirmed OCC_VERSION_COMPLETE 7.9.3. This was an invocation issue, not analyzer
failure. Final `env OPENDESIGNER_CI_RUN_ID=b3-q34c ci/local-ci.sh cleanup` exited0;
`podman ps -a --format '{{.Names}} {{.Status}}'` was empty after all task runs.
Automatic per-run removal also completed; no pre-existing containers were present.

Intentionally not run: full pinned quality route, 96 quality regressions, eight
ownership checks, model build, CAD CTest, sanitizer, physical KDE/Wayland/HiDPI
or mixed-DPI acceptance. This documentation/investigation task changes no
implementation. Qt>=6.11 runtime and other platforms remain unvalidated. No
replacement LLVM build or proposed source correction was tested. Synthetic TLS
results cannot establish an actual Record failure; failure-injection acceptance
remains future work. No push, PR, Q4, baseline regeneration or private-file edits.
CLI timing is recorded in LOCAL_AI_TASK_TIMES.csv with measured session timestamps;
configure/syntax/analyzer durations above are command receipts, not an application
build time or a regression-suite total. Build/test CSV aggregates remain not
measured because no application build or regression suite ran.
