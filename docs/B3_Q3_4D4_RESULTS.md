# B3-Q3.4d.4 — Whole-section diagnostic corrections

Reviewed scope [14 identities and 23 occurrences](B3_Q3_4D2_DIAGNOSTIC_CLASSIFICATION.md)
at `5367987` on `refactor/v0.5.7-b3q3-header-analysis`, 2026-12-14.
The earlier inventory and observer tests remain historical evidence.

## Source decisions

All C++ changes are under `tests/experimental/`. Counts refer to the original
eleven-file measurement. No diagnostic motivated a change to the geometric
acceptance criteria.

| Package | Identities / occurrences | Correction and regression evidence |
| --- | ---: | --- |
| 4a | 2 / 3 | SectionVerifierTest and SectionMetamorphicTest construct their XY planes on first use inside the guarded flow. The six-point vector is local to the metamorphic suite. An invalid direction exercises the OCCT handler. A simulated allocation failure immediately before vector construction exercises the standard exception handler. |
| 4b | 5 / 12 | SectionCapCorrespondence, SectionEvidenceConsumer and SectionVerifier initialize consumed ranges to double quiet NaN. Null, finite, exact trim and orientation checks remain. SectionPrismDomainsTest and SectionPrismVerifierTest value-initialize unused outputs. Cases include a missing line, NaN range, circular pcurve, reversed and shifted pcurves. A malformed cap can be refused during source validity checking before range extraction. |
| 4c | 1 / 1 | SectionPrismDomains derives a const role from the boundary indices. Normal construction and unique wall ownership remain mandatory. All three role corruptions fail. Missing and duplicate wall assignments can fail earlier in boundary verification. |
| 4d | 2 / 2 | SectionPrismVerifier.h names O/U/V/N and checks the signed slot before unsigned multiplication. Both readers keep their own twelve-coefficient check. Tests cover offsets 0/3/6/9, invalid slots −1 and 4, both int extremes and short/oversized evidence. |
| 4e | 2 / 2 | Each cyclic offset is the difference of iterators into the original vector. All five rotations of its equal-sized copies retain the signed area. SectionPrismVerifier traverses one-based Standard_Integer map entries and derives zero-based claim indices. Compile-time checks pin the existing budget at 4/5/66/67. |
| 4f | 2 / 3 | SectionFaceDomain uses named ExactPoint coordinates for the OCCT and independent half-open winding probes. A 16 × 2 cap distinguishes transposed coordinates. SectionPrismVerifier takes distinct one-based edge and zero-based face wrappers. A reversed signature is statically non-invocable. Both cap lookups still check owners and incorrect wall connections remain adverse cases. |

No new modeling algorithm, relaxed tolerance or fallback certificate was introduced.
Producer status flags still cannot establish acceptance. Full material semantics
remain unresolved even for certified boundaries and nominal domains. Timing below
measures validation cost only. No comparative performance benchmark was run.

## Reproduction

The existing reference build had box shadow and required quality contexts ON.
The pinned image used clang-tidy 18.1.3 nullguard1, SHA-256
`d4a4a76ecc8d666c389a120a077f78e1490e302719b91e733a1009a201527f51`.
The configured check inventory was 243. Use a distinct run ID per concurrent action.

```bash
export OPENDESIGNER_CI_RUN_ID=b3-q34d4
export OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest
ci/local-ci.sh stage
ci/local-ci.sh container-action cmake --build /build --target OpenDesignerSectionVerifierExperiment OpenDesignerQualityCoverage -j4
ci/local-ci.sh container-action ctest --test-dir /build -R '^experimental-whole-section-lines$' --output-on-failure -j2
ci/local-ci.sh container-action bash -c 'for point in INVALID_AXIS FAIL_BASE; do env OPENDESIGNER_SECTION_TEST_$point=1 /build/OpenDesignerSectionVerifierExperiment >/dev/null; rc=$?; echo "$point exit $rc"; test "$rc" = 1 || exit 2; done'
for mode in warnings tidy; do
  OPENDESIGNER_CI_RUN_ID=b3-q34d4-$mode ci/local-ci.sh container-action env \
    OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt \
    python3 /work/tools/quality/quality.py "$mode" --only \
    tests/experimental/Section{CapCorrespondence,CapCorrespondenceTest,EvidenceConsumer,FaceDomain,MetamorphicTest,PrismDomains,PrismDomainsTest,PrismVerifier,PrismVerifierTest,Verifier,VerifierTest}.cpp \
    --compile-db /build/compile_commands.json --workers 2 --out /build/b3-q34d4-$mode.json --gate
done
```

Final sweeps used the same commands with `-final` appended to each mode's run
ID and output stem. The staged linked worktree printed a Git revision lookup
error. The tracked manifest, source fingerprints and real compilation database
supply selection evidence. The following check exercises header discovery.

```bash
OPENDESIGNER_CI_RUN_ID=b3-q34d4-header ci/local-ci.sh container-action env \
  OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt \
  python3 /work/tools/quality/quality.py select --only tests/experimental/SectionPrismVerifier.h \
  --compile-db /build/compile_commands.json --workers 2 --out /build/b3-q34d4-header.json
```

## Execution results

- Incremental build and coverage attestation passed three times in 12.453,
  4.203 and 5.343 seconds. Subsequent builds covered the new face-count cases,
  exact probe expressions and final slot, role and test refinements.
- Each corresponding whole-section CTest passed 1/1 with zero failures.
  Host command walls were 2.292, 3.868 and 3.858 seconds. The final CTest
  duration was 3.62 seconds with the unchanged 30-second budget.
- Both failure controls passed in 0.260 seconds total. The executable returned
  1 with the zero-norm gp_Dir error and 1 with std::bad_alloc. The second
  failure is injected and does not simulate general memory exhaustion.
- Final run recorded 36 metamorphic cases, zero disagreements, seven tamper
  refusals and 2016/2016 pairs verified at 64 uses. It also recorded 13 cap
  refusals, 12 prism refusals, seven adverse domain geometries and 16 rejected
  witness changes in each of three domain fixtures. The 5-face triangle reached
  extraction but remained unsupported. The 66-face segmented prism certified
  its boundary with 64 walls and unresolved material. Both sides refused the
  67-face input at the budget check.
- Initial compiler and tidy measurements passed in 13.964 and 105.668 seconds.
  Compiler warnings were zero. All 630 tidy occurrences were informational.
  The final compiler run passed in 14.231 seconds with zero warnings and zero
  failures across the eleven files.
- Header selection passed in 59.320 seconds. SectionPrismDomains, SectionPrismDomainsTest,
  SectionPrismVerifier and SectionPrismVerifierTest each contributed one context.
  All four consumers are in the measured eleven. Selection reported 150 inventory
  units, no errors, exclusions or fallback and one explicitly inactive Qt 6.11
  cross-screen target on Qt 6.4.2.
- Final tidy passed in 107.352 seconds, exit 0. The eleven units exactly match
  the earlier inventory. All 243 checks were enabled. Zero failures, crashes,
  mandatory identities or mandatory occurrences. Comparing the archived
  `/tmp/opendesigner-ci-build/b3-q34d2/inventory.json` against
  `/tmp/opendesigner-ci-build/b3-q34d4-tidy-final.json` confirmed that none of
  the 14 original mandatory identities (23 occurrences) remains at any tier.

## Separate informational inventory

No additional pre-existing mandatory finding surfaced. All 56 previous Tier I
identities remain measurable. Final informational total is 57 identities and
628 occurrences, compared with 56 and 626 before this task.

- New `performance-enum-size` at SectionPrismVerifier.h line 8 occurs once per
  consumer (four reports of one declaration). The scoped enum preserves the
  full int domain so that negative and extreme slots reach the check intact.
  Narrowing its representation could wrap invalid values into valid slots.
- The 66-face test adds one `performance-inefficient-vector-operation` at
  SectionPrismVerifierTest.cpp line 45 for building the segmented polygon.
  The same identity already occurs in the trial timings vector. This is
  test setup outside the measured verification stages.
- Splitting the three consumed range declarations removes one
  `readability-isolate-declaration` occurrence from each of SectionVerifier,
  SectionEvidenceConsumer and SectionCapCorrespondence.

All advisories remain visible. No baseline edits, suppressions or filter changes.

## Limits and cleanup

Compared all nine JSONs and the baseline README byte for byte with 5367987.
No changes to src/, CMake, quality tooling, .clang-tidy, CI or the analyzer.
`ci/local-ci.sh cleanup` exited 0 and `podman ps -a` listed no containers.
Timing CSV sums measured command walls within each category. Concurrent gate
durations overlap. The elapsed task duration is recorded separately.

This focused task did not run full reference acceptance, the 96 quality harness
tests, eight ownership checks, other CAD tests, sanitizers, hosted GitHub,
physical Kubuntu/Fedora KDE/Wayland, HiDPI/mixed-DPI or Qt 6.11 runtime tests.
B2-F003 stays open pending separate complete reference acceptance.
