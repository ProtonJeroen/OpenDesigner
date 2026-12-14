# B3-Q3.4d.2 — Fourteen experimental diagnostic identities

Read-only classification of sources at `94ad93f`; no source in this inventory
was changed. Branch `refactor/v0.5.7-b3q3-header-analysis`, session2026-12-14.
All proposed corrections below require maintainer approval and separate work.

## Measurement and severity

A fresh pinned, patched-analyzer sweep over the same eleven experimental TUs
completed with **zero analyzer failures**, exit1, in106.228s. It reports649
occurrences /70 identities: **14 mandatory identities /23 mandatory occurrences**,
plus56 informational identities /626 occurrences. Every mandatory row, count,
line and message-digest set equals the Q3.4d.1 report. Each inventory source is
byte-identical to94ad93f. This classification does not make the gate clean.

**All fourteen are clang-tidy warnings, policy TierM (blocking).** The assessment
column distinguishes demonstrated risk from a generic guideline diagnostic; it
neither downgrades severity nor suppresses or baselines anything. No runtime fault
was manufactured or inferred solely from static output. Counts distinguish
multiple variables/messages on one line from multiple diagnostic identities.
Paths below are relative to tests/experimental/; full identity is
`tests/experimental/<file>:<check>`.

| File:line(s) | Check | Occurrences | Assessment | Proposed correction |
| --- | --- | ---: | --- | --- |
| SectionCapCorrespondence.cpp:95 | `cppcoreguidelines-init-variables` | 4 | Defensive initialization / low demonstrated runtime risk. Four scalar output parameters (first,last,pfirst,plast), all on line95. Non-null 3D/pcurve checks precede domain reads; pinned OCCT writes ranges on successful returns. No uninitialized read established. | Initialize consumer outputs to typed double NaN, retain non-null/finite/domain equivalence checks and fail closed. Add missing-carrier/pcurve tests; never default failed evidence into acceptance. |
| SectionEvidenceConsumer.cpp:76 | `cppcoreguidelines-init-variables` | 2 | Defensive initialization / low demonstrated runtime risk. first,last are BRep_Tool::Curve output parameters; non-null/identity checks precede finite/domain reads. Pinned Curve writes both outputs, including its null path. | Explicitly initialize outputs (prefer invalid NaN sentinel for consumer evidence), preserve finite/range refusal and tests for missing/unsupported carriers. |
| SectionFaceDomain.cpp:16,29 | `bugprone-easily-swappable-parameters` | 2 | API order hazard / moderate maintenance risk. classify and winding take adjacent Rational x,y. All inspected callers use the intended X/Y order; no swapped call or wrong classification reproduced. | Pass a named ExactPoint/XY value, or distinct coordinate wrappers, so argument ordering is structural. Update private helpers/callers and asymmetric X/Y regressions; renaming alone would not correct the hazard. |
| SectionMetamorphicTest.cpp:89 | `bugprone-narrowing-conversions` | 1 | Bounded conversion / low current runtime risk. offset<size of original.uses; rotated is a same-size copy. The tested vector offset is valid; no overflowing conversion or invalid iterator reproduced. | Use the vector difference_type for the rotation offset after a documented bound/representability check, or an equivalently typed iterator loop. Keep the cyclic-start invariance assertion unchanged. |
| SectionMetamorphicTest.cpp:23,24 | `cert-err58-cpp` | 2 | Startup exception boundary. plane has a possibly-throwing OCCT constructor but fixed valid axis; no constructor fault reproduced. base is a namespace vector with real allocation before main, so allocation failure cannot reach main's catches. | Construct fixture context in the existing guarded main/test flow, or guarded block-local accessors. Keep fixed plane and all six point values/order; merely replacing vector with array does not prove all OCCT initialization noexcept. |
| SectionPrismDomains.cpp:8 | `bugprone-implicit-widening-of-multiplication-result` | 1 | Bounded index arithmetic / low risk for current calls, latent unchecked helper precondition. Signed i*3 is widened to frame.at size_type. All callers pass slots1,2,3; frame length is checked, but slot range is not enforced inside helper. | Check slot in [0,3] before arithmetic; use a named frame-slot type and size_t multiplication only after validation. Preserve .at refusal and exact Rational frame semantics. |
| SectionPrismDomains.cpp:54 | `cppcoreguidelines-init-variables` | 1 | Exhaustive branch assignment / no current uninitialized use identified. FaceRole role receives Top,Bottom,Wall on every branch reaching the later read; exception paths leave via existing handlers. | Express the proven role as one initialized const result of the same top/bottom/wall choice. Retain wall ownership/ambiguity refusals; do not insert an arbitrary default to hide missing branches. |
| SectionPrismDomainsTest.cpp:77 | `cppcoreguidelines-init-variables` | 2 | Output-parameter guideline finding / no uninitialized read. first,last receive CurveOnSurface outputs; the fixture checks the returned line and never reads the two scalars afterward. | Value-initialize the unused output temporaries. Preserve intentionally invalid pcurve orientation and refusal assertion. |
| SectionPrismVerifier.cpp:97 | `bugprone-easily-swappable-parameters` | 1 | API role hazard / moderate maintenance risk. other(t,e,f) accepts size_t edge and face IDs. Current calls pass cap edge first and cap face second; ownership is checked, but equal integer types permit accidental swapping. | Use distinct EdgeIndex/FaceIndex argument types (or an explicit named edge-use/owner object). Add a negative compile-time/type control and asymmetric adjacency tests. Keep ownership certification checks. |
| SectionPrismVerifier.cpp:29 | `bugprone-implicit-widening-of-multiplication-result` | 1 | Bounded index arithmetic / low risk for present callers, latent unchecked indexing if helper is misused. Signed i*3 precedes size_t indexing; current calls use slots0..3 and require twelve frame values. | Validate slot range before multiplying and use a typed unsigned index after validation, preferably named frame slots. Keep twelve-value evidence check and exact arithmetic; no unchecked signed cast. |
| SectionPrismVerifier.cpp:60 | `bugprone-narrowing-conversions` | 1 | Proven bounded conversion / low current runtime risk. t.faces(i+1) takes Standard_Integer. sourceGate limits faces to5..66 and topology verifies claims.size()==faces.Extent before this loop; i+1 is representable. | Use an OCCT-typed Face index loop, or make the existing range proof explicit before a checked conversion. Retain the5..66 face budget and exact claims/cardinality assertions. |
| SectionPrismVerifierTest.cpp:89 | `cppcoreguidelines-init-variables` | 2 | Output-parameter guideline finding / no uninitialized read. a,z are CurveOnSurface outputs, the line handle is checked, and these scalars are not consumed afterward. | Value-initialize a,z; preserve shifted-pcurve tampering and the rejection assertion. |
| SectionVerifier.cpp:97 | `cppcoreguidelines-init-variables` | 2 | Defensive initialization / low demonstrated runtime risk. first,last are Curve outputs, with returned line/location checked before finite/domain reads; pinned Curve fills both outputs. | Explicit invalid-sentinel initialization while retaining all non-null, finite, orientation and strict-domain checks. Add missing-carrier negative evidence without weakening refusal. |
| SectionVerifierTest.cpp:25 | `cert-err58-cpp` | 1 | Formal startup exception boundary / low demonstrated runtime risk. Fixed valid gp_Pln/gp_Dir construction is not declared noexcept; no invalid direction or startup exception was reproduced. | Construct/access the plane under the existing main try handlers using local fixture context or guarded function-local storage. Preserve plane origin/axis and test lifetime. |

## Evidence supporting the classifications

- Pinned [OCCT7.9.3 BRep_Tool.cxx](https://github.com/Open-Cascade-SAS/OCCT/blob/a016080bf6738d6aeae020badee4e888ad1540a5/src/BRep/BRep_Tool.cxx)
  was inspected at the same commit as ci/occt-dependency.sh. Curve writes both
  range outputs on a found carrier and initializes them on its null return.
  CurveOnSurface's supported successful paths obtain range outputs before
  returning a usable pcurve. The consumers check non-null handles before reading
  domains; the two tamper fixtures never use those scalar outputs. These facts
  distinguish output-parameter initialization warnings from proven reads of
  indeterminate memory. They do not waive TierM or justify suppressions.
- SectionPrismDomains.cpp:55–63 has top/bottom/else assignments; every branch
  reaching side.role comparison initializes role. A failure in wall ownership
  leaves via an exception handler, not a read of role.
- Frame helper callers in SectionPrismDomains.cpp use literal1,2,3; callers in
  SectionPrismVerifier.cpp use literal0,1,2,3. There is no demonstrated signed
  multiplication overflow in the present call graph. Guarding the helper's
  precondition would make that proof local and protect future callers.
- SectionPrismVerifier.cpp:109 and146 call sourceGate before topology;
  sourceGate:51 bounds faces5..66. topology:56 binds claim cardinality to the
  OCCT face map before size_t iteration:59. The reported narrowing at60 is
  representable under these preserved constraints.
- SectionFaceDomain.cpp's classify/winding calls use X then Y, including
  asymmetric slab/exterior probes. SectionPrismVerifier.cpp's other calls at129
  and162 pass edge then cap-face indices. Inspected correct calls do not remove
  the same-type API maintenance hazard.
- SectionMetamorphicTest.cpp:88–90 bounds each cyclic rotation offset by the
  original vector's size and rotates a same-size copy. This is different from
  the observer's event offset, which may become invalid after detail truncation.
- SectionVerifierTest.cpp already has Standard_Failure/std::exception main
  catches; SectionMetamorphicTest runs beneath that main. Namespace dynamic
  initialization occurs before those handlers can govern fixture construction.
  No termination or startup-failure experiment was run for these unchanged files.

## Digest inventory

Exact message-digest sets from the current real report, retained for identity
comparison without the gate's truncated first-message sample:

| Identity | Message digests |
| --- | --- |
| `tests/experimental/SectionCapCorrespondence.cpp:cppcoreguidelines-init-variables` | 295761005936, 5afd6ef92bd6, 81fd2021c054, e97a599aebef |
| `tests/experimental/SectionEvidenceConsumer.cpp:cppcoreguidelines-init-variables` | 295761005936, e97a599aebef |
| `tests/experimental/SectionFaceDomain.cpp:bugprone-easily-swappable-parameters` | 5d7d873d5a31, 8d865d06f1b0 |
| `tests/experimental/SectionMetamorphicTest.cpp:bugprone-narrowing-conversions` | 17032150b4ce |
| `tests/experimental/SectionMetamorphicTest.cpp:cert-err58-cpp` | 3de7858a7474, bafd4633fbe5 |
| `tests/experimental/SectionPrismDomains.cpp:bugprone-implicit-widening-of-multiplication-result` | 0def0d419951 |
| `tests/experimental/SectionPrismDomains.cpp:cppcoreguidelines-init-variables` | 2840b268373d |
| `tests/experimental/SectionPrismDomainsTest.cpp:cppcoreguidelines-init-variables` | 295761005936, e97a599aebef |
| `tests/experimental/SectionPrismVerifier.cpp:bugprone-easily-swappable-parameters` | 12f7050f5494 |
| `tests/experimental/SectionPrismVerifier.cpp:bugprone-implicit-widening-of-multiplication-result` | 0def0d419951 |
| `tests/experimental/SectionPrismVerifier.cpp:bugprone-narrowing-conversions` | e0e44cde631e |
| `tests/experimental/SectionPrismVerifierTest.cpp:cppcoreguidelines-init-variables` | 567c6bfbcd7f, 90695b0e859b |
| `tests/experimental/SectionVerifier.cpp:cppcoreguidelines-init-variables` | 295761005936, e97a599aebef |
| `tests/experimental/SectionVerifierTest.cpp:cert-err58-cpp` | 3de7858a7474 |

## Reproduction and follow-up

Inside image opendesigner-ci-occt793-q34d:latest, with staged corpus manifest and
real /build/compile_commands.json:

```bash
export OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt
python3 /work/tools/quality/quality.py tidy --only \
 tests/experimental/SectionCapCorrespondence.cpp \
 tests/experimental/SectionCapCorrespondenceTest.cpp \
 tests/experimental/SectionEvidenceConsumer.cpp \
 tests/experimental/SectionFaceDomain.cpp \
 tests/experimental/SectionMetamorphicTest.cpp \
 tests/experimental/SectionPrismDomains.cpp \
 tests/experimental/SectionPrismDomainsTest.cpp \
 tests/experimental/SectionPrismVerifier.cpp \
 tests/experimental/SectionPrismVerifierTest.cpp \
 tests/experimental/SectionVerifier.cpp \
 tests/experimental/SectionVerifierTest.cpp \
 --compile-db /build/compile_commands.json --workers 2 \
 --out /build/b3-q34d2/inventory.json --gate
```

Expected/current exit1 is the unchanged mandatory gate. Raw console log and
normalized report are under /tmp/opendesigner-ci-build/b3-q34d2/inventory.*;
command/timing receipt is quality_cases.json. All243 checks, dependencies and
attribution filters remain enabled as configured. No file was dropped to obtain
this inventory. Included header findings remain in the full report.

Recommended future order: guarded startup fixtures; explicit safe output/role
initialization; locally checked typed indices/frame slots; then semantic parameter
types. Each approved correction needs narrow positive/negative/tamper tests,
unchanged geometry/certification/tolerance assertions and a fresh real gate. Any
formal false-positive assessment remains blocking until an approved source
correction resolves it under current policy. No changes were made here.
