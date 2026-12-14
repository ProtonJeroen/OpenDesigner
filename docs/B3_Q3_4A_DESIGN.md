# B3-Q3.4a corrective design

Persisted before implementation, 2026-12-14; baseline `abef375`, branch
`refactor/v0.5.7-b3q3-header-analysis`. This implements the user's authorized
coverage correction, with the approved B3-Q3 selection and gate contract retained.

## Classification and real contexts

Q3.4 identifies 13 absent compile commands. Eleven Boost experiment sources are
missing their actual header dependency; install `libboost-dev` in the reference
quality layer and Quality workflow so CMake creates their existing real target.
BoxShadowObservation.cpp gets its existing supported real context by configuring
the quality build with `OPENDESIGNER_ENABLE_BOX_SHADOW=ON`. Preserve the ordinary
runner's OFF default and allow an explicit override; do not modify C++ sources or
invent database entries. Feature-enabled search paths also resolve the two inactive
literal include uncertainties. Keep all distinct configured command contexts.

CommandPanelCrossScreenTest.cpp is different: its target intentionally requires
Qt Widgets >= 6.11, while the reference toolkit is 6.4.2. Do not fabricate a Qt
6.4.2 context or claim that test ran. CMake must explicitly attest that this unit
is inactive for the current configuration; absence of a command by itself is never
proof of inactivity. Boost absence, disabled tests and unexpected absent commands
remain genuine missing coverage. Only the known platform/toolkit gate is attested.

## Configuration coverage metadata

Add a small CMake build target when compilation-database export is enabled. It
writes `quality-coverage.json` next to the real database after configuration, using
a CMake script, with schema, source root, database path/hash, hashed configure
inputs (root CMakeLists, coverage module/writer, configured descriptor, CMakeCache,
Qt Widgets configuration/version metadata), and explicit inactive-unit records
with observed toolkit version and reason. A configure-generated descriptor supplies
the records from the actual CMake condition. The writer copies that descriptor's
records rather than inferring inactivity from command absence. No baseline list is
consulted. An active command conflicting with an inactive record is an error.

The selection planner auto-discovers this sidecar and verifies its binding and
input hashes. Missing metadata grants no exception; malformed/stale/conflicting
metadata is an infrastructure error. Fingerprints include metadata and its inputs,
so a changed option, toolkit, descriptor or database invalidates shared selection.
No sidecar is required for existing ordinary fixtures with complete compile DBs.

Reports retain the measured corpus definition and list `inactive_units` separately
with reasons/provenance; dependency discovery and fallback analyzer targets use
the current configured active units. This is explicit configuration scope, not a
corpus exclusion or baseline-known-failure waiver. A directly changed inactive TU
returns exit 2 (requires its supported configuration). A changed header must still
have an active compiler-proven consumer; inactive-only headers, unknown contexts,
scanner failures and malformed inputs retain exit 2. Headers with active consumers
can validate those configurations while the inactive target remains disclosed.
No claim is made for all platforms or all preprocessor configurations.

Missing added/modified header paths are rejected before expensive discovery.
Collapse duplicated missing-context prose while retaining the path and discovery
failure. Preserve rename/delete fallback, all supported contexts, strict compiler
scanner behavior, stale-manifest rejection, infrastructure > mandatory precedence,
identity/digest/version gates, worker/time limits and advisory formatting.
Bump the selection schema for the explicit scope fields.

## Regression and execution plan

Add focused cases for a valid current inactive attestation, missing sidecar,
stale DB/config/metadata, active/inactive conflict, malformed/unknown inactive
records, changed inactive TU, active versus inactive-only changed headers, and a
nonexistent header preflight. Test metadata production with real CMake on a tiny
fixture. Use real compiler/tidy gates for a clean header-only fixture and for a
new mandatory header diagnostic; retain genuinely missing-context exit 2 even
when a failure is in a synthetic baseline. Preserve all prior 60 selftests,
8 runner regressions and 19 selection tests, and run the expanded suites.

Verify the reference dependency layer and toolchain; configure/build incrementally
(maximum -j4), generate metadata, inventory all 149 measured TUs as either real
contexts or explicitly inactive. Demonstrate real project leaf-header warning and
tidy gates on a shared successful manifest. Verify an intentionally inactive-only
header and a genuinely missing context still refuse. Run relevant full metrics
and architecture checks; do not rerun unrelated CAD CTest or manual GUI suites.
Record exact commands, counts, timings, residual limitations and unchanged baseline
JSONs in the result/handover, append one measured CSV row, and commit locally.
No push, PR, C++ production edits, Q4, baseline regeneration or gate-policy change.

The nine declaration-only and 22 include-failure metric observations from Q3.4
remain a separate metrics-attribution topic; do not change metric identities or
standalone-header parsing as part of this selection correction.

Implementation refinement, persisted before adding the check: quality configure
will explicitly require its real context prerequisites (tests, Boost and Box
Shadow enabled) through an opt-in CMake flag. Ordinary builds keep optional target
semantics. This makes an old image without Boost fail with an install/rebuild
remedy before it can enter no-scope baseline-known-failure handling. The planner
still refuses genuine missing commands in arbitrary supplied configurations.

Reporting refinement, persisted before implementation: ordinary CLI selection and
analyzer output must print every inactive-unit path/reason as well as retaining
it in JSON. This avoids an undisclosed scope change for local commands without
`--out`; it does not change selection or any gate status.
