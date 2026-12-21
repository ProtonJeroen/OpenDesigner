# Code Quality Refactoring Plan — Phase A4 prioritisation and controlled implementation roadmap

Status: **A4 planning deliverable. No production source, test, `CMakeLists.txt`,
formatting, tidy-fix, quality-gate, tolerance, certification-gate, kernel-policy, version or
P3B change was made in this phase.** Every statement below is either a measurement recorded in
`docs/CODE_QUALITY_BASELINE.md` (A3), a source reference read in the A4 session, or a proposal
explicitly labelled as such.

- Branch: `audit/v0.5.7-a4-prioritisation-plan`, baseline `develop` @ `ce756f4` (PR #91, A3
  merge, 2026-12-04T19:06:25Z).
- Deliverable name deviation: the audit plan's A4 row named `docs/CODE_QUALITY_FINDINGS.md`;
  the A4 brief asked for `docs/REFACTORING_PLAN.md`. Following the A2 precedent, the delivered
  name is authoritative and the plan row is updated in `docs/CODE_QUALITY_AUDIT.md` §5.
- Inputs: `docs/CODING_STANDARDS.md` (A1), `docs/ARCHITECTURE_AUDIT.md` (A2),
  `docs/CODE_QUALITY_BASELINE.md` (A3, especially §18), `docs/CODE_QUALITY_AUDIT.md`.

---

## 1. Executive summary

1. **The audit found no correctness defect.** 172 unique GCC + 21 unique clang diagnostics
   contain zero correctness-class findings; the clang ASan+UBSan+Leak run over 188 registered
   tests produced **zero sanitizer reports**; the include graph is acyclic; the geometry kernel
   is Qt-free. The programme's purpose is maintainability and validation reliability, not
   bug-hunting.
2. **One open validation defect blocks confidence**: `command-panel-positioning` and
   `command-panel-positioning-hidpi` fail with `numeric input did not acquire focus` in four
   independent environments (A3-F007). Until its root cause is known, every future headless
   full-suite run carries two permanent failures, and the open D3 mixed-DPI item cannot be
   separated from it (A3-H004). This is **P0**.
3. **The dominant maintainability cost is one class, not many modules.** `CadViewport` holds
   model state, history, session state, selection state, renderer handles and Qt widgets in
   one widget class (A2-F002), defined across 22 translation units (A3-F013). A2-F001 is
   reframed: 21 of 23 includers of `src/CadViewport.h` are out-of-class definition files, so
   this is a single-class-split problem, not a module-coupling problem.
4. **Complexity is concentrated and mostly justified.** Median production function: 9 lines,
   CCN 3, depth 2. 47 functions exceed 80 lines, 87 exceed CCN 15, 105 exceed depth 6. A3 §4.9
   separates necessary mathematical complexity from avoidable implementation complexity; A4
   acts only on the latter, and only where a named regression test already guards the behaviour.
5. **The biggest measurable gap is branch coverage: 77.63 %** (4,406 uncovered production
   branches) against 93.82 % line coverage. Those branches are the refusal and fallback paths
   the architecture principles require. Raising them is worth more than any complexity
   reduction.
6. **Quality gates must be incremental, not blanket.** 11,139 unique clang-tidy findings of
   which 8,262 come from four checks that conflict with project convention, and 68,409 lines of
   clang-format drift over 143 of 198 files, mean a whole-tree gate would be noise. The policy
   is **no new regressions** plus a shrinking explicit baseline, never blanket `-Werror` and
   never a bulk reformat.
7. **Implementation is a sequence of 11 small, independently revertable packages (B0–B10)**,
   each with its own acceptance criteria, guarding tests, rollback and re-measurement. B0 is
   the validation environment; the `CadViewport` split is last and is never a rewrite.

---

## 2. How to read this document

| Section | Content |
|---|---|
| 3 | Consolidated findings register with dispositions |
| 4 | Prioritisation rationale and the do-not-touch list |
| 5 | P0: validation environment (A3-F007 investigation matrix, libasan resolution) |
| 6 | P1: permanent quality controls (gate tiers, baselining, changed-code-only) |
| 7 | Reproducible metrics mechanism |
| 8–12 | Refactoring designs: session invariants, geometry, MainWindow, CadViewport, tests |
| 13 | Local AI maintainability |
| 14 | Implementation phases B0–B10 with dependency graph |
| 15 | Definition of Done and proportional validation |
| 16 | Answers to the A3 and A2 question lists |
| 17 | Decisions requiring maintainer approval |
| 18–19 | Preserved constraints, limitations of this plan |

Every finding keeps its original ID (A1-…, A2-F…/H…/R…/Q…, A3-F…/H…). No ID is renumbered
and no finding is silently closed.

---

## 3. Consolidated findings register

Dispositions used: **P0** fix before anything else · **P1** implement during the programme ·
**P2** readability work in the programme · **P3** deferred but scheduled · **incr** address
during future feature work · **mon** monitor only · **acc** accept with documented justification
· **inv** investigate further · **env** environmental, not a code defect.

### 3.1 Validation and environment (highest priority)

| ID | Evidence | Risk | Disposition |
|---|---|---|---|
| A3-F007 | `command-panel-positioning` + `-hidpi` fail with `numeric input did not acquire focus` in `build-san` (clang, sanitizers on), `build-audit` (GCC, none), `build-cov`, and the pre-existing `build/` tree — four environments, identical message | Every headless full-suite run carries 2 permanent failures; masks D3 (A3-H004); erodes "the suite is green" as a release signal | **P0**, root cause first (§5) |
| A1-S1 / A3-F009 | `g++ -fsanitize=address\|undefined` fails to link on Fedora 45 (`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`); the clang route works and is clean | The GCC sanitizer path is unavailable on the host, so sanitizer coverage depends on one compiler | **P0** resolution by decision, not by host surgery (§5.4) |
| A3-F003…F006 | Methodology corrections: `--compile-commands-dir` rejected, `run-clang-tidy --header-filter` rejected, `clang-format --dry-run -W` rejected, no-database tidy runs produce artefacts, TU multiplication inflates counts 5.5×/2.2×, `SpaceAroundOperators` key invalid | Wrong recipes produce wrong baselines | **acc** — already recorded; encoded in the B1 measurement script |
| A1-CSV | `docs/LOCAL_AI_TASK_TIMES.csv` line 24 parses as 34 fields (unquoted commas) | Append-only rule forbids rewriting history; a naive parser mis-reads one historical row | **acc** with documented justification; new rows quote correctly |
| A1-DOC | `AGENTS.md` still states `develop` HEAD is `5ad48c6` | Stale fact in the file every agent reads first | **incr** — correct in the next commit that touches `AGENTS.md` for another reason |
| A1-L1 | `docs/OCCT_KERNEL_POLICY.md` says "Open CASCADE Public License" while upstream ships `LICENSE_LGPL_21.txt` + `OCCT_LGPL_EXCEPTION.txt` | Legal wording, not behaviour | **inv** — maintainer decision on wording; kernel policy itself frozen |
| D3 | Mixed-DPI multi-monitor remains open; A3-H004 hypothesises a shared root cause with A3-F007 | Physical acceptance gap | **inv** — needs Fedora KDE/Wayland with real HiDPI; not closable headlessly |

### 3.2 Architecture

| ID | Evidence | Correctness risk | Maintainability impact | Disposition |
|---|---|---|---|---|
| A2-F001 → A3-F013 | 943-line header, 76 public signatures, 232 `CadViewport::` definitions across 22 files; include fan-in 23; `src/MainWindow.cpp` is the only consumer (5 refs) | None observed | Every private-layout change recompiles 7 binaries and invalidates 34 friend fixtures (R1) | **P3**, incremental extraction only (§11) |
| A2-F002 | Model state (`CadViewport.h:897`), history (`:909/:910`), session (`:683`), OCCT handles (`:872-875`), Qt widgets (`:702-790`) co-located in one widget class | None observed | Dominant context cost for interactive work; the reason session tests are expensive | **P3**, and the reason B2 (session) precedes B8 |
| A2-F003 | 21 non-UI files include `src/CadViewport.h` — all of them out-of-class definition files | None | Change locality: a hub edit touches 22 files | **P3** with A2-F001 |
| A2-F004 / A3-F014 | 34 `friend struct …Test;` in `src/CadViewport.h:220-253`; 24 of them duplicated verbatim in `src/MainWindow.h` | None | 94 % of the measured duplication; production headers carry test policy | **P2** policy decision (§12) |
| A2-F005 / R2 | Geometry regressions reachable only through a Qt harness: `tests/MoveFaceTest.cpp:137-143` `pump()`/`awaitNumeric()` busy-wait on `QApplication::processEvents()` with a 60 s cap and read `v.pendingMoveNumeric_`, `v.commandSession_->valid` | Flakiness risk — same class of failure as A3-F007 | Kernel regressions cannot be isolated from the event loop | **P1** — the strongest argument for a Qt-free kernel test seam |
| A2-F009 / R4 | Two Part representations: `CadViewport::CadPart` (`CadViewport.h:325`) and `NativePartState` (`NativeDocument.h:22-42`), bridged by `exportDocumentSnapshot`/`importDocumentSnapshot` (`CadViewport.cpp`, 153 lines) | **Real**: a field added to one and not the other silently loses persistence across a save/load round-trip | Drift risk grows with every feature that adds a Part field | **incr** with a named guard test — highest-value small change in the register |
| A2-F006 / A2-F012 / A2-H003 | 23 command/UI sources compiled into 7 targets (161 compilations); `NativeDocument.cpp` in 14 targets, `BRepReconstruction.cpp` in 12; no standalone reconstruction library target | None | Rebuild cost; A3 measured 417 TU instances for 198 files but did **not** measure seconds | **inv** — needs a build-time measurement before any CMake change |
| A2-F007 / A2-F008 / R5 | `OpenDesignerSelectionContextTests` hosts 37 sources and ≥6 scenario groups; 28 of 74 test files have no own `main`; `struct MoveFaceTest` spans `tests/MoveFaceTest.cpp:136-3258` with 44 static members and 735 assertions | None | Contributors add scenarios in the wrong place; targeted regression addition is ambiguous | **P2** (§12) |
| A2-F010 | Long functions: `MainWindow::MainWindow` 542, `CadViewport::mousePressEvent` 209, `updateSelectedFaceArrow` 181, `previewMoveFace` 171, `importDocumentSnapshot` 153, `SourceIndependenceTest::legRevolutions` 210 | None | Change risk concentration | **P2/P3** per function (§9, §10) |
| A2-F011 / R6 | `docs/FAST_DIRECT_MODELING_CERTIFICATION.md` 9,003 lines, `ROADMAP.md` 2,195, `LOCAL_AI_PROGRESS.md` 3,282, 45 docs | None | An agent may read a partial view of a contract and assume wrong tolerances or gates | **P1** documentation-only (§13) |
| A2-F013 | `SketchSpline.cpp` has no matching header; its types live in `SketchGeometry.h:34-51` | None | Navigation friction | **incr** |
| A2-F014 / R3 | Platform behaviour concentrated in 3 blocks: `main.cpp:7` (`Q_OS_LINUX` Wayland/X11), `CadViewport.cpp:28`, `CadViewport.cpp:847` (`Q_OS_WIN`) | None observed | Windows/macOS regressions require reasoning about the whole viewport file | **inv** — A2-Q6 asks whether the `Q_OS_WIN` blocks are still needed under OCCT 7.9.3; needs a Windows run |

### 3.3 Geometry and code quality

| ID | Evidence | Classification | Disposition |
|---|---|---|---|
| A3-F012 | `commandSession_` engagement is an implicit invariant: 433 textual references in 22 `src/` files (measured by `grep -c` in the A4 session), 166 of them flagged `bugprone-unchecked-optional-access` across 23 TUs | Confirmed structural finding, **not** a confirmed defect: the A4 read of `src/CadViewport.cpp:438-477` shows all 5 `closeCommandSession(...)` call sites sit inside a branch that already established engagement, while `closeCommandSession` itself dereferences at `:482`, `:485`, `:488` without a check | **P1** — make the invariant explicit (§8) |
| A3-F018 | `BRepReconstruction::finishLocal` takes 10 parameters (`src/BRepReconstruction.cpp:206-247`), 5 call sites (`src/CylindricalMoveGeometry.cpp:790/:961/:1016`, `src/BRepInvariantExtrusion.cpp:180`, `src/BRepReconstruction.cpp:640`) | Strongest parameter-struct candidate | **P2** design A (§9.1) |
| A3 metrics | `canonicalizeCylindricalCarriers` `src/BRepReconstruction.cpp:353-521`: 169 lines, CCN 30, depth 7, 2 params | Mixed: band-adjacency and UV canonicalisation are mathematical; group construction is bookkeeping | **P2** design B (§9.2) |
| A3 metrics | `reconstructPlanarRimHole` `src/CylindricalMoveGeometry.cpp:818-982`: 165 lines, CCN 58, depth 9, 8 params | Mostly necessary: refusal lattice + certification | **P2** design C (§9.3) |
| A3 metrics | `moveFeature` `src/CylindricalMoveGeometry.cpp:70` (291 lines, CCN 73, depth 11); `moveWithExterior` 152/59, `moveSelected` 167/61, `moveLocalNotch` 145/43, `moveBoundaryBoss` 115/33/7 params, `moveLocalBoss` 117/30, `resizeRadiusCertified` 114/47 | Validation-heavy: the CCN is refusal coverage | **P2** design D (§9.4), lowest urgency of the four |
| A3-F011 | `certifyFillet` (`src/EdgeBlendFeatures.cpp:275-295`) and `certifyChamfer` (`:299-318`) are 8-parameter near-mirrors | The only genuine copy-paste candidate found in the whole corpus | **P2** small, isolated |
| A3-F010 | Verbatim duplication: 15 cross-file windows / 348 lines of 52,241; 94 % is the friend block and test `#include` blocks | Measurement artefact of the approved metric, not an algorithmic smell | **acc** for the metric; the friend part is handled as A3-F014 |
| A3-F015 | Branch coverage 77.63 % (4,406 uncovered of 19,698); least-covered `FaceTransformGeometry.cpp` 71.60 %, `BRepSweepClearance.h` 77.94 %, `ChamferGeometry.cpp` 80.95 %, `FilletGeometry.cpp` 82.46 %, `CadViewport.cpp` 88.19 % (374 lines) | The honest weak number, concentrated in the small geometry-helper layer | **P1** — the largest expected benefit of the whole programme |
| A3-F008 / A1-W1 | No `target_compile_options` in `CMakeLists.txt`; 172 unique GCC (129 tests / 40 `src/` / 3 `tools/`) + 21 clang, zero correctness-class; flag mix: `missing-field-initializers` 105, `misleading-indentation` 55, `unused-*` 10, `range-loop-construct` 2 | Confirmed gap, low severity | **P1** (§6) |
| A3-F016 | clang-format drift 68,409 lines over 143 of 198 files (config A); 69,895 / 146 (config B); config C invalid | Confirmed; whole-tree reformat is a 68k-line diff | **inv** — decision only in B1 (§6.5) |
| A3-F002 / A3-F005 | 11,139 unique tidy findings, 40 checks, 8,262 from four convention-conflict checks (`braces-around-statements` 3,605, `identifier-length` 2,200, `trailing-return-type` 1,451, `magic-numbers` 1,006); `bugprone-std-exception-baseclass` 67 false positives | Mostly convention conflict, not defects | **acc** + gate design (§6.2) |
| A3-F017 | `tests/MoveFaceTest.cpp` 3,340 lines with 3 comment lines and no scenario index, vs `tests/SourceIndependenceTest.cpp` 1,734 lines documented and leg-structured | Documentation gap, not structural | **P1** documentation-only |
| A3-F019 | Include graph 207 edges / 91 nodes, acyclic; fan-in leaders `CadViewport.h` 23, `BRepReconstruction.h` 16, `BRepTiming.h` 14, `BRepCertification.h` 13 | **Strength** | preserve (§4.3) |
| A3-H001…H005 | Uncovered branches are refusal paths; session extraction would clear the 166 findings; the validate→build→certify→commit skeleton is factorable; A3-F007 shares D3's root cause; a tidy gate minus four checks leaves ~1,000 findings | Hypotheses | each tested in the phase that can test it (§14) |

### 3.4 Strengths that must survive the programme

| ID | Strength | How the plan protects it |
|---|---|---|
| A2-F015 | The geometry kernel layer is Qt-free (no L1/L2 file includes a Qt widget header) | No B-phase may add a Qt include to a kernel file; B1 gate can assert it mechanically |
| A2-F016 / A3-F019 | The `src/` include graph is acyclic (207 edges, 91 nodes) | B1 gate re-computes the graph and fails on a new cycle |
| A2-F017 | One history owner and one session record with explicit preview/commit/cancel (`docs/COMMAND_SESSIONS.md:61-117`) | B2 keeps the single record; it does not add a second session type |
| A2-F018 | Reuse contracts state explicit non-ownership in kernels | B3–B6 keep kernels free of Part/session/presentation/history ownership |
| A2-F019 | Reference resolution is history-independent (`References::Model` is a value snapshot) | Every geometry package must keep the source-independence legs green unchanged |
| A2-F001…F014 reframing | The hub is a visibility hub, not a dependency hub | B8 is a class split, not a decoupling programme; no generic managers |

---

## 4. Prioritisation rationale

Ranking rule (from the A4 brief and A4.2): **(risk to geometry semantics ↓, maintainability
gain ↓)**, with validation reliability promoted above both because it gates measurement of
everything else.

| Priority | Why here |
|---|---|
| **P0** validation environment | Without a trustworthy green baseline, no later package can prove A5.2 ("same PASS count"). A3-F007 also blocks the D3 question. |
| **P1** permanent controls + metrics | Cheap, zero geometry blast radius, and it makes every later package measurable. Must precede refactoring so "before" and "after" use the same instrument. |
| **P1** command-session invariants | Largest single class of analyzer findings that reflects a real implicit invariant (166 findings, 433 references, 22 files). Fixing it changes only the UI layer, never geometry. |
| **P1** branch-coverage of refusal paths | Directly serves the architecture principle "uncertain or unsupported cases are refused specifically and atomically". A refusal path with no test is an unenforced principle. |
| **P2** geometry readability (finishLocal → canonicalise → rim hole → moveFeature) | Ordered by (avoidable-complexity share × test protection already present). `finishLocal` first: 10 parameters, 5 call sites, no geometry change needed to improve it. |
| **P3** MainWindow, then CadViewport | Big line counts, but the measured risk is rebuild noise and context cost, not correctness. Both are UI-layer, both need physical acceptance, so they go last and stay incremental. |

### 4.1 Explicit do-not-touch list (A4.3)

| Item | Where | Why frozen |
|---|---|---|
| Geometric tolerances | 1e-6 reconstruction/topology ceiling, 1e-7 sketch geometry, 1e-8 coverage, 1e-12 adaptive integration precision, plus the 1e-9/1e-7/1e-6/1e-8 constants inside `canonicalizeCylindricalCarriers` | Recorded in `docs/ROADMAP.md` and `docs/SHARED_BREP_RECONSTRUCTION.md`; relaxing one is a semantic change |
| Certification gates | `BRepCertification`, `BRepInvariantSupport`/`BRepInvariantExtrusion`, `forceCertifiedMovePreview_` paths | They are the product's correctness contract |
| OCCT kernel policy | Minimum and pinned reference 7.9.3, `SetSafeInputMode(true)`, pinned-edge policy, no `OCC_VERSION_HEX` gates below the minimum | `docs/OCCT_KERNEL_POLICY.md`; see `ci/occt-dependency.sh` |
| OCCT and Qt naming conventions | `TopoDS_*`, `gp_*`, `BRep*` handles keep upstream naming even where `docs/CODING_STANDARDS.md` would otherwise say otherwise | Renaming upstream types is not ours to do |
| Test assertions and PASS counts | No weakening, disabling or removal in any phase | A5.3, A6.2 |
| P3B requirements and D3 | Remain in their true state | The audit closes none of them |
| Private `*.odc` documents | `blocks.odc`, `revolveFail.odc` and any other | Never read, staged or committed; tests use synthetic fixtures |

### 4.2 What is explicitly *not* a defect

- The 47/87/105 threshold breaches are **candidates**, not defects. A3 §4.9 established that
  refusal lattices and analytic-geometry case splits carry legitimate CCN. A4 acts on 6
  functions, not 105.
- The 8,262 convention-conflict tidy findings are a **conflict between tools and project
  convention**, to be resolved by configuration, not by rewriting 8,262 sites.
- The 348 duplicated lines are 94 % friend declarations and test include blocks; the metric
  measures text, not algorithms.
- File length alone is never a justification (A2 brief rule, restated here).

---

## 5. P0 — Reliable validation environment

### 5.1 What is established

| Environment | Compiler | Sanitizer | Result |
|---|---|---|---|
| `build-san` | clang | address,undefined | 186/188 passed; both legs failed, `numeric input did not acquire focus` |
| `build-audit` | GCC 16.2.1 | none | both failed, same message, 4.4 s, rc=8 |
| `build-cov` | coverage build | none | both failed |
| pre-existing `build/` (predates A3) | GCC 16.2.1 | none | both failed, 0.66 s each, `0% tests passed, 2 tests failed out of 2` |

The failing assertion is one specific line of `tests/CommandPanelPositionerTest.cpp`:

```cpp
panel.activateWindow(); edit->setFocus();
for(int i=0;i<50 && QApplication::focusWidget()!=edit;++i) { … 10 ms … }
auto* focus=QApplication::focusWidget(); check(focus==edit, "numeric input did not acquire focus");
```

So the failure is **keyboard-focus acquisition of a `QLineEdit` inside a
`QWidget(panel, Qt::Tool|Qt::FramelessWindowHint)` child of the viewport**, after a 500 ms
retry budget. The test is registered `RUN_SERIAL TRUE` with the comment "These tests assert
native keyboard focus. Other GUI processes on the same desktop can steal it and delay WM
placement; isolate that shared resource" (`CMakeLists.txt:279-281`).

The same file contains three further environment-sensitive assertion families that did **not**
fail and must not be conflated with the focus failure:

| Line | Assertion | Environment dependency |
|---|---|---|
| 46 | `viewport->devicePixelRatioF()>=1.9` under `QT_SCALE_FACTOR=2` | Platform backend honouring the scale factor |
| 30 / 105 / 112 (`anchored()`) | exact `+12 logical pixel` viewport anchor | Window-manager decoration geometry and initial-configure timing |
| 118-121, 130 | `inside()` under a 210×150 parent with 350 px content | Whether the WM caps a top-level size request |

### 5.2 Investigation matrix

Each row is a candidate root cause with a discriminating experiment that can be run without
changing production code. The plan is to run these in B0 and record the outcome, not to guess.

| # | Candidate | Discriminating experiment | Signature that would confirm it |
|---|---|---|---|
| C1 | No window manager under `xvfb-run`: `activateWindow()` is a no-op, so the Tool window never becomes active and `focusWidget()` stays null | Run the same binary under a real WM (the Fedora KDE/Wayland session) and under `xvfb-run` with `-ac` vs default | Passes with a WM, fails under Xvfb, and `QApplication::focusWidget()` is `nullptr` rather than a different widget |
| C2 | `Qt::Tool` + `Qt::FramelessWindowHint` child windows are not focusable in X11 without a WM policy | Same binary, panel created with `Qt::Widget` (no `Qt::Tool`) in a scratch copy of the test in scratchpad only | Focus lands; the Tool-window flag is the discriminator |
| C3 | Focus is stolen by another GUI process on the same desktop despite `RUN_SERIAL` | `DISPLAY` isolation: run with a dedicated `xvfb-run -a` display and `ps` snapshot of other X clients; log `focusWidget()` each retry iteration | Focus lands on a different widget, or changes between iterations |
| C4 | The 500 ms retry budget is too short for the WM's asynchronous initial configure (the file's own comment at lines 96-97 admits this for the second fixture) | Raise the budget to 5 s in a scratch copy and time it | Passes with a longer budget; failure becomes timing-dependent |
| C5 | Qt platform backend mismatch (`x11` vs `wayland` vs `offscreen`) selects different focus semantics | Run with `QT_FORCE_PLATFORM_BACKEND` / `-platform` variants, and Qt 6.11 offscreen backend where available (`CMakeLists.txt:283` already gates `command-panel-cross-screen` on Qt ≥ 6.11) | Failure tracks the backend, not the WM |
| C6 | DPI/scaling interaction specific to the `-hidpi` leg (`QT_SCALE_FACTOR=2`, `CMakeLists.txt:277`) | Run the standard leg with `QT_SCALE_FACTOR=2` and the HiDPI leg with `QT_SCALE_FACTOR=1` | Only one leg fails ⇒ scaling is causal; both fail identically ⇒ it is not |
| C7 | Test-harness defect: the test asserts a *native* capability (keyboard focus of a Tool window) that the harness cannot provide, and therefore has no valid headless oracle | Inspect whether any headless configuration has ever passed this leg in CI history | Never passed headlessly ⇒ harness/environment, not product |
| C8 | Product defect: the panel's focusability regressed with the D2 device-pixel viewport work (PR #85) or the command-panel work | `git log -L` on `src/CommandPanelPositioner.cpp` (339 lines) and bisect the first bad commit against the pre-A3 `build/` tree | A bisect identifies a commit; failures then correlate with a code change rather than an environment |

**Decision rule.** A3-F007 may be labelled environmental only when C1/C5/C7 are confirmed **and**
C8's bisect finds no candidate commit. Until then it stays an open defect of unknown class, as
the A3 record states. The evidence available in A4 (identical failure in a `build/` tree that
predates A3, and the test's own `RUN_SERIAL` comment about focus stealing) makes C1/C3/C7 the
leading candidates but proves none of them.

**Acceptance for B0 (P0).** One of:
- (a) the legs pass in the reference container with a documented display configuration, or
- (b) the failure is reclassified with a written root cause naming which candidate(s) were
  confirmed, plus a **narrow, documented** test change that preserves the assertion's intent
  (for example asserting focus through an API that has a valid headless oracle, or gating the
  focus assertion behind an explicit WM-availability probe registered as a separate leg).
  Weakening, deleting or `SKIP`-ing the assertion without a probe is **not** acceptable.
- Whichever route is taken, the CI job must then report a stable, explainable PASS/FAIL count.

### 5.3 Distinguishing product defect / harness defect / environment limit

| Class | Test of the distinction | Action if confirmed |
|---|---|---|
| Product defect | A real WM shows the same failure, or a bisect names a commit | Fix in `src/CommandPanelPositioner.cpp` / `CadViewport` panel creation, guarded by this test |
| Harness defect | The assertion has no valid oracle in the harness (no WM, no focusable Tool window) | Add a capability probe and an explicit, separately reported leg; keep the strong assertion where the capability exists |
| Environment limit | Passes on Fedora KDE/Wayland, fails only under Xvfb, no commit correlation | Document as an environment limit with the reproduction commands; keep the leg informational in the quality job and blocking only where a WM exists |

### 5.4 libasan resolution (A1-S1)

Do not touch the host toolchain and do not install packages without approval. Ranked options:

| Option | Assessment | Recommendation |
|---|---|---|
| O1 Clang route on the host (`-fsanitize=address,undefined`) | Proven working and clean in A3 (186/188, 0 reports, 1,502.7 s) | **Primary local route.** Record the exact command in the B1 script |
| O2 Reference container `ci/Containerfile` + `ci/local-ci.sh` (Ubuntu 24.04, Qt 6.4.2, OCCT 7.9.3 from `ci/occt-dependency.sh`) | Reproducible, pinned, and the same image CI uses; GCC there is the Ubuntu reference compiler, not Fedora 45's | **Primary CI route** for sanitizers; verify the link works in that image before claiming it |
| O3 Repair the Fedora GCC link (install `gcc-sanitizer`/`libasan` package) | Requires host package installation | **Blocked** without explicit maintainer approval; if approved, record the package name and version |
| O4 Abandon GCC sanitizers | Leaves one compiler route unmeasured | Acceptable only if O2 runs in CI, because then the pinned environment is the authority |

Recommended steady state: **O1 locally, O2 in a separate CI quality job**, with A1-S1 reclassified
as "environment-specific host limitation, worked around by two supported routes" once O2 is
demonstrated.

### 5.5 B0 outcome (measured, 2026-12-05)

The matrix was executed. Results, with the full record in `docs/CODE_QUALITY_AUDIT.md` §11:

| # | Candidate | B0 result |
|---|---|---|
| C1 | No WM ⇒ `activateWindow()` no-op ⇒ no focus | **Refuted.** The legs pass under Xvfb (no WM) and fail on the KDE/Wayland desktop — the opposite polarity |
| C2 | `Qt::Tool`+`FramelessWindowHint` unfocusable in X11 | **Refuted.** Focus lands on the production code path under a dedicated Xvfb display |
| C3 | Focus stolen by another GUI client | **Refuted as the mechanism.** With a competing focused `QLineEdit` client on the same dedicated display the legs pass 3/3; the reproducible failure is anchor misplacement, not focus loss |
| C4 | 500 ms retry budget too short | **Refuted.** Focus lands at retry iteration 1 under Xvfb; the reproducible failure happens earlier, at `waitForInitialAnchor` |
| C5 | Qt platform backend mismatch | **Not the discriminator.** `QT_QPA_PLATFORM=xcb` in both the passing and the failing configuration |
| C6 | DPI/scaling interaction | **Refuted.** The `-hidpi` leg passes with `QT_SCALE_FACTOR=2` under Xvfb |
| C7 | Never passed headlessly | **Refuted.** GitHub Actions (Xvfb) has been green, 186/186, in the pre-B0 run `47404799253` and in this branch's run `47506424025`, where both command-panel legs pass |
| C8 | Product regression bisect | **Not run**, and not needed for the classification: the *same binary* passes under a dedicated display and fails against `DISPLAY=:0`, so the outcome tracks the session, not the code |
| C3′ | Screen geometry (A3's hypothesis) | **Refuted.** Passes at `1600x1200x24`, `1280x1024x24` and a deliberately tiny `400x300x24` |

**Proven root cause.** The harness inherits whatever `DISPLAY` the invoking shell has. Against a
live KDE/Wayland desktop the compositor repositions the frameless `Qt::Tool` panel and never
reports it exposed, so `waitForInitialAnchor` fails with `panel frame=QRect(1179,485 202x110)`
against `expected frame top-left=QPoint(946,90)`, `exposed=false`, `window state=WindowNoState`.
Against a dedicated Xvfb display the same binary passes. Classification per §5.3: **harness
defect** (the launch recipe does not pin the display session) compounded by an
**environment-configuration defect** (`xvfb-run` without `-a` always takes `:99`, which may be
occupied by another session's server).

**Not established.** A3's exact message `numeric input did not acquire focus` did not reproduce
in any configuration run in B0. It is therefore recorded as an unreproduced signature whose
leading candidate — attachment to a display another session owns — remains a hypothesis, not a
confirmed cause.

**Separate product-side observation (closed for the tested desktop configuration, 2026-12-05).**
On the Fedora KDE/Wayland desktop the command panel is placed at the wrong position and is
never reported exposed **to the automated harness**. That signature stays recorded in
`docs/CODE_QUALITY_AUDIT.md` §11 as diagnostic evidence for the display-pinning fix and is
not rewritten. The maintainer's physical round on the same desktop passed **10/10** with no
observations and no deviations, including initial panel positioning, resizing, maximisation,
numeric focus, Enter/Escape, repeated execution and 100 %/200 % scaling, so finding **B0-F005**
is closed for that configuration. B0 changed no production code, and the harness-versus-live
compositor difference is not claimed to be a product defect.

**Acceptance.** §5.2's route (a) is met: the legs pass in the reference container and in CI with a
documented display configuration (`ci/validation.sh`, `docs/LOCAL_CI.md`). No test body was
weakened, deleted or skipped, so route (b)'s test change was not needed. The maintainer's
physical round (2026-12-05, PR #93 @ `084f45a`) closed B0-F005 at **10/10 PASS**, so **package
B0 is accepted for delivery**. PR #93 stays open and unmerged, and the carry-forward items
listed in `docs/CODE_QUALITY_AUDIT.md` §11 (container termination, sanitizer classification
and timeouts, the unrepaired Fedora GCC link, no reference-container sanitizer run) stay open
for B1.

**A1-S1 (libasan).** O1 (Clang) and O2 (reference container) both re-verified in B0; the Fedora
GCC link failure was reproduced and **not** repaired. A1-S1 is reclassified as an
environment-specific host limitation with two supported routes, exactly as §5.4 anticipated.

**Sanitizer measurement (B0, corrects A3).** The Clang suite under a dedicated display is
**184/188 passed, 4 `***Timeout`, 1951.84 s, rc=8**. The four timeouts are cylindrical legs,
not the command-panel legs: run directly, `build-san/OpenDesignerCylindricalMoveTests` passes
with rc=0 in **202 s** against a 120 s CTest budget — 4.55 × its native 44.41 s — so sanitizer
CPU overhead, not a defect, breaks the budget (finding B0-F004). A3's "0 sanitizer reports"
was measured from a console log that `--output-on-failure` cannot fill for passing tests;
reading `build-san/Testing/Temporary/LastTest.log` gives **0 AddressSanitizer errors, 93
UndefinedBehaviorSanitizer pairs inside OCCT's own `libTKMesh` → `NCollection_TListNode`
path, and 140 LeakSanitizer reports dominated by process-lifetime OCCT singletons**
(`OpenGl_FrameBuffer`/`OpenGl_View`, `TPrsStd_DriverTable::Get()` via
`XCAFApp_Application::GetApplication()` from `src/NativeDocument.cpp:390`). Consequence for
B1: a sanitizer gate must baseline those signatures or restrict itself to OpenDesigner
frames. Full record in `docs/CODE_QUALITY_BASELINE.md` §9.4 and finding B0-F003.

---

## 6. P1 — Permanent code-quality controls

Design principle: **no new regressions**, with an explicit, shrinking baseline of existing
findings. No blanket `-Werror`. No bulk reformat. No gate on the critical path of every
developer build unless it is cheap.

### 6.1 Gate tiers

| Tier | Check | Basis | Where enforced |
|---|---|---|---|
| **M — mandatory now** | Configure/build succeeds; registered CTest set passes with the recorded PASS count | Existing project rule | Existing CI job |
| **M** | Include graph stays acyclic (207 edges / 91 nodes baseline) and no Qt widget header appears in a kernel-layer file | A2-F015, A2-F016, A3-F019 — cheap, mechanical, protects a strength | New quality job, seconds to run |
| **M** | Tolerance and certification-gate files unchanged (`git diff` filter on the paths in §4.1) | A5.3 | CI check, per PR |
| **M** | No new compiler warnings in **changed lines** (see §6.3) | A3-F008 baseline: 172 GCC + 21 clang, 0 correctness-class | New quality job |
| **M** | clang-tidy correctness subset clean on **changed lines**: `bugprone-*` minus the false-positive set, `null-dereference`, `uninitialized-*`, `use-after-move`, `gsl-*` narrow subset | A3-F002/A3-F005: 11,139 findings, 8,262 from four convention conflicts, 67 `std-exception-baseclass` false positives | New quality job |
| **I — informational** | Full clang-tidy count per check; complexity histogram; duplication windows; coverage percentages | A3 numbers as the reference | Quality job as a report, non-blocking, with deltas |
| **I** | clang-format drift count | A3-F016: 68,409 lines / 143 files | Report only until a reformat decision is approved |
| **D — disabled** | The four convention-conflict checks: `readability-braces-around-statements` (3,605), `readability-identifier-length` (2,200), `readability-trailing-return-type` (1,451), `readability-magic-numbers` (1,006) | Direct conflict with `docs/CODING_STANDARDS.md` conventions C1–C10 | Excluded in the shared config, with the conflict recorded in the config file's comments |
| **D** | `bugprone-std-exception-baseclass` | 67 findings, all false positives under OCCT/Qt exception usage | Excluded, with the reason recorded |
| **D** | `-Werror` | Would convert 172 known diagnostics into a build break | Not enabled anywhere |
| **D** | Repository-wide `clang-format` enforcement | 68k-line drift | Not enabled until §6.5 decision |

### 6.2 Baselining existing findings

- The A3 numbers become a **committed, compact baseline** (see §7): per-check tidy counts, per-file
  warning counts, complexity histogram, duplication windows, coverage percentages.
- A gate compares *current* against *baseline* and fails only on a regression in a
  changed file or on a new finding in a changed line.
- Technical debt is tracked as **counts, not TODO comments**: the baseline file is the debt ledger.
- The ledger shrinks deliberately: each B-phase that removes findings updates the baseline in
  the same commit, so the delta is reviewable.

### 6.3 Changed-code-only enforcement (reliable implementation)

1. In CI, compute the merge base with `develop` and take `git diff -U0 <base> HEAD -- src tests`
   to obtain the set of added line numbers per file.
2. Run the analyzer over the whole tree **once** (compilation database from
   `build-audit/compile_commands.json`, `-p` per A3-F001) and write findings to a machine-readable
   file.
3. Filter findings to the changed-line set. Report: new findings, findings removed, and the
   unchanged-baseline count.
4. Fail the job only on new findings in the correctness subset (§6.1).

This is reliable because it needs no per-file suppression comments, survives renames (line
numbers come from the diff, file identity from the path), and cannot be defeated by adding
`// NOLINT` to a line the PR did not touch.

### 6.4 Separate quality job

A dedicated job (container-based, §5.4 O2) runs: configure with `-Wall -Wextra -Wpedantic` in an
isolated tree → build → changed-line warning filter → tidy correctness subset → include-graph
check → complexity/duplication report → sanitizer suite → coverage report. The normal build/test
job stays as it is, so developer iteration speed is unchanged. Sanitizer and coverage runs
(1,502.7 s measured for the sanitizer suite) belong in the quality job, not in every PR's
critical path.

### 6.5 Incremental tightening schedule

| Step | Condition to advance |
|---|---|
| S1 | Tiers as in §6.1; baseline committed | B1 |
| S2 | Fix the 129 test-side `-Wmissing-field-initializers` and 55 `misleading-indentation` findings as one low-risk commit, then raise those two flags to blocking for all files | B1 or B9, whichever lands first |
| S3 | Correctness-subset tidy findings in `src/` reduced to zero; then enable that subset for all files, not just changed lines | after B2 |
| S4 | Branch-coverage floor raised from 77.63 % to an agreed number (e.g. 85 %) and enforced as a floor, not a target | after the refusal-path tests land |
| S5 | clang-format whole-tree adoption, **only if** the maintainer approves it, as one isolated commit with config A or B chosen by measurement (A: 68,409/143, B: 69,895/146), followed by a `.clang-format` file and a formatting check in the quality job | explicit approval, then B9/B10 |

### 6.6 Complexity and duplication gates

Complexity metrics stay **informational** with a hard rule: a package may not increase the
production totals (functions > 80 lines, CCN > 15, depth > 6, > 5 parameters) beyond the
baseline counts 47 / 87 / 105 / 27. This blocks the "split into more functions to flatter the
metric" failure mode without pretending CCN is a quality measure by itself.

---

## 7. Reproducible metrics mechanism

The A3 machine-readable data lives in session scratch storage and is therefore not reproducible.
B1 makes it a repository asset.

| Aspect | Decision |
|---|---|
| Engine | The A3 implementation: a **libclang AST walk** (CCN, depth, parameters, function length) plus the documented Python fallbacks for duplication. Lizard and cppcheck remain absent unless installed with approval, in which case both numbers are recorded side by side (A3 §7.1 rule) |
| Asset | `tools/quality/metrics.py` (or `.sh`) + `docs/quality-baseline/metrics.json` + `docs/quality-baseline/README.md` documenting the tool versions (clang 23.1.6 tooling, GCC 16.2.1, llvm-profdata/llvm-cov) |
| Corpus | The A3 §3 classification: 198 files = 110 production (`src/`) + 88 test (`tests/`) + tools; generated code (`*_autogen.cpp`, moc output) and third-party excluded explicitly |
| Production/test split | Path-based: `src/` → production, `tests/` → test, `tools/` → tool. Recorded in the output schema so a later run is comparable |
| Function identity | `file + qualified name + signature hash`. A renamed or extracted function is tracked by an explicit `renames` map in the baseline file, so a split does not look like a disappearance |
| Complexity rules | CCN = 1 + decision points (AST: `if`, `for`, `while`, `case`, `&&`, `\|\|`, `?:`, `catch`), nesting depth = max AST depth, parameters = AST count. Thresholds from `docs/CODING_STANDARDS.md` §11: 80 lines, CCN 15, depth 6, 5 parameters |
| Duplication rules | The approved A1 §4.2 metric (normalized line windows, cross-file), reported with its known bias (94 % friend block) so it is never read as an algorithmic measure |
| Output schema | JSON: `tool_versions`, `corpus`, `totals`, `histograms`, `top_functions[]`, `top_files[]`, `duplication_windows[]`, `warnings_by_flag[]`, `tidy_by_check[]`, `coverage{line,branch,function}` — line and branch coverage always separate fields |
| Comparison | `metrics.py --compare docs/quality-baseline/metrics.json` prints deltas and exits non-zero on a regression in a gated metric |
| Prohibited | Analyzer dumps, `.profraw`, build trees, per-line coverage exports. Only the compact JSON (target < 200 KB) is committed |

---

## 8. P1 — Command-session invariants

### 8.1 Current state (measured)

- One session record: `std::optional<CommandSession> commandSession_` (`src/CadViewport.h:683`),
  with `struct CommandSession` at `src/CadViewport.h:484` and `struct ConstructionSessionState`
  at `:456`.
- Lifecycle API: `beginCommandSession(kind, indices, direction, pivot)` (`src/CadViewport.cpp:299`),
  `confirmCommandSession()` (`:420`), `cancelCommandSession()` (`:468`),
  `closeCommandSession(bool confirm)` (`:480`).
- `beginCommandSession` **does** establish the invariant: `if(commandSession_) cancelCommandSession();`
  then `commandSession_.emplace()` (`:304-306`).
- `closeCommandSession` **assumes** it: unqualified `commandSession_->` at `:482`, `:485`, `:488`.
  All 5 call sites (`:440`, `:444`, `:450`, `:463`, `:477`) sit inside a branch that already
  tested engagement, so the code is correct — but the guarantee is invisible at the definition.
- 433 textual references to `commandSession_` across 22 `src/` files; 166 flagged
  `bugprone-unchecked-optional-access` across 23 TUs (A3-F012).
- Kind-specific behaviour is encoded as `kind==Kind::MoveFace/Boolean/Sketch/Construction/…`
  branches inside the lifecycle functions, and `movePreviewPhase` / `provisionalPreviewEnabled` /
  `valid` / `changed` / `provisionalCandidate()` form a secondary state machine inside the record.

### 8.2 Proposed package (B2), UI-layer only

Design goal: **one explicit invariant, not 166 defensive checks.**

1. **Access through a named accessor with a precondition.** Add
   `CommandSession& CadViewport::requireActiveSession(const char* site)` returning
   `*commandSession_` after a single documented precondition check, and
   `bool CadViewport::hasActiveSession() const`. Replace the unguarded dereferences in
   `closeCommandSession` with the accessor. This is the only place a failure policy is decided.
2. **Failure policy, chosen deliberately.** The project refuses uncertain cases
   *specifically and atomically without model mutation*. A disengaged session at commit time is
   a programming error, not a user input error, so the accessor must not throw a user-facing
   error and must not mutate the model: it logs a specific diagnostic, resets nothing, and
   returns without committing. No new exception type, no `assert`-only path in release builds.
3. **Make `closeCommandSession` total.** Take the engagement decision at the top
   (`if(!commandSession_) return;`) so the function has one precondition instead of three
   implicit ones.
4. **Name the secondary state machine.** Extract the MoveFace preview phase transitions
   (`MovePreviewPhase::Certifying/Cancelled`, `provisionalPreviewEnabled`,
   `provisionalCandidate()`) into small named member functions on the session record
   (`bool movePreviewMayCommit() const`, `void beginCertification()`), so the four conditions at
   `:482-484` read as one rule.
5. **Do not** introduce a second session type, a session base class, or a
   `SessionManager`. A2-F017 (one history owner, one session record) is a strength.

### 8.3 Contract, ownership, tests, rollback

| Aspect | Detail |
|---|---|
| Contract | `beginCommandSession` is the only engagement point; `closeCommandSession` is the only disengagement point for non-Boolean kinds; every other member either tests engagement or uses `requireActiveSession` |
| Ownership | Unchanged: `commandSession_` remains a value member of `CadViewport`; preview shapes remain OCCT handles owned by the session record; `context_->Remove(...)` remains the renderer's job |
| Affected files | `src/CadViewport.h`, `src/CadViewport.cpp`, and mechanical call-site updates in the 21 other files that reference `commandSession_` — no signature change to any public API |
| Required tests | `command-panel-session` (`tests/CommandPanelSessionTest.cpp`), `active-part-session`, the MoveFace session legs, and the source-independence matrix legs must pass with the same PASS count. No test body changes |
| Measurable improvement | `bugprone-unchecked-optional-access` findings drop from 166 toward zero in the changed-line subset; the count is recorded before/after by the §7 mechanism |
| Rollback | One revertable commit series; no geometry touched, so a revert cannot change a shape |
| Risk | Low for geometry, medium for UI behaviour: the failure policy must be reviewed by the maintainer before merge |

### 8.4 Delivered state (B2, measured 2026-12-07)

Branch `refactor/v0.5.7-b2-command-session-invariants` from `origin/develop` @ `dd0ef25`;
commits `f7c3ea9` (contract), `7bc3519` (call sites), `8bc571a` (regression leg), `f2561c6`
/`66dc929`/`b322057` (records), `219c9bb` (test legs through the handles), `a4478ff`/`c2a83d3`
(the two derefs B2-F006 closed), `1f4b89b` (baseline regeneration), `38eee7b` (audit record);
36 files, +1731/-1151 including the four regenerated baselines. No geometry, tolerance,
certification, persistence or Undo code touched.

The shipped access contract differs from §8.2 in one respect, and the difference is deliberate:

| Planned | Shipped | Why |
|---|---|---|
| `CommandSession& requireActiveSession(const char* site)` | `CommandSession* activeSession(const char* site)` (const and non-const overloads) | Decision D6 requires "diagnose, then refuse safely" with no new exception-based control flow. A reference-returning accessor cannot express refusal at a call site without either throwing or wrapping the result in `std::optional` at all 166 sites. A nullable pointer makes the refusal the caller's visible next line (`if(!session) return;`), which is the project's existing atomic-refusal shape. |
| `bool hasActiveSession() const` | `CommandSession* findSession() const` | The two legal-absence probes (`moveInputSnapshot`, `moveSourceUnchanged`, the pending-numeric comparison) need the record itself when present, not just a boolean, and must not emit a diagnostic: absence there is a normal state, not a violated precondition. |
| `beginCommandSession` unchanged signature | returns the `CommandSession*` it engaged | Removes the "engage, then re-dereference" idiom at 22 sites; the handle returned is valid only until the next session-mutating call, which is stated at the definition. |
| `engageCommandSession(kind)` | as planned, and it is the **only** writer of `commandSession_` | One writer, one disengagement path. It keeps the `commandSession_.emplace(CommandSession{})` form required by the B1-F010 clang 18.1.3 workaround. |

`closeCommandSession(bool confirm)` is now total: the engagement decision is taken once at the
top, so the three implicit preconditions recorded in §8.1 are gone.

Measured at the final head over the 22 changed `src/` files with the host toolchain
(clang-tidy 23.1.6, project `.clang-tidy`, `--only` over that file list):
`bugprone-unchecked-optional-access` **62** instances, `files_analysed=22 failed_files=0`,
`findings=7939 unique_signatures=322`, tier M 342. The matching before side (B2-F005, same
toolchain, 21-file command-session corpus) was **163** instances and 436 tier M findings;
the two extra changed files contribute no optional-access findings. The residue was split
by measurement rather than inspection: 30 instances sit on `commandSession_` lines
downstream of an in-function entry guard clang-tidy cannot carry across the intervening
calls, 32 belong to unrelated optionals. The informational cost is recorded rather than
hidden: `ccn_gt_15_production` 85 -> 87
(`src/MoveFace.cpp:startMoveFace` and `src/SketchProfileExtrusionTools.cpp:finishProfileSweep`
each reach CCN 16 through the added refusal branches), `functions.production` 960 -> 970,
`max_physical_lines_production` 888 -> 923. Nesting depth did not increase in any file.

Residual, deliberately not chased: `src/SketchEllipseDrawing.cpp:114` keeps a non-const handle
because the function mutates through it, and the 62 remaining optional-access findings are
either guarded at function entry or belong to other objects; both are out of B2 scope.

**Gate consequence (B2-F006).** Making the 10 B1-F010 units analysable meant their historical
findings entered the changed-file comparison for the first time, and the first GitHub Quality
run blocked on them (`8 mandatory, 12 new findings against tidy.json`). The response was the
documented baseline regeneration in the reference container (tier M 1,093 -> 1,066,
`failed_files` 23 -> 13) plus closing the two derefs that were B2's own: `closeCommandSession`
moves the optional through the handle `activeSession()` proved, and `sketchDrawingClick`
re-acquires its handle after `sketchDrawingMove` instead of re-dereferencing the member.
Those two closes remove three findings on the Fedora host but two in the reference toolchain
(container corpus 24764 -> 24762 findings, tier M 1068 -> 1066), so one deref is reported by
clang 23.1.6 only; the before-and-after numbers in this section are host-side and the
committed baseline is container-side, and they are never mixed. The re-run on the delivered
head is green: Quality run `47925516118` exit 0 in 16m11s with `changed source or test
files: 22` and both changed-file gates at `0 mandatory, 0 new findings`, Build run
`47925516126` exit 0 in 24m51s, and the same pair green on the final PR head `292a00f`
(Quality `47935247294`, Build `47935247408`).

**Accepted (2026-12-08, PR #96 @ `9aa9e4e`).** The maintainer's physical round on the
Fedora KDE/Wayland desktop passed **14/14** manual checks (B2.01-B2.14) with no
observations and no deviations, closing the package's manual acceptance requirement
for the tested desktop configuration. The round is maintainer-reported; this session
executed no GUI check. **Status correction (2026-12-09):** the maintainer has since
merged PR #96 into `develop` at `95980d2`, so B2 is merged and B3 is authorised; B3.1
through B3.3 are delivered on `refactor/v0.5.7-b3-finishlocal-interface` (§9.1).

---

## 9. P2 — Geometry implementation readability

Common requirements for all four designs:

- Behaviour-preserving. No tolerance, refusal boundary, certification gate or kernel-policy change.
- Source-independent: the same B-Rep must behave identically regardless of creation history, so
  no design may introduce a creation-history-specific path.
- Each design is a separate commit series with its own rollback, and never mixes a readability
  change with a functional geometry change.
- Guarding tests must already exist and must pass unchanged **before** the readability change is
  proposed; if they do not, the missing test lands first (A5.3).
- Measured before/after with the §7 mechanism: lines, CCN, depth, parameters, and the production
  totals must not worsen.

### 9.1 Design A — `BRepReconstruction::finishLocal` (10 parameters)

**Current algorithm** (`src/BRepReconstruction.cpp:206-247`): validate the candidate against the
source neighbourhood, measure, certify, and fill the caller's `Result` and `error`. The body
begins `result={}; error.clear();` and a local `fail` lambda clears the result and sets a
specific message — the out-parameter contract is load-bearing and must survive.

| Parameter | Role |
|---|---|
| `source`, `candidate` | the shapes being compared |
| `editRegion`, `affected`, `moved` | the edit scope: region, faces touched, faces displaced |
| `displacement` | the transform applied to `moved` |
| `result`, `error` | outputs |
| `allowSpline`, `stackedCylinderSeamPlane` | two policy switches, defaulted at 2 of 5 call sites |

**Call sites** (all read in the A4 session): `src/CylindricalMoveGeometry.cpp:790` (patch as
`moved`), `:961`, `:1016` (empty `moved` + identity transform), `src/BRepInvariantExtrusion.cpp:180`
(9 arguments, last two defaulted), `src/BRepReconstruction.cpp:640` (all 10, `splineEdit`,
`seamPlane`).

**Proposal.** One narrowly scoped, explicitly named input struct — not a generic context bag:

```cpp
struct ReconstructionRequest {
    const Neighborhood& source;
    const TopoDS_Shape& candidate;
    const TopoDS_Shape& editRegion;
    const std::vector<TopoDS_Face>& affected;
    const std::vector<TopoDS_Face>& moved;
    const gp_Trsf& displacement;
    bool allowSpline = false;
    const gp_Pln* stackedCylinderSeamPlane = nullptr;
};
```

Signature becomes `finishLocal(const ReconstructionRequest& request, Result& result, QString& error)`.
Outputs stay out-parameters because clearing them is part of the contract; converting them to a
return value would be a semantic change and belongs to a different decision.

| Aspect | Detail |
|---|---|
| Invariants preserved | every field's meaning, the two defaults, the `result={}`/`error.clear()` reset, the specific refusal messages |
| Files | `src/BRepReconstruction.h` (new type), `src/BRepReconstruction.cpp`, 3 call sites in `src/CylindricalMoveGeometry.cpp`, 1 in `src/BRepInvariantExtrusion.cpp`, 1 internal |
| Tests | `move-face-*` legs, `brep-invariant-*`, the source-independence matrix (16 legs), `move-face-revolve-tube-source-independence`, `move-face-planar-frame-handedness`, `move-face-stacked-cylindrical-carrier` |
| Measurable gain | parameters 10 → 3; the >5-parameter production count 27 → 26; no CCN change expected |
| Risk | Low: mechanical, no algorithm touched. Medium review burden because 5 call sites change |
| Rollback | one revertable commit |

**Rejected alternative:** a mutable "context" object shared across reconstruction paths. It would
hide which inputs a path actually needs and couple unrelated modules — the A4 brief's explicit
warning.

**Delivered (B3.1 design, B3.2 + B3.2b implementation, B3.3 validation, 2026-12-09).** The approved
design supersedes the sketch above in three ways, and the delivered shape is the one
to read from `src/BRepReconstruction.h:46-54`:

| Point | Delivered form |
|---|---|
| Type name | `LocalEdit`, not `ReconstructionRequest`: it names the local-edit request the function already documents, and stays in `BRepReconstruction` scope |
| Signature | `finishLocal(const Neighborhood& source, const LocalEdit& edit, Result& result, QString& error)` - **4** parameters, not 3: `source` is the certified input being compared against, not part of the request, so it stays separate |
| Call sites | **13**, not 5: the file grew after A4 - 8 in `src/CylindricalMoveGeometry.cpp`, 1 in `src/BRepInvariantExtrusion.cpp`, 1 internal in `movePlanarLocal`, 3 in `tests/CylindricalMoveGeometryTest.cpp` |

Every field is a reference to a caller-owned object plus two defaulted policy switches
(`allowSpline`, `stackedCylinderSeamPlane`), so a `LocalEdit` is call-scoped by
construction and cannot be stored in a plan, session or cache. Call sites name each
field with a C++20 designated initializer; the production locals are named
`localEdit` rather than `edit` because `moveBoundaryBoss` already has a
`const BossRadiusEdit* edit` parameter that would be shadowed. Measured gain:
parameters 10 → 4. B3.2 (`5016fb1`) rewrote the `finishLocal` body against the
`edit.*` fields and normalised the changed ranges with clang-format, which changed
the text - and therefore the gate hashes - of two certification lines. B3.2b
restored the parent body byte-for-byte behind seven local aliases, so every
certification line carries its baseline hash again and the changed-file gate is
clean. 17 targeted legs PASS unchanged. `src/EdgeBlendFeatures.cpp`
(`certifyFillet`/`certifyChamfer`, §A3-F011) was **not** part of B3 and is
**explicitly deferred**: it is not touched by any B3 commit, and §A3-F011 stays open for a
later package.

**B3.3 validation (2026-12-09, head `ef64929` then `e838660`).** Incremental build
`cmake --build build -j4` exit 0, 129/129 steps, 0 errors, 0 warnings. Full native suite
`ci/validation.sh native`: the first run reported 188/189 with one failure,
`151 - source-independence-revolutions-hidpi (Timeout)` at 120.13 s against the
`TIMEOUT 120` registered at `CMakeLists.txt:651`; three isolated re-runs of that leg passed
at 31.57 s, 32.33 s and 31.44 s, and a clean re-run of the whole suite was **189/189 PASS**
in `Total Test time (real) = 908.51 sec` with a slowest leg of 67.48 s. The timeout is
CPU contention with the concurrent container run (host load 13-17 on 16 cores), not a
regression; the operational rule recorded in `docs/LOCAL_AI_PROGRESS.md` is never to run
`ci/local-ci.sh quality` concurrently with `ci/validation.sh native`. The reference-container
quality route `ci/local-ci.sh quality` exited 0 in 1887 s: self-tests **34/34**, the
`check` gate at **0 mandatory / 0 new**, `warnings --gate` at **0 mandatory / 0 new**
with `correctness_class=0`, and `format` advisory. The changed-file architecture gate
`quality.py --changed-from origin/develop check` reported **0 mandatory / 0 informational**
across the 10 changed files. Toolchain-matched measurement (baseline and head both in the
pinned container, clang 18.1.3): `finishLocal` parameters **10 → 4**, cyclomatic
**21 → 21**, nesting **3 → 3**, physical lines 42 → 49 (the alias block only); corpus
`parameters.gt_5_production` **28 → 27** with `max_production` unchanged at 10 because the
untouched `EdgeBlendFeatures::changeSupport` holds it - the deferred item; clang-tidy tier
M in `src/BRepReconstruction.*` **19 → 17**, both removed findings from
`bugprone-easily-swappable-parameters`. All 30 baseline `certification_gate` rows for
`src/BRepReconstruction.cpp` are present at HEAD with identical hash sets, including the
three lines B3.2 had disturbed (`233 985c7cff75bc`, `242 2fb095d3064c`, `246
778862a04573`), shifted 0, +7 and +14 lines, which the gate does not report.

**B3.4 (2026-12-09) is documentation and PR delivery only**: no production file changed,
the branch is pushed and PR
[#97](https://github.com/ProtonJeroen/OpenDesigner/pull/97) against `develop` was opened
for maintainer review at head `d4a4c1c` (13 files, `+850/-48`). Both required GitHub
workflows pass on that head: `Build` run `48422810553` in `26m33s` with `187/187`
tests and `Total Test time (real) = 1153.49 sec`, and `quality.yml` run `48422810589`
in `15m27s` with self-tests `34/34`, the no-new-regressions gate and the changed-file
warnings and clang-tidy gates all at `0 mandatory, 0 new findings`. Two findings stay
open by design: **B3-F001** (the `geometric_tolerance` protected-path pattern
matches prose lines, so a tolerance relaxation in code passes the gate silently) and
**B3-F003** (the container `quality` route runs `tidy` and `format` without `--gate`, so a
new tier-M clang-tidy finding in production code cannot fail that route; the GitHub
`Quality` workflow does gate tidy over the changed files, as run `48422810589`
demonstrates). Neither is addressed by B3; changing a gate is a separate decision.

**B3.5 (2026-12-10) is the maintainer's physical acceptance of PR #97 at head
`244c74b`: documentation only, no production file changed.** The manual round passed
**6/6, no notes, no deviations** across checks **B3.01-B3.06** - Planar Move Face,
Cylindrical Move, Radial Pull, Delete Face, Obround, Undo/Redo and Cancel - which are
the interactive paths that reach `BRepReconstruction::finishLocal` through the 13
converted call sites. The report carried check IDs and results only, so the per-check
scope wording lives in `docs/CODE_QUALITY_AUDIT.md` §18 and is the repository's mapping
of those labels, not maintainer-supplied text. Package B3 is therefore **accepted for
delivery** and merged at `a662322`. Not covered by the round: HiDPI/200%
observation, the elliptical-cap call site (`src/BRepInvariantExtrusion.cpp:185`), the
sanitizer suite, the opt-in and CI-gated legs, **B3-F001**, **B3-F003** and the
`src/EdgeBlendFeatures.cpp` deferral. CI on the accepted head: `Build` run `48429349758`
`187/187` in `27m23s`, `quality.yml` run `48429349781` all gates `0 mandatory, 0 new`
in `15m9s`.

### 9.2 Design B — `canonicalizeCylindricalCarriers` (169 lines, CCN 30, depth 7)

**Current algorithm** (`src/BRepReconstruction.cpp:353-521`), with the in-file stage comments as
the authority:

1. **Carrier recognition** — collect faces whose analytic support is a cylinder; two faces share a
   carrier when radii are equal, axes parallel or antiparallel, origins collinear. The axis `SIGN`
   is deliberately ignored so F2.9G.5A, Revolve and Fuse results unify.
2. **Band grouping** — bands merge only when they sit on one carrier, on the same material side,
   and are topologically adjacent.
3. **UV canonicalisation** — a canonical UV map is derived from the two frames' `XAxis` pair: a
   sigma flip plus an angular offset; identical angular coverage is required (full period or the
   same seam).
4. **Gap/overlap checks** at `1.e-7`; an abutment must be a shared circle at the carrier radius,
   not a vertex meeting.
5. **Reconstruction** — `MakeFace` needs a UV-space region on a non-planar carrier; the orientation
   flag carries the material side; shell and solid are rebuilt.
6. **Certification and fallback** — `TopoDS_Shape canonical = shape;` and the function returns the
   original shape when the reconstruction does not certify.

**Proposed boundaries** (free functions in the same translation unit, so the fallback and the
tolerances stay visible in one file):

| Extracted unit | Content | Justification |
|---|---|---|
| `struct CylindricalCarrier` + `findCarriers()` | radius, axis, origin, member faces, material side | avoidable: recognition bookkeeping around a mathematical predicate |
| `sameCarrier(a, b)` | the equal-radius / parallel-or-antiparallel / collinear predicate, with the SIGN-ignoring comment kept verbatim at the predicate | necessary complexity, but it should be named and unit-testable on its own |
| `buildBands()` | adjacency + same-carrier + same-side merge | avoidable bookkeeping |
| `canonicalUv(carrier, face)` | sigma flip + angular offset from the `XAxis` pair | necessary mathematics, isolated so it can be tested numerically |
| `coverageMatches()` | full-period / same-seam comparison and the `1.e-7` gap-overlap checks | necessary, but currently interleaved with construction |
| `abutmentIsSharedCircle()` | shared circle at carrier radius vs vertex meeting | necessary refusal predicate, currently inline |
| `reconstructCanonicalFaces()` / `reconstructShellAndSolid()` | `MakeFace` on the UV region, orientation-as-material-side, shell/solid rebuild | avoidable: construction code mixed with predicates |
| retained in the caller | the orchestration loop, the certification call and the `canonical = shape` fallback | keeps the fallback obvious at the top level |

**Non-negotiable protections that must survive:** the pinned-edge policy, `SetSafeInputMode(true)`
behaviour, the certified fallback, the `1.e-7`/`1.e-6` constants, and the deliberate axis-SIGN
ignoring. Any extraction that makes the fallback less visible is rejected.

| Aspect | Detail |
|---|---|
| Tests | `move-face-cylindrical-*` legs, `move-face-stacked-cylindrical-carrier`, the 8 standard + 8 HiDPI source-independence legs, `tests/MoveFaceTest.cpp` cylindrical scenarios |
| Measurable gain | CCN 30 distributed across named predicates; depth 7 reduced where nesting is bookkeeping only; the function's line count drops while the total decision count stays the same — which is why CCN totals, not per-function CCN, are the gate (§6.6) |
| Risk | **Medium** — this is the F2.9G.5A seam-unification code with known hang/crash history. Requires the full MoveFace + source-independence set, and physical acceptance for the cylindrical scenarios |
| Rollback | per-extraction commits, each independently revertable |

### 9.3 Design C — `reconstructPlanarRimHole` (165 lines, CCN 58, depth 9, 8 parameters)

**Current algorithm** (`src/CylindricalMoveGeometry.cpp:818-982` at audit time, `:987-1073` after
B4): entry guard
`if(refused.status!=Status::Unsupported) return refused;` then a refusal lattice over planar-rim
hole reconstruction, ending in certification. The high CCN is dominated by *specific refusals*,
which the architecture principles demand.

**Proposal.** Do not restructure the algorithm. Instead:

1. **Extract the refusal predicates** into named functions returning the project's
   `Status::Unsupported` result with a specific message (e.g. `refuseIfRimNotPlanar`,
   `refuseIfWireExtentDegenerate`). Each becomes independently testable, which is exactly how
   branch coverage (A3-F015) is raised.
2. **Flatten depth** by early-return on each predicate rather than nesting; depth 9 is mostly
   nested guards, not nested geometry.
3. **Group the 8 parameters** only where they are already a coherent bundle (the rim geometry
   triple, the policy pair). Do not create a single 8-field bag.
4. **Keep the certification call and its fallback in the caller.**

| Aspect | Detail |
|---|---|
| Tests | `move-face-*` rim/hole legs, `move-face-box-shadow-observation` (opt-in, `OPENDESIGNER_ENABLE_BOX_SHADOW`), the source-independence legs |
| Measurable gain | target depth 9 → ≤5 (set with the A3 keyword counter, `tools/quality/metrics.py:19-21`, which counts `if`/`for`/`while`/`else`/`try`/`catch`/`case`/`?:` tokens rather than block depth); measured on the B1 engine at delivery: `reconstructPlanarRimHole` 167 → 88 lines, CCN 77 → 40, parameters 8 → 6, block nesting 4 on both sides — see `docs/LOCAL_AI_PROGRESS.md` §59; CCN unchanged in total across the file; refusal predicates become individually covered branches |
| Risk | **Medium**: the refusal lattice is the product's safety boundary. Every extracted predicate must keep its exact message and status |
| Rollback | per-predicate commits |

### 9.4 Design D — `moveFeature` (291 lines, CCN 73, depth 11)

**Current algorithm** (`src/CylindricalMoveGeometry.cpp:70`, signature
`(const TopoDS_Shape& source, const TopoDS_Face& selected, const gp_Vec& delta, std::optional<BossBoundaryMode> policy)`,
`boss = policy.has_value()`). Reading it in the A4 session shows the body is **refusal-dominated**:
policy validation, finite-delta check, null-source check, member-containment with a ≤64-face
budget, edge/vertex ≤256 budget, `BRepReconstruction::validSolid` + `manifold`, analytic-cylinder
requirement, per-subshape tolerance ≤1e-6, perpendicular-displacement check, plane/mantle
classification refusing `UnsupportedStock`, then the boss/notch branch with circle-area
(`pi*radius*radius`) and wire-extent checks.

**Assessment.** CCN 73 here is largely *enforced input safety*, which is a product requirement
for a direct-modelling kernel. The avoidable share is the repetition of the same validation
sequence across the sibling functions (`moveWithExterior` 152/59, `moveSelected` 167/61,
`moveLocalNotch` 145/43, `moveBoundaryBoss` 115/33/7 params, `moveLocalBoss` 117/30,
`resizeRadiusCertified` 114/47).

**Proposal (smallest first).**

1. **One named validation function** — `validateMoveInputs(source, selected, delta, budgets…)`
   returning the specific refusal — reused by the siblings that repeat the same checks. This is
   the A3-H003 hypothesis (validate → build → certify → commit skeleton) tested in the smallest
   possible place.
2. **Split the boss/notch branch** into `applyBoss()` and `applyNotch()`; the shared preamble
   stays in `moveFeature`.
3. **Do not** introduce creation-history-specific modelling paths, and do not merge the sibling
   algorithms into one generic routine: A2/A3 established that their differences are geometric
   constraints, not copy-paste.

| Aspect | Detail |
|---|---|
| Tests | the full `move-face-*` group, the 16 source-independence legs, `move-face-correspondence-scope`, `move-face-spline-correspondence-reuse` |
| Measurable gain | duplicated validation removed; CCN total roughly unchanged; the 30-function complexity ranking should show the peak fall without the sum rising |
| Risk | **Medium-high** — this is the most exercised geometry path in the product. Requires full MoveFace suite plus physical acceptance |
| Rollback | per-extraction commits; step 1 alone is a valid stopping point |

### 9.5 Ordering within P2

**A (finishLocal) → C (rim hole) → B (canonicalise) → D (moveFeature).** Rationale: A is
mechanical with no algorithm change; C raises branch coverage cheaply; B and D carry the highest
geometric risk and benefit from the coverage C adds. `certifyFillet`/`certifyChamfer`
(A3-F011) is a separate small commit, order-independent, and can land in B3.

---

## 10. P3 — MainWindow construction

`MainWindow::MainWindow(QWidget*)` at `src/MainWindow.cpp:31`, 542 lines (ends ≈572), CCN 58,
depth 11. Measured inside lines 31-572: **80 `connect(`**, **99 `addAction`/`setShortcut`**,
**11 `new Q…`**. So the constructor is a long, flat sequence of wiring — not a complex algorithm.

**Proposal.** Extract named initialisation functions in the existing construction order:

| Candidate | Content |
|---|---|
| `buildMenusAndToolbars()` | menu/toolbar construction |
| `registerActions()` | the 99 action/shortcut registrations |
| `connectViewportSignals()` / `connectCommandPanelSignals()` | the 80 connections, split by collaborator |
| `restoreSettings()` | persisted settings load |
| `integrateViewport()` | viewport + `PartPresentation` wiring |
| `buildStructureBrowser()` | structure browser |
| `buildCommandPanels()` | command panel construction |

**Constraints.** Initialisation order is preserved exactly (Qt ownership and signal timing depend
on it); parent-child ownership stays with `MainWindow`; no new framework, base class or
"UI shell" abstraction; each extraction is one commit and the constructor keeps calling them in
the original order. `MainWindow.h` already carries 24 test friends, all a subset of the 34 in
`CadViewport.h` (verified with `comm` in the A4 session), so friend churn is expected in B8.

**Acceptance.** `command-panel-*`, `active-part-*`, `main-window-*` legs pass with the same
count; the 542-line function disappears from the top-20 file/function tables; physical
acceptance of menus, toolbars, shortcuts and settings restore on Fedora KDE/Wayland.

---

## 11. P3 — CadViewport architecture migration

### 11.1 Corrected measurements

- 943-line header, 76 public signatures, 232 `CadViewport::` definitions across 22 files
  (A2-F001, A3-F013).
- Include fan-in 23, but **21 of 23 are out-of-class definition files** (A3-F013). The real
  external consumer is `src/MainWindow.cpp` with 5 references. A2-F001's "21 command-layer
  dependencies" is therefore reframed: this is one class defined in many files, not 21 modules
  depending on the viewport. Any plan that starts by "decoupling the command layer" is
  rejected on the evidence.
- Responsibility name buckets over the 232 definitions: other 198, sketch 105, selection 79,
  geometry 67, document 54, workplane 41, session 40, render 38, undo 12, io 11.
- `PartPresentation` already exists as an extracted presentation collaborator — the precedent
  any new extraction must follow.

### 11.2 Extraction candidates, ranked by (low risk × demonstrated need)

| # | Candidate | Current ownership | Proposed ownership | Interface | Risk |
|---|---|---|---|---|---|
| E1 | **Command session** | value member `commandSession_` (`CadViewport.h:683`) | stays a member, but of a small `CommandSessionRecord` type with its own lifecycle methods | `begin/confirm/cancel/close`, `hasActive`, `movePreviewMayCommit` | Low — UI only; **this is B2** |
| E2 | **Undo/Redo transaction ownership** | history members at `CadViewport.h:909/:910` | a `CommandHistory` value member with the same public surface | `pushUndoStep`, `undo`, `redo`, `canUndo` | Low-medium — undo semantics are user-visible; 12 undo definitions |
| E3 | **Document/Part model + persistent identity** | `CadPart` (`CadViewport.h:325`), `boxes_` (`:897`) | a `PartStore` owned by `CadViewport`; Part UUID/name/colour/visibility/placement/browser position stay in one struct | `findPart`, `replacePartGeometry`, `snapshot`, `restore` | **Medium-high** — touches persistent Part identity and the A2-F009 drift risk; A2-Q4 asks whether this seam is worth it. **Deferred to B8+, gated on a named guard test for the `CadPart`/`NativePartState` field set** |
| E4 | **Selection and preselection** | selection state + `updateSelectedFaceArrow` (181 lines), `previewMoveFace` (171 lines) | a `SelectionState` value member; geometry previews stay where the geometry is | `setSelection`, `setPreselection`, `clear` | Medium — 79 definitions; `src/SelectionContext.cpp` (548 lines, fan-in 0) already shows the pattern of a separate selection module |
| E5 | **Workplanes** | workplane members + 41 definitions | a `WorkplaneModel` value member | `add`, `find`, `setVisible`, `moveByPoints` | Medium — interacts with B5/B6 reference-axis work |
| E6 | **Rendering / OCCT handles** | `context_`, `viewer_`, `ais_` handles (`CadViewport.h:872-875`) | **stays in `CadViewport`** | unchanged | Do not extract: OCCT object lifetime is tied to the displayable widget; `PartPresentation` already carries presentation |
| E7 | **Qt widget ownership** | widget members (`:702-790`) | **stays** — `CadViewport` is a `QVtkViewport` subclass | unchanged | Do not extract: Qt parent-child ownership is the widget |
| E8 | **Test support** | 34 friend declarations (`CadViewport.h:220-253`) | policy decision in B9 (§12) | — | Low |

### 11.3 Migration strategy

1. **Order: E1 (B2) → E2 → E4 → E5 → E3.** Session first because it is the lowest-risk and
   removes the most analyzer noise; Part store last because it touches persistence.
2. Each extraction is a **value member with the same public surface**: `CadViewport` keeps
   forwarding methods, so no caller changes in the same commit as the state move. Two commits
   per extraction: (i) introduce the type and move the state, (ii) optionally retire the
   forwarders where they add no value.
3. **State synchronisation:** no extracted type may hold a pointer back to `CadViewport`
   except through an explicit, documented callback for the presentation update. Bidirectional
   ownership is the failure mode to avoid.
4. **Dependency direction preserved:** the include graph stays acyclic (checked by the B1 gate),
   kernel files stay Qt-free, and no new header is included by a geometry file.
5. **No wholesale rewrite.** If an extraction stops paying off after E2, the programme stops
   there and records that decision — that is a legitimate outcome.
6. **Friend/test churn is expected** in each extraction (34 + 24 declarations); B9's friend
   policy (§12) should land before E3/E4 to avoid repeating the block.

---

## 12. Test maintainability

### 12.1 The 94 % duplication verdict

A3-F010 attributes ~94 % of the 348 duplicated lines to `friend struct …Test;` blocks and test
`#include` blocks. Measured in the A4 session: 34 friends in `src/CadViewport.h:220-253`, 24 in
`src/MainWindow.h`, and all 24 are a subset of the 34 (`comm` on sorted lists).

Verdict: **both** readings are true. It is a useful white-box mechanism (the tests assert
private kernel state such as `pendingMoveNumeric_`, `commandSession_->valid`) **and** it is
production-header coupling that inflates rebuilds and the duplication metric. The fix is a
policy, not a deletion.

### 12.2 Friend policy proposal (B9, decision required)

| Option | Assessment |
|---|---|
| Keep as-is | Costs: 58 declarations, 94 % of measured duplication, every private-layout change recompiles 7 binaries | Baseline, acceptable |
| Generate the block from one list | A single `OPENDESIGNER_TEST_FRIENDS` macro in one header would remove the duplication and the drift risk of the 24-subset problem | **Preferred if the maintainer accepts a macro in a production header** |
| Move assertions to a test-only accessor layer | Would expose internals through production APIs — rejected, it weakens encapsulation |
| Replace white-box assertions with black-box ones | Rejected where the assertion is about kernel state that the UI cannot observe; A2-F005/R2 shows the black-box route is exactly what makes these tests event-loop dependent |

Additional B9 work:

- **Refusal-path tests** are the highest-value coverage work (A3-F015, 4,406 uncovered
  branches). Target the least-covered files first: `FaceTransformGeometry.cpp` 71.60 %,
  `BRepSweepClearance.h` 77.94 %, `ChamferGeometry.cpp` 80.95 %, `FilletGeometry.cpp` 82.46 %.
  Each new test asserts a specific refusal status and message, and must not weaken an existing
  assertion.
- **Fixture builders**: a shared synthetic-fixture module for the geometry families, without
  replacing explicit geometric assertions with generic helpers.
- **Scenario naming and index**: `tests/MoveFaceTest.cpp` (3,340 lines, 3 comment lines) gets a
  scenario index in the file header, following `tests/SourceIndependenceTest.cpp` (1,734 lines,
  documented, leg-structured). Documentation-only, no test body change.
- **Source-independence matrix**: keep the 8 standard + 8 HiDPI leg structure; it is the model
  the other groups should follow.
- **Obround fixture**: the document-derived synthetic obround fixture for the eight-band F2.9G.5
  case remains planned. It is still needed — private `*.odc` files may not be used, and the
  pre-operation topology reporting (commit `c162993`) shows the case is exercised from a
  synthetic build. It stays a B9 deliverable, not a B0 blocker.
- **Topology assertions** stay reproducible and explicit (the `c162993` fixture-topology reporting
  pattern).

---

## 13. Local AI maintainability

Constraint acknowledged: ~32 K token context for local models. A2 §11 measured token costs:
`CadViewport.h` ~11 K, `CadViewport.cpp` ~41 K, `tests/MoveFaceTest.cpp` ~40 K,
`CylindricalMoveGeometry.cpp` ~21 K, `BRepReconstruction.cpp` ~14 K,
`docs/FAST_DIRECT_MODELING_CERTIFICATION.md` ~107 K.

**Consequence:** no agent can read `CadViewport.cpp` or `tests/MoveFaceTest.cpp` whole, and the
certification document alone is ~3× the budget. Safe change therefore depends on **navigation**,
not on reading everything.

| Need | Action | Phase |
|---|---|---|
| Module-level orientation without reading source | One `docs/architecture/<module>.md` per layer (kernel, reconstruction, command, viewport, persistence, tests), each ≤ 200 lines, each naming its files and entry points | B1 (documentation-only) |
| Discoverable invariants | Tolerances and certification gates already live in `docs/SHARED_BREP_RECONSTRUCTION.md` and `docs/OCCT_KERNEL_POLICY.md`; add a one-page index at the top of `docs/FAST_DIRECT_MODELING_CERTIFICATION.md` (9,003 lines) pointing to the sections, so a partial read cannot silently miss a gate | B1 |
| Isolated verifiable changes | The §7 metrics script + changed-line gates mean an agent can validate one file's change without a full-tree analysis | B1 |
| Reduced context per change | E1/E2/E4 extractions (§11) shrink the state an agent must hold to reason about a session or selection change | B2, B8 |
| Focused regression tests | Refusal-path tests per predicate (§12) let an agent change one predicate and run one leg | B9 |
| Explicit cross-module assumptions | The `CadPart`/`NativePartState` field-set guard test (§11 E3) makes a persistence-drift mistake fail loudly instead of silently | B8 |
| Header footprint | `CadViewport.h` at ~11 K tokens is a third of the budget for one header; B8 should reduce it, and B1 should record the token cost per header so the metric is tracked | B1 measurement, B8 action |

**Anti-goals:** no fragmentation into many tiny files, no abstraction added purely to shrink
context, no documentation that duplicates source facts that a grep answers better.

---

## 14. Controlled implementation roadmap

### 14.1 Phases

Mapping to the audit plan's phase names: the audit plan's **A5 — Controlled
Behaviour-Preserving Refactoring** is packages B0–B8, **A6 — Regression Testing and
Certification** is package B9 plus the certification re-verification in B10, and B10 closes
both by re-measurement. The B names are used because the A4 brief asked for a
package-level roadmap and the audit plan reserves A1–A6 for the audit phases themselves.

| Phase | Objective | Scope | Explicit exclusions | Modules | Depends on | Risk | Acceptance | Rollback |
|---|---|---|---|---|---|---|---|---|
| **B0** | Reliable validation environment | A3-F007 root cause; libasan resolution (§5.4); stable PASS/FAIL reporting | No production geometry change; no test weakening | `tests/CommandPanelPositionerTest.cpp`, CI display config, `ci/` | — | Low for code, high for confidence | One of §5.2's outcomes documented; suite reports a stable count; D3 question narrowed | Revert config/test change |
| **B1** | Incremental quality gates + reproducible metrics | §6 tiers, §7 baseline assets, module docs, include-graph and tolerance-path checks | No `-Werror`, no bulk reformat, no gate on the normal build's critical path | `tools/quality/`, `docs/quality-baseline/`, `docs/architecture/`, CI job | B0 (needs a trustworthy baseline) | Low | Baseline committed; gate runs in CI; acyclic + Qt-free checks pass | Revert the job |
| **B2** | Explicit command-session invariants | §8 package | No new session type, no `SessionManager`, no geometry change | `src/CadViewport.{h,cpp}` + mechanical call sites | B1 (measures the 166 → 0 delta) | Low geometry / medium UI | `bugprone-unchecked-optional-access` ≈ 0 in changed lines; session and MoveFace legs unchanged | Revert series |
| **B3** | Reconstruction interface readability | **B3.1 approved, B3.2 + B3.2b delivered, B3.3 validated, B3.4 delivered, B3.5 accepted by the maintainer's physical round (6/6, B3.01-B3.06) at `244c74b`, merged at `a662322`** (§9.1 delivered note): `LocalEdit` + designated initializers; `certifyFillet`/`certifyChamfer` (§A3-F011) deferred | No algorithm change, no tolerance change | `src/BRepReconstruction.{h,cpp}`, `src/BRepInvariantExtrusion.cpp`, `src/CylindricalMoveGeometry.cpp`, `tests/CylindricalMoveGeometryTest.cpp`; `src/EdgeBlendFeatures.cpp` deferred | B2 | Low-medium | 13 call sites compile; 17 targeted MoveFace/cylindrical/invariant/elliptical legs unchanged, 17/17 PASS; parameters 10 → 4; B3.3: full native suite 189/189 PASS, container quality route exit 0 with both gates at 0 mandatory / 0 new, all three protected certification hashes unchanged; B3.5: maintainer physical acceptance 6/6 PASS (B3.01-B3.06) at head `244c74b`, CI `187/187` and all gates `0 mandatory, 0 new` | Per-commit revert |
| **B4** | Planar rim/hole readability | Design C (§9.3) | No refusal-message or status change; no construction-history dependencies or origin-specific shortcuts | `src/CylindricalMoveGeometry.cpp` | B3 | Medium | `reconstructPlanarRimHole` 167 → 88 lines, CCN 77 → 40, parameters 8 → 6, block nesting 4 on both sides as measured by the B1 engine; the §9.3 target "Depth 9 → ≤5" was set with the A3 keyword counter (`tools/quality/metrics.py:19-21`, which counts `if`/`for`/`while`/`else`/`try`/`catch`/`case`/`?:` tokens rather than block depth) and is recorded as a measurement discrepancy, not a regression; 16 source-independence legs unchanged (re-executed, all PASS); refusal lattice unchanged (191 arms, identical multiset HEAD vs working tree); exception **B4-EX1** (§15.1): verbatim-message assertions for 23 of the 26 refusal arms in the B4 path are deferred to B9 | Per-predicate revert |
| **B5** | Canonical cylindrical carrier readability | Design B (§9.2) | No change to pinned-edge policy, fallback, or constants | `src/BRepReconstruction.cpp` | B3, B4 | **Medium-high** | Cylindrical + stacked-carrier + source-independence legs unchanged; **physical acceptance** of F2.9G.5A seam cases | Per-extraction revert |
| **B6** | Feature-movement readability | Design D (§9.4) | No creation-history-specific paths, no sibling merging | `src/CylindricalMoveGeometry.cpp` | B3-B5 | Medium-high | Full MoveFace group + 16 legs unchanged; peak CCN falls, total does not rise | Per-extraction revert |
| **B7** | MainWindow initialisation | §10 | No new UI framework, order preserved | `src/MainWindow.{h,cpp}` | B1 | Low-medium | 542-line constructor gone; panel/action/settings legs unchanged; physical acceptance of menus and shortcuts | Per-function revert |
| **B8** | Incremental CadViewport responsibility separation | §11 E2 → E4 → E5 → E3 | No rewrite, no OCCT/Qt ownership extraction, no generic managers | `src/CadViewport.{h,cpp}` | B2, B9 friend policy | Medium-high | Each extraction keeps the public surface; acyclic + Qt-free checks pass; undo/selection/workplane legs unchanged | One revert per extraction |
| **B9** | Test architecture and remaining maintainability | §12 friend policy, refusal-path coverage, fixture builders, scenario index, obround fixture | No coverage reduction, no generic assertion helpers | `tests/`, friend declarations | B2, B8 | Medium | Branch coverage rises to the agreed floor; PASS count rises, never falls | Per-test revert |
| **B10** | Final measurement and architectural verification | Re-run §7 metrics, compare to the B1 baseline, record the programme's net effect, close the audit | No new changes | `docs/quality-baseline/`, audit docs | all | Low | Before/after table published; strengths (acyclic graph, Qt-free kernel) re-verified | n/a |

### 14.1 Package status

**B0 is delivered and accepted for delivery** (branch `impl/v0.5.7-b0-validation-environment`,
PR #93 @ `084f45a`): A3-F007 root-caused and reclassified, A1-S1 reclassified with two supported
sanitizer routes, `ci/validation.sh` committed, the D9 corrections landed, the full suites green
in the native and reference-container environments, GitHub Actions green on the PR head, and the
maintainer's physical round on the Fedora KDE/Wayland desktop **10/10 PASS** closing B0-F005.
See §5.5 and `docs/CODE_QUALITY_AUDIT.md` §11. **PR #93 has since been merged by the maintainer.**

**B1 is in progress** on branch `impl/v0.5.7-b1-quality-controls` and has taken in the
carry-forward items: B0-F002 is resolved by task-owned container identity plus bounded
`EXIT`/`INT`/`TERM` cleanup (`ci/container-ownership.sh`, `bash ci/test-container-cleanup.sh`
**8/8**); B0-F003 is resolved at signature level (**1,292 occurrences → 80 unique stacks → 48
distinct issues**, 0 confirmed OpenDesigner production defects, no suppression introduced);
B0-F004 is resolved by the `OPENDESIGNER_TEST_TIMEOUT_SCALE` policy (default `1`, `5` for
sanitizer trees). The measurement engine, its committed baseline and the CI quality job are
described in `docs/quality-baseline/README.md` and `docs/CODE_QUALITY_BASELINE.md`, and the
B1 findings register B1-F003 to B1-F020 is in `docs/CODE_QUALITY_AUDIT.md` §11. Nine of
those findings change what a later package may assume: **B1-F010** makes the sanitizer
driver environment-dependent (g++ in the pinned container, Clang on the Fedora host) because
apt's clang 18.1.3 rejects valid code; **B1-F011** bounds the engine's worker pool after a
temporary script without a `__main__` guard ran 9 h 39 min under Python 3.15's `forkserver`
default; **B1-F012** makes function identities address-free, so the committed identities are
stable from B1 onwards and are not comparable to A3 identity strings; **B1-F013** keeps the
per-pool worker stderr log removed on every exit path, so a quality run leaves no temporary
file behind; **B1-F015** records that the workflow-file schema rejects `timeout-minutes` at
the workflow root, which turned both new CI jobs into zero-job failed runs on the first push
and was invisible to `PyYAML`; **B1-F017** records that `actions/checkout@v4` defaults to
`fetch-depth: 1`, so the changed-file gates could not resolve the merge base, printed
`fatal: bad object`, reported `not applicable` and exited 0 - three mandatory gates
verifying nothing on a run that reported SUCCESS; **B1-F018** makes tidy signatures
corpus-independent (`file:check` plus a compared message set), so a scoped run cannot
report a historical finding as new and block a legitimate B2 change; **B1-F019** makes an
empty analysable corpus and an unbaselined analyzer failure gate failures with exit 2, so
an empty report is never a clean report; **B1-F020** records that clang-tidy's header
filter is toolchain-dependent - 23.1.6 prints diagnostics inside headers regardless of
`HeaderFilterRegex` while 18.1.3 hides them unless the pattern matches the absolute path
passed, and the project's `'^(src|tests)/'` entry matches nothing, so header findings are
not comparable across the two supported toolchains and only the B1-F016 version guard
keeps that asymmetry from blocking CI. **B1.1 resolves B1-F020**: the project filter is now
`'(^|/)(src|tests)/'`, which matches the absolute paths `tidy.py` passes on both supported
toolchains, and the reference-container tidy baseline is regenerated with that filter so
header findings are covered by the committed baseline. Both B1-F015/F017 shapes are now a workflow-structure
leg in `tools/quality/selftest.py`, so a recurrence fails locally before it is pushed. Two §13 deliverables
are **deferred to a follow-up documentation task**: the six
`docs/architecture/<module>.md` files. The certification index and the per-header context
footprint from the same §13 row are delivered. The **reference-container sanitizer suite
has not been executed** - the build was killed by host memory pressure at `[332/516]` -
so the Fedora host Clang run remains the authoritative sanitizer evidence. **B2 is delivered and accepted for delivery** on branch
`refactor/v0.5.7-b2-command-session-invariants` (§8.4): the maintainer's physical round
on the Fedora KDE/Wayland desktop passed **14/14** manual checks (B2.01-B2.14) with no
observations and no deviations on 2026-12-08, and `Quality` and `Build` are green on
the acceptance head `9aa9e4e` (runs `47941299643`, `47941299511`). **PR #96 has been merged by the maintainer into `develop` at `95980d2`, so B2 is
merged and B3 is authorised. B4-B10 remain unstarted.**

**B3 is delivered, validated and accepted for delivery** on branch `refactor/v0.5.7-b3-finishlocal-interface`
(§9.1 delivered note): the approved B3.1 design is implemented as `BRepReconstruction::LocalEdit`
plus C++20 designated initializers at all 13 call sites, `finishLocal` takes **4** parameters
instead of 10, and B3.2b restored the parent algorithm body byte-for-byte behind local aliases
so all three protected certification lines carry their baseline hashes again. B3.3 validation
ran the full native suite (**189/189 PASS**, `Total Test time (real) = 908.51 sec`), the
reference-container quality route (exit 0, self-tests **34/34**, `check` and `warnings --gate`
both at **0 mandatory / 0 new**), the changed-file architecture gate (0 mandatory, 0
informational) and a toolchain-matched measurement of `finishLocal` (parameters 10 → 4,
cyclomatic 21 unchanged, nesting 3 unchanged, clang-tidy tier M in `src/BRepReconstruction.*`
19 → 17). `src/EdgeBlendFeatures.cpp` (`certifyFillet`/`certifyChamfer`, §A3-F011) is
**explicitly deferred** and not part of B3. B3-F001 was open at delivery, and the container
clang-tidy enforcement gap is registered as **B3-F003** (§18 of
`docs/CODE_QUALITY_AUDIT.md`). B3.4 is documentation and PR delivery only: PR
[#97](https://github.com/ProtonJeroen/OpenDesigner/pull/97) was opened against `develop`
at head `d4a4c1c` with both required GitHub workflows green (`Build` `48422810553`
`187/187` in `26m33s`, `quality.yml` `48422810589` all gates at `0 mandatory, 0 new`
in `15m27s`). **B3.5 (2026-12-10) is the maintainer's physical acceptance of that PR at
head `244c74b`: 6/6 PASS across B3.01-B3.06 with no notes**, CI `Build` `48429349758`
`187/187` in `27m23s` and `quality.yml` `48429349781` all gates at `0 mandatory, 0 new`
in `15m9s`. PR #97 merged into `develop` at `a662322`.

B3-Q1 (§20) addresses B3-F001. See `LOCAL_AI_PROGRESS.md` §48 for the
remaining scanner gaps. B3-Q2 covers local container clang-tidy gate enforcement.

### 14.2 Dependency graph

```mermaid
graph LR
  B0 --> B1
  B1 --> B2 --> B3
  B3 --> B4 --> B5 --> B6
  B1 --> B7
  B2 --> B8
  B9 --> B8
  B6 --> B10
  B8 --> B10
  B7 --> B10
  B9 --> B10
```

B7 (MainWindow) and B9 (tests) are independent of the geometry chain and can interleave. B8
requires the B2 session work and the B9 friend policy to avoid repeated churn.

### 14.3 Uniform acceptance template (per phase)

1. Build in the reference container and on the host: PASS/FAIL counts recorded, never asserted
   without execution.
2. Named regression legs listed in the phase row run and pass with the expected count.
3. §7 metrics re-run; gated totals must not regress (§6.6).
4. Tolerance/certification/kernel paths unchanged (`git diff` filter, §4.1).
5. Physical acceptance where the phase touches interactive or geometry-visible behaviour
   (B5, B7, B8, and any B-phase changing a preview).
6. One PR per phase against `develop`, reviewed by the maintainer; no self-merge.
7. Handover (`docs/LOCAL_AI_PROGRESS.md`), roadmap, timing CSV row per phase.

### 14.4 Commit and PR boundaries

- One commit per extraction or predicate; one PR per phase.
- Never combine a readability commit with a functional geometry commit (A4 brief rule).
- Documentation-only commits (B1 module docs, B9 scenario index) are separate commits.
- No force-push, no merge by the agent, no branch-protection change.

---

## 15. Definition of Done (permanent, for future OpenDesigner development)

A change is done when all applicable items hold:

| Area | Requirement |
|---|---|
| Functional correctness | The intended behaviour is demonstrated by an executed test or an executed manual check, with the command and result recorded |
| Geometric certification | Certification gates pass; no tolerance relaxed; refusals remain specific and atomic with no model mutation |
| Regression tests | New behaviour has a named test; existing PASS count does not fall; refusal paths get named tests |
| Suite validation | Proportional to risk (§15.2), with the exact commands and PASS/FAIL counts reported |
| Readability | No new function above the §11 thresholds without a stated justification; complexity totals do not regress |
| Coding standards | Conforms to `docs/CODING_STANDARDS.md`; the four disabled checks stay disabled by convention, not by suppression comment |
| Warnings | No new compiler warning on changed lines; no `-Werror` |
| Static analysis | Correctness-subset tidy clean on changed lines |
| Documentation | Architecture principles, tolerances and refusals updated where behaviour changed; handover updated before the report |
| Architecture boundaries | Kernel stays Qt-free; include graph stays acyclic; no new generic manager without a demonstrated responsibility |
| Review | Reviewed by the maintainer or by an independent agent session |
| Manual acceptance | Physical acceptance on the reference Fedora KDE/Wayland environment where the change is user-visible or geometry-visible |
| Reporting | AGENTS.md reporting rules: branch + SHA, exact commands with PASS/FAIL, tests not run, changed files, remaining manual checks, refused cases |

### 15.1 Documented exceptions

An exception is allowed only when written into the PR description and the handover with: the
skipped item, why, the risk it carries, and which later phase closes it. Examples that are
legitimate: skipping HiDPI legs in a headless session (recorded as "not run"), skipping
sanitizers for a documentation-only change, skipping physical acceptance for a non-visual
change. Skipping a certification gate or a tolerance check is **never** an allowed exception.

Recorded exceptions:

| ID | Phase | Deferred item | Why | Risk carried | Closed by |
|---|---|---|---|---|---|
| **B4-EX1** | B4 planar-rim readability | B4's original acceptance cell read "every refusal predicate covered by a named test". B4 delivers that at **status** level only: verbatim refusal messages are asserted for **3 of the 26** refusal arms in the B4 path (both arms of `rimSupportEvidence`, plus one composed-message arm in `reconstructPlanarRimHole` — the neighbourhood-certification refusal, asserted with its appended error at `tests/CylindricalMoveGeometryTest.cpp:937`); the other **23** arms have no verbatim-message assertion; per-arm `Status`/`Code` coverage was **not measured**, so no per-arm end-to-end status test is claimed. They are enumerated in the B9 checklist in `docs/ROADMAP.md`, section "B4-EX1 — deferred refusal-message coverage (B9 debt, measured 2026-12-20)". | B4's hard constraint is that no refusal status, code or message changes, and that constraint is verified directly: the multiset of `(status, code, message)` refusal arms in `src/CylindricalMoveGeometry.cpp` is identical between `HEAD` and the B4 working tree, **191 arms on both sides**, 0 added and 0 removed. Adding 23 more verbatim-message assertions would have grown the test file by roughly the amount the refactor removed, against the 32K local-model budget. | A later phase could reword one of those 23 messages without any test failing. B4's own guarantee is unaffected, because the multiset check is part of the B4 gate and is reproducible from `git show HEAD:src/CylindricalMoveGeometry.cpp` versus the working tree. | **B9** (refusal-message and UX phase) closes it by asserting the 23 messages verbatim. |

### 15.2 Proportional validation tiers

| Tier | Trigger | Validation |
|---|---|---|
| T0 | Documentation, comments, CI config only | Diff review; no build |
| T1 | UI-only change, no geometry | Incremental build + the affected test group |
| T2 | Geometry helper change, single module | Build + that module's legs + the source-independence legs |
| T3 | Shared reconstruction / certification / MoveFace kernel change | Full registered CTest set + sanitizer suite in the quality job + physical acceptance |
| T4 | Persistence, undo/redo, Part identity, tolerance or gate change | Full suite + sanitizers + coverage delta + physical acceptance + maintainer review of the gate diff |

Expensive optional analyses (sanitizers, coverage, full tidy) run in the separate quality job
(§6.4), not in every developer build.

---

## 16. Answers to the A3 §18 questions and remaining A2 questions

| Question | A4 answer |
|---|---|
| A3 §18 — which findings justify action? | §3 register with dispositions; 6 geometry functions, 1 session invariant package, 1 validation defect, 1 gate programme |
| A3 §18 — is the hub a coupling problem? | No: 21 of 23 includers are definition files (A3-F013). It is a single-class-split problem (§11) |
| A3 §18 — what is the biggest measurable gap? | Branch coverage 77.63 % (A3-F015), concentrated in the geometry-helper layer; §12 refusal-path tests are the answer |
| A3 §18 — should metrics become a repository asset? | Yes, compact JSON + script (§7); no analyzer dumps |
| A3 §18 — how to handle the 8,262 convention-conflict findings? | Disable the four checks by convention with the conflict recorded; do not rewrite 8,262 sites (§6.1) |
| A3 §18 — is the 94 % duplication real? | Measurement artefact plus a real production-header coupling question; policy decision in §12 |
| A3 §18 — what must be re-measured before refactoring? | Everything in the B1 baseline, so before/after uses one instrument (§7) |
| A2-Q3 (duplicate-compilation seconds) | Still open. B1 adds a build-time measurement to the quality job; no CMake change until it is measured |
| A2-Q4 (`PartStore` seam) | Deferred to B8 E3, gated on a field-set guard test for `CadPart`/`NativePartState` (A2-F009) |
| A2-Q5 (is the 9,003-line certification doc live or historical?) | Still open; B1 adds a section index so a partial read cannot miss a gate, and the live/historical split is a maintainer decision |
| A2-Q6 (are the two `Q_OS_WIN` blocks at `CadViewport.cpp:28` and `:847` still needed under OCCT 7.9.3?) | Still open; needs a Windows run. Do not remove on assumption |

---

## 17. Decisions requiring maintainer approval

| # | Decision | Options | Agent recommendation |
|---|---|---|---|
| D1 | A3-F007 route: fix product, fix harness, or reclassify with a probe | §5.2 outcomes | Investigate first; do not touch the assertion until a candidate is confirmed |
| D2 | Sanitizer environment of authority | O1 clang host / O2 reference container / O3 install Fedora libasan | O1 locally, O2 in CI; O3 only if approved |
| D3 | clang-format adoption | config A (68,409/143) / config B (69,895/146) / none | None until a reformat commit is explicitly approved; then config A |
| D4 | Friend-declaration policy | keep / single macro / accessor layer | Single macro in one header, if acceptable in a production header |
| D5 | Branch-coverage floor to enforce | 80 % / 85 % / report-only | Report-only until B9, then 85 % as a floor |
| D6 | Failure policy for a disengaged command session | log-and-refuse / assert / throw | Log a specific diagnostic and commit nothing; no new exception type |
| D7 | How far the CadViewport split goes | stop after E2 / continue to E5 / include E3 | Stop after E4 unless E3's guard test shows drift risk is real |
| D8 | Whether `PartStore` lands at all | yes / no | Only with the field-set guard test (A2-F009) |
| D9 | `AGENTS.md` HEAD correction and the kernel-policy licence wording | now / later | Licence wording is a maintainer decision; HEAD line can be corrected in any commit touching that file |
| D10 | Whether the quality job blocks merges | blocking / informational | Informational for T0-T2 changes, blocking for T3-T4 |

---

## 18. Constraints preserved in A4

C++20 (`CMAKE_CXX_STANDARD 20`), Qt6, minimum and pinned OCCT 7.9.3, all existing geometric tolerances, certification
requirements, source-independent direct modelling, persistent Part identity, Undo/Redo semantics,
active-Part behaviour, cross-platform goals and existing supported workflows are unchanged.

Not done in A4, by design: production source changes, regression test body changes, CMake
behaviour changes, formatting, automated tidy fixes, new dependencies, host software installs,
permanent quality gates, any proposed refactoring implementation, new application features,
closure of any geometric or physical acceptance requirement, publication of private documents,
PR merges, branch-protection changes, or the start of any B-phase.

---

## 19. Limitations of this plan

1. **A3-F007's root cause was unknown when this plan was written.** Every P0 statement here is
   a plan to discriminate, not a finding. The D3 question stays open. *(Resolved in B0 — see
   §5.5: the failure is a harness/environment-configuration defect, not a product geometry
   defect; the D3 question is narrowed but still open.)*
2. **No build or test was executed in A4**, so no PASS/FAIL count in this document is claimed
   for this session; all counts are quoted from A3's executed runs.
3. **Complexity numbers come from one instrument** (libclang AST walk). Lizard and cppcheck were
   not installed, so no cross-check exists. A different instrument would produce different
   absolute numbers.
4. **Coverage numbers are clang-specific** (93.82 % line / 77.63 % branch) and are not proof of
   geometric correctness — they measure which lines executed, not which invariants held.
5. **Duplication and complexity metrics are text/AST based** and carry known biases (§4.2).
6. **Physical acceptance is not substitutable by measurement.** B5, B7 and B8 need Fedora
   KDE/Wayland sessions; this plan cannot pre-prove them.
7. **Windows and macOS are unmeasured** (A2-Q6, A2-F014). Extraction plans assume no platform
   behaviour changes, which has not been verified on those platforms.
8. **The plan is a proposal, not a schedule.** No engineering time estimates are given, per the
   A4 brief.

---

## 20. B3-Q1 — Geometric tolerance gate: Q1.1 analysis and Q1.2 design record (2026-12-10)

**Status at the time of writing.** Q1.1 is complete as a read-only analysis, performed on
`refactor/v0.5.7-b3-finishlocal-interface` @ `c4caa5d` (tree identical to `origin/develop`
`a662322`). Q1.2 is this design record, on branch `refactor/v0.5.7-b3q1-tolerance-gate` @
`a662322`. Neither task changes detector code, gate code, a committed baseline or any
production source. Implementation is split into **Q1.2a** (detector), **Q1.2b** (gate) and
**Q1.2c** (baseline migration); all three are unstarted. The finding stays open in
`docs/CODE_QUALITY_AUDIT.md` §18 as **B3-F001** until Q1.2c lands.

### 20.1 Measured basis (Q1.1, re-measured against the checked-out tree)

| Measurement | Value |
|---|---|
| Lines in `src/` matched by `PROTECTED["geometric_tolerance"]` (`tools/quality/boundaries.py:75-76`) | 18 — exactly the 18 rows committed in `docs/quality-baseline/metrics.json` |
| …of which executable code | 1 — `src/PartPresentation.h:87`, the only tolerance literal written in the prose spelling |
| …of which comment or string text | 17 (10 comments, 7 refusal-message texts) |
| Executable tolerance rows in `src/` under the Q1.2 detector | 406 in 53 files |
| Executable tolerance rows in `tests/` | 848 in 86 files — **not scanned at all**, because `boundaries.measure()` iterates `corpus_obj.production` |
| Prose occurrences of the detector in `src/` + `tests/` | 23 + 27 |
| `ToleranceAngular`, `ToleranceLinear`, `Tolerance::Set`, `SetTolerance` in `src/` | 0, 0, 0, 0 — the alternation names real OCCT APIs (`AppDef_Compute::ToleranceAngular/ToleranceLinear`, `AppDef_Variational::SetTolerance`) that this codebase never calls |
| Accessors the codebase does call | `BRep_Tool::Tolerance` 10 lines, `Precision::Confusion` 47, `Precision::Angular` 9, `Precision::IsInfinite` 8 — all unmatched |
| `src/BRepReconstruction.cpp:246`, the `1.e-8` unaffected-area check inside `finishLocal` | unmatched today, matched by the Q1.2 detector |

Root causes, in order of severity: (1) the literal-form blind spot — `\b1e-6\b` cannot match
`1.e-6`, which is the project's spelling (`1.e-8` 99, `1.e-7` 81, `1.e-6` 39, `1.e-12` 33,
`1.e-9` 32, `1.e-10` 11, `1.e-5` 9, `1.e-4` 8, `1.e-16` 4, `1.e-14` 2, `1.e-24` 1, `2.e-9` 2,
`1.0e-6` 5, `1.0e-12` 2, `0.000001` 2); (2) a dead API half of the pattern; (3) prose inventoried
as protection, so a comment edit blocks and a value edit does not; (4) `tests/` outside the
inventory; (5) the reason the gap survived B1 — `tools/quality/selftest.py` exercises the
**gate** on synthetic rows and never the **detector**, so a pattern matching nothing executable
passes all 34 legs.

### 20.2 Q1.2a — Detector (`tools/quality/boundaries.py`)

```python
_DIGITS = r"[0-9](?:[0-9'])*"        # C++14 digit separators allowed
_MANT   = rf"(?:{_DIGITS}\.(?:{_DIGITS})?|\.{_DIGITS}|{_DIGITS})"   # 1.  1.0  .5  1
_FLOAT  = rf"{_MANT}[eE]-[0-9]+[fFlL]?"            # negative exponent only, float suffix
_HEX    = rf"0[xX][0-9a-fA-F](?:[0-9a-fA-F'])*(?:\.(?:[0-9a-fA-F']+))?[pP]-[0-9]+[fFlL]?"
_SMALL  = r"0?\.[0]{5,}[0-9]*"                        # written-out small decimals
TOLERANCE_LITERAL = rf"\b(?:{_FLOAT}|{_HEX}|{_SMALL})\b"
TOLERANCE_API = (r"\bPrecision::(?:Confusion|Intersection|Approximation|Angular"
                 r"|PConfusion|PIntersection|PApproximation)\b"
                 r"|\b(?:BRep_Tool|Shape|GFTol|BRepGUtil)::Tolerance\b"
                 r"|\b(?:ToleranceAngular|ToleranceLinear)\b|\bSetTolerance\s*\(")
```

This pattern was validated read-only against the Q1.03 matrix: all 18 spellings match, and
none of `1.e9`, `1.e7`, `1.e100`, `1.e300`, `1e6`, `1.5`, `0.5`, `100`, `1e+8`, `1.e-8x`,
`x1.e-8`, `0x1p20` or `1.5e+3` matches. The first draft of this design wrote `[{_DIGITS}]?`,
which interpolates into a malformed character class and silently failed to match the
trailing-dot form `1.e-8` — the project's dominant spelling. That is the class of detector
bug the spelling-matrix leg exists to catch, and the reason the leg is mandatory rather
than advisory.

Negative exponent is the discriminator: the positive-exponent literals in `src/` (`1.e9` ×22,
`1.e7` ×18, `1.e100` ×4, `1.e300` ×3) are sentinels and scale factors, not tolerances, and are
excluded by construction. `Precision::IsInfinite` is deliberately **not** a tolerance constant
(finiteness guard, 8 lines); if it is to be protected it belongs in a separate `numeric_guard`
category.

The detector runs on a **masked** line, not the raw line:

B3-Q1.7 consumes C++ preprocessing-number tokens before checking for character
quotes, preserving decimal and hexadecimal digit separators. Line comments mask
the physical-line remainder immediately, so even a bare `//` ends at its newline.
Block, string, character and raw-string masking keep their multiline state.

```python
def code_only(text: str) -> list[str]:
    """One entry per physical line: comments, string and raw-string bodies and
    character literals replaced by spaces. States: code, line comment, block
    comment (may span lines), string bodies (an escaped quote or an escaped
    backslash must not end the string), character literals (double quote,
    apostrophe or backslash, each escapable), raw strings R"d( ... )d". An unterminated construct
    ends at EOF, so malformed input still yields a deterministic mask."""
```

Categories and tiers:

| Category | Corpus | Tier | Pattern basis |
|---|---|---|---|
| `geometric_tolerance` | `src/` | mandatory | new detector, code-masked |
| `test_tolerance` | `tests/` | mixed — change and removal mandatory, addition informational | new detector, code-masked |
| `tolerance_prose` | `src/` + `tests/` | informational | same detector, prose-masked remainder |
| `certification_gate`, `validity_requirement`, `atomic_refusal`, `kernel_safety` | `src/` | mandatory | **unchanged patterns, unchanged raw-line matching and unchanged `sha1(line.strip())` hashing** |

Row shape gains two fields for navigation — `layer` (from the existing `layer_of()` table, so a
kernel tolerance and a UI tolerance are distinguishable at a glance) and `kind` (`literal`,
`api`, `prose`). Neither is part of identity. Identity stays `(file, line, hash)`; for the
tolerance categories the hash is taken over the **whitespace-collapsed code portion** of the
line, which removes indentation noise without hiding a value change. The four preserved
categories keep their existing hash basis so their rows stay byte-identical (criterion Q1.09).

### 20.3 Q1.2b — Gate (`tools/quality/gate.py`)

The current protected-path block (lines 214-238) reports only **added** rows: `removed` is
counted and never judged. That leaves a second hole independent of the pattern — replacing
`1.e-8` with a value the detector does not match (`0.5`, or a named constant such as
`toleranceCeiling()`) removes the row and adds none, so the gate exits 0. Fix:

```python
MANDATORY_CATEGORIES   = ("geometric_tolerance", "certification_gate", "validity_requirement",
                          "atomic_refusal", "kernel_safety")
MIXED_CATEGORIES       = ("test_tolerance",)
INFORMATIONAL_CATEGORIES = ("tolerance_prose",)

# A removed row is accounted for only when the same file carries it with the same hash
# in the new set (a pure line shift). Anything else is a real change of a protected line.
unaccounted = [old for old in removed
               if not any(new[0] == old[0] and new[2] == old[2] for new in added)]
```

| Situation | Category | Result |
|---|---|---|
| Row added, hash not in `removed` | mandatory category | mandatory `protected_path_change` (as today) |
| Row removed, hash not in `added` | mandatory or mixed category | mandatory `protected_path_removal` (new) |
| Row added in `tests/` | `test_tolerance` | informational `new_test_tolerance` |
| Row removed or changed in `tests/` | `test_tolerance` | mandatory — an existing test threshold was relaxed or deleted |
| Row added or removed in `tolerance_prose` | informational | reported, never blocks |
| Row shifted, same hash | any | `line_shift_only`, not reported (as today) |

A detector-version marker keeps a mismatched baseline a measurement failure rather than a
wall of phantom findings: the engine writes `detail.protected_path_detector = 2` (Q1.2a), the
gate compares it against the baseline value, defaulting to `1` when absent (Q1.2b), and a
mismatch exits **2** with "the committed protected-path inventory predates the tolerance
detector revision; regenerate with `ci/local-ci.sh quality`".

### 20.4 Q1.2c — Baseline migration

- Regenerate the four gate baselines in the pinned reference container (`ci/local-ci.sh quality`,
  copy the JSONs from `/tmp/opendesigner-ci-san-logs/`), per `docs/quality-baseline/README.md`.
  Baselines are regenerated, never hand-edited.
- Expected inventory: `geometric_tolerance` 18 → 406 rows; `test_tolerance` 848 rows;
  `tolerance_prose` 50 rows; `certification_gate` 88, `validity_requirement` 29,
  `atomic_refusal` 11, `kernel_safety` 9 **unchanged row-for-row**. `metrics.json` grows from
  160,008 bytes by roughly 75 KB.
- Measured correction at Q1.5: detector revision 2 gives `geometric_tolerance` **408** rows
  in 53 files, `test_tolerance` **844** rows in 86 files and `tolerance_prose` **50** rows
  in 21 files, on the Q1.5 tip and on the `1795a10` tree alike
  (`OPENDESIGNER_QUALITY_CORPUS_MANIFEST=<manifest> python3 -c` over
  `boundaries.measure`). The 406/848 above came from the Q1.1 hand probe, whose numeric
  boundaries differ from the shipped detector's lookarounds; the delta is probe method,
  not source drift. The 50 prose rows and the 53-file count match the design.
- Commit order and the green point: **Q1.2b first** (green against the v1 inventory — removal
  detection, tier routing and the version comparison are all inert while both sides report
  detector 1), then **Q1.2a** (knowingly red in isolation: exit 2 on the detector-version
  mismatch, which is the intended bound rather than 388 phantom findings), then **Q1.2c**
  (green tip). CI gates the PR head, so the intermediate SHA must not be merged or treated as
  a green point.
- No tolerance value, assertion, ceiling, timeout or gate tier is weakened anywhere in the
  sequence; the four production source trees are untouched by Q1.2a/b/c.

### 20.5 Acceptance criteria

| ID | Criterion | Evidence route |
|---|---|---|
| Q1.01 | Every executable tolerance expression in `src/` is inventoried in `geometric_tolerance` | 408 rows in 53 files at Q1.5 |
| Q1.02 | Prose occurrences are inventoried in `tolerance_prose` and never block | selftest legs 11, 12 |
| Q1.03 | Equivalent C++ spellings are detected: `1e-8`, `1.e-8`, `1.0e-8`, `.5e-6`, `0.5e-6`, `1E-8`, `1.e-8f`, `1.e-8L`, `1'000e-9`, `0x1p-20`, `0.000001` | spelling-matrix leg |
| Q1.04 | Positive-exponent sentinels (`1.e9`, `1.e7`, `1.e100`, `1.e300`) are not tolerance rows | sentinel leg |
| Q1.05 | Masking handles `//`, multi-line `/* */`, escaped quotes, character literals and raw strings | four masking legs |
| Q1.06 | Removal of a protected expression is mandatory even when the replacement no longer matches the detector | legs 3, 4 |
| Q1.07 | A pure line shift of a protected row stays non-mandatory | extended existing leg |
| Q1.08 | Test tolerances: change or removal mandatory, addition informational | legs 13, 14, 15 |
| Q1.09 | The four unrelated categories are preserved row-for-row (counts and hashes) | baseline diff, leg 18 |
| Q1.10 | A baseline from the previous detector version exits 2 with an actionable message, never a silent comparison | leg 17 |
| Q1.11 | No tolerance, assertion, ceiling or tier is weakened; only Q1.2c changes a baseline | reviewed diff of all three commits |
| Q1.12 | `python3 tools/quality/quality.py selftest` and `ci/local-ci.sh quality` green at the branch tip; `check --changed-from origin/develop` green on the documentation-only change | CI and local run evidence |

### 20.6 Regression tests (`tools/quality/selftest.py`, 34 existing + 26 new = 60)

| # | Leg | Expected |
|---|---|---|
| 1 | `tolerance literal relaxation detected` — `1.e-8` → `1.e-4` in `src/` | exit 1 |
| 2 | `tolerance literal deletion detected` — protected line removed | exit 1 |
| 3 | `tolerance replacement outside the detector detected` — `1.e-8` → `0.5` | exit 1 |
| 4 | `tolerance replaced by a named constant detected` — `1.e-8` → `toleranceCeiling()` | exit 1 |
| 5 | `numeric spelling matrix detected` — the eleven spellings of Q1.03 | all matched |
| 6 | `positive exponent sentinel excluded` | no row |
| 7 | `multi-line block comment suppressed` | no row |
| 8 | `escaped quote suppressed` — `\"1.e-8\"` inside a string | no row, following code still scanned |
| 9 | `character literal suppressed` — double quote, apostrophe and backslash written as character literals | no row, following code still scanned |
| 10 | `raw string suppressed` — `R"(1.e-8)"` | no row |
| 11 | `tolerance comment edit is not a finding` | exit 0 |
| 12 | `refusal message edit is not a finding` | exit 0 |
| 13 | `test tolerance change detected` | exit 1 |
| 14 | `test tolerance removal detected` | exit 1 |
| 15 | `new test tolerance is informational` | exit 0, row reported |
| 16 | `test tolerance line shift is not a finding` | exit 0 |
| 17 | `pre-Q1.2 baseline refused` | exit 2 |
| 18 | `unrelated protection categories preserved` | exit 0, identical row sets |
| 19 | `detector corpus probe` — `boundaries.measure()` over a two-file temp corpus holding both a `1.e-8` comparison and a `1e-6` comment, asserting the code/prose split | split asserted |
| 20 | OCCT tolerance API detected | API matches and exclusions checked |
| 21 | Duplicate protected row removal detected | exit 1 |
| 22 | Decimal digit separators scanned through masking and both corpus inventories | exact code rows and hashes; no prose rows |
| 23 | Hexadecimal digit separators scanned, including alphabetic hex digits | exact code rows and hashes; no prose rows |
| 24 | Genuine character literals after separated numbers, including escaped and `u8` forms | character bodies masked; following tolerances preserved |
| 25 | Empty line comments, trailing `//`, consecutive comments, blank lines, CRLF and EOF | following code lines inventoried |
| 26 | Multiline block comments, raw strings, quoted bodies and unterminated EOF | exact column-preserving mask and code/prose inventories |

The original spelling matrix tests the regex directly. B3-Q1.7 adds scanner-to-inventory
coverage: legs 22–25 fail with the scanner at `2f9567a` and pass after correction;
leg 26 preserves the multiline contract. The complete suite passes 60/60.
All seven protected inventories (1,439 rows) and their hash multisets are identical
to the committed revision-2 baseline; no baseline migration was needed or performed.
See `LOCAL_AI_PROGRESS.md` §48 for commands and current-session evidence.

### 20.7 Non-goals and limitations of Q1.2

- **Statement-level hashing is out of scope.** 78 of the 406 production rows are continuation
  fragments of multi-line statements, so a clang-format reflow of such a statement still trips
  the gate — the behaviour B3-F002 recorded and concluded was "the gate doing its job". A
  normalised-logical-statement hash would remove that noise; registered as a follow-up (Q1.3).
- **Prose suppression for the other categories is out of scope.** 37 of the 88
  `certification_gate` rows and 1 of the 9 `kernel_safety` rows are prose-only today; masking
  them would change those inventories and break Q1.09. Also Q1.3.
- **Named tolerances are tracked at their definition, not at their use.**
  `constexpr double integrationTolerance=1.e-12;` (`src/BRepMeasurement.cpp:26`) is protected
  because the literal is on the line; a call site that passes the name is not, and a change
  to the definition is caught while a change to a call-site argument is not.
- **No production or test source changes, no tolerance value touched, no baseline regenerated**
  by Q1.1 or Q1.2. B3-F003 (container `quality` route does not gate `tidy`/`format`) stays
  separate and open.

## 21. B3-Q2 — Local container clang-tidy gate (approved design)

**Status (2026-12-12):** Q2.1 analysis complete; Q2.2 records the approved design
only, from `develop` at `23e69e59867500550afc17f8b1be8558114a7367`, on
`refactor/v0.5.7-b3q2-local-tidy-gate`. Both tasks are attributed to **Codex CLI**.
Q2.3 implements the approved flag change and eight runner regressions. Q2.4 validates
the pinned reference-container route on source `25776b9`: **60/60** quality selftests,
**8/8** checkout runner tests, explicit tidy gate **0 mandatory / 0 new**, unchanged
baseline bytes and successful cleanup. **Q2.A1–Q2.A6 pass; B3-F003 is closed locally
on this branch (2026-12-12)**. Formatting remains advisory and header-only analysis
stays deferred to B3-Q3. Commands, limitations, Codex CLI attribution and all five
tasks' timing are recorded in `LOCAL_AI_PROGRESS.md` §49 and the append-only
`LOCAL_AI_TASK_TIMES.csv`. This branch is not merged.

### 21.1 Q2.1 findings and scope

`ci/local-ci.sh:run_quality()` invokes `tidy` without `--gate`. It writes a report
but bypasses the existing baseline comparison in `tools/quality/quality.py`, so
new Tier M findings and collected per-file analysis failures cannot fail the route
through that comparison. Zero eligible files, missing tools and other exceptions
can already fail; this correction must preserve those refusals.

The local route analyzes all tracked production/test `.cpp` translation units
from the staged corpus manifest. GitHub's PR route in `.github/workflows/quality.yml`
resolves changes under `src/` and `tests/` against the merge base and passes
`--only` to warnings, tidy and formatting; it analyzes whole selected files, not
changed lines. Those changed-file steps are PR-only and omitted on push/manual
events. Local full-corpus coverage intentionally remains broader. Do not introduce
changed-file filtering or attempt scope parity in Q2.

GitHub already invokes `tidy --gate` against committed
`docs/quality-baseline/tidy.json`. The baseline inspected during Q2.1 contains
1,064 Tier M occurrences, 23,696 Tier I occurrences and 13 analysis failures;
these are stored values, not fresh analyzer results. Headers can yield diagnostics
through selected translation units. Header-only or deletion-only selections can
leave no eligible `.cpp` file and are currently refused rather than expanded to
dependent translation units. **Header-only analysis is deferred to B3-Q3.**

### 21.2 Approved implementation contract (not implemented by Q2.2)

Add only `--gate` to the local tidy invocation; preserve its compile database,
worker count, output path and full-corpus scope:

```bash
python3 tools/quality/quality.py tidy --compile-db /build/compile_commands.json --workers ${build_jobs} --out /logs/tidy.json --gate
```

Reuse `gate.check_list()` unchanged, including these existing semantics:

- Finding identity excludes line numbers. Known signatures with only known message
  digests (including subsets) remain historical; a new digest at a known signature
  is new debt. No occurrence-count tightening is part of Q2.
- With matching analyzer versions, new Tier M debt exits **1**; new informational
  debt remains visible and exits **0**. Analyzer-version differences downgrade new
  correctness findings to visible version-sensitive information. The existing
  version comparison covers multiple recorded tools, not only clang-tidy.
- New analysis failures exit **2**, taking precedence over Tier M debt. Exact
  baseline-known failures remain visible without blocking.
- Preserve JSON output before gating. Keep the existing `&&` sequence: failed tidy
  skips formatting, its status is captured and returned through the container,
  ownership wrapper, outer `set -e` script and cleanup trap. No exit-handling
  rewrite is needed; formatting must never overwrite a failed tidy status.
- Formatting remains an advisory measurement, without source changes or a gate.
  Adding `--gate` to `format` currently has no effect because that command does not
  consult the flag; Q2 must not add it or change formatting policy.

During implementation, update the route descriptions in `docs/LOCAL_CI.md` and
`docs/quality-baseline/README.md` to show `tidy --gate`. Baseline regeneration stays
a separate deliberate operation; no baseline change is needed for this correction.
No script, gate, selftest or baseline is changed by this design-record task.

### 21.3 Eight proposed regression cases

Use synthetic fixtures and a controlled runner harness exercising the actual local
command sequence without a CAD build. Existing gate selftests alone do not protect
the runner invocation or status propagation. This approved design-time matrix is
implemented by Q2.3 and passes all eight cases in Q2.4; see §49 for execution evidence:

| ID | Case | Required result |
|---|---|---|
| Q2.R1 | New Tier M finding, matching analyzer versions | Tidy verdict and outer runner exit **1** |
| Q2.R2 | New Tier I finding only | Visible informational finding; exit **0** |
| Q2.R3 | Historical finding, line shift or known digest subset | Exit **0** |
| Q2.R4 | New digest at a known Tier M signature | Exit **1** |
| Q2.R5 | Version mismatch with a new Tier M finding | Visible version-sensitive finding; exit **0** |
| Q2.R6 | New analysis failure, including alongside Tier M debt | Exit **2**, preserved by the runner |
| Q2.R7 | Baseline-known failure only | Visible carried failure; exit **0** |
| Q2.R8 | Formatting deviation after successful tidy | Advisory report; exit **0**; source unchanged |

### 21.4 Acceptance criteria for implementation and validation

| ID | Criterion |
|---|---|
| Q2.A1 | The actual local tidy invocation carries `--gate`, keeps its compile database, worker count and JSON path, and retains full-corpus scope without `--only` |
| Q2.A2 | All eight cases Q2.R1–Q2.R8 pass with existing gate semantics unchanged; the harness verifies runner status propagation, a tidy report on failure and that formatting cannot overwrite a failed tidy status |
| Q2.A3 | Removing `--gate` from the invocation makes the regression coverage fail, proving integration coverage rather than only testing the gate directly |
| Q2.A4 | One pinned reference-container `ci/local-ci.sh quality` run shows an explicit tidy gate verdict and preserves informational and advisory formatting policy |
| Q2.A5 | Committed baselines remain unchanged; no baseline regeneration, policy weakening or source formatting is absorbed into the fix |
| Q2.A6 | Route documentation describes `tidy --gate`; header-only analysis remains deferred to B3-Q3 |

Q2.2 accepts this design record only. It does not claim that these implementation
criteria have passed or close B3-F003.

**Q2.4 acceptance (2026-12-12, source `25776b9`, Codex CLI).** Q2.A1 is verified
by the actual full-corpus invocation; Q2.A2 by eight runner integration tests;
Q2.A3 by the preserved Q2.3 negative-control evidence on the unchanged runner;
Q2.A4 by the pinned container run (exit 0, explicit tidy verdict, retained M/I
historical debt and advisory formatting); Q2.A5 by byte comparisons of all nine
committed baseline JSONs and all 217 staged production/test source files; Q2.A6
by the route documentation and Q3 deferral. Container cleanup returned 0 and left
no task-owned container or ownership directory. No source, script or gate policy
was changed during Q2.4 validation, and no baseline was regenerated.

**Q2.5 delivery correction (Codex CLI).** Review found that the eight runner
regressions were documented and executed locally but absent from permanent
automation. Before delivery, an unconditional `Local quality runner regressions`
step was added to `.github/workflows/quality.yml`, invoking
`python3 tools/quality/test_local_runner.py` on PRs, pushes to `develop` and manual
runs. It runs on the checkout because staging excludes `ci/`; no changed-file
condition, advisory status or gate policy change is introduced. PR and workflow
verification are recorded in `LOCAL_AI_PROGRESS.md` §49.

### B3-Q2.7 — Approved GUI diagnostics for PR #99

Q2.6 reproduced load sensitivity but none of the three CI failures. Limit this
step to observations in the existing tests.

- Separate background popup observation, empty selection and absent command
  session checks in their existing order. Invoke the popup once.
- Record native exposure, QWidget and native frames, viewport and anchor target
  before manual projection placement and on failure. Use the existing positioner
  trace for actual fit and move decisions. Keep native placement and waits intact.
- Emit monotonic stage and cumulative timings for HiDPI revolutions. Identify
  the active stage even if CTest terminates the process.

Acceptance requires building the shared target, running all three registered
tests and reviewing the diagnostics and unchanged predicates, MATRIX verdicts,
timeouts and scheduling. No readiness changes, retries, production edits, gate
changes or baseline regeneration. The investigation remains open until failure
evidence identifies a cause. Header-only analysis remains deferred to B3-Q3.

## 22. B3-Q3 — Changed-header analysis (approved and implemented)

### Investigation and scope

Codex CLI reviewed `corpus.py`, `include_graph.py`, `quality.py`,
`compiler_warnings.py`, `tidy.py`, `gate.py`, `.clang-tidy` and the GitHub Quality
workflow on `develop` at `aeb847d`. B2-F003 remains open. This section proposes
implementation work. The approved implementation and its validation limits are
recorded below.

The corpus contains tracked `.cpp` and `.h` files in src/tests. Both analyzers
intersect a nonempty `--only` list with corpus `.cpp` paths. Headers never expand
to includers. A header-only list gives warnings zero targets (CLI exit 2) and
makes tidy raise a no-target error. A header plus an unrelated changed `.cpp`
can succeed without analyzing any includer of that header. This is a coverage
blind spot even though a header-only change does not currently return a clean
zero-target success. Existing selected units can report header diagnostics.
`.clang-tidy` already enables a src/tests header filter.

`quality.py --changed-from` currently supplies changed paths to the metrics gate,
not warnings/tidy target selection. The workflow instead passes a newline-based
`git diff --name-only` list to all three changed-file commands. Rename status and
old names are lost. Deleted paths cannot be analyzed in HEAD. An empty `--only`
is currently indistinguishable from an omitted scope and expands to full corpus.

The architecture graph scans literal includes, including inactive branches, and
resolves using local/src/tests paths plus a unique-basename heuristic. It ignores
read failures and has no compiler search-path, macro or generated-header model.
Its unresolved entries become aggregate external counts. It must not be used as
proof that a changed header has no dependent translation units. Preserve its
architecture measurement semantics and baseline representation.

Read-only probe using build_corpus and include_graph.measure on this checkout
found 217 measured files, 68 headers, 149 translation units and 519 edges.
Reverse transitive traversal found 58 units for src/CadViewport.h and 5 for
tests/CommandPanelTestHelpers.h, versus zero targets for either current header-only
selection. All 68 headers have at least one lexical dependent unit. These are
lexical observations, not compiler-verified coverage or performance measurements.

### Proposed selection contract

1. Introduce one shared selection planner for warnings and tidy. Keep corpus
   membership and gate identities unchanged. Explicit selection must distinguish
   omitted scope, empty scope, changed-source selection, fallback and error.
   No-scope local commands continue to measure the full corpus exactly as today.
   Keep direct `.cpp` selection supported. A header passed explicitly must receive
   the same dependency expansion and coverage checks as a changed header.
2. Produce a versioned selection manifest once after configure/build in Quality.
   Read `git diff --name-status -z --find-renames <merge-base> HEAD` with checked
   subprocess status and a NUL-safe parser. Record base/head IDs and both names of
   renames. Inspect all changed paths before filtering so build configuration,
   analyzer configuration and dependency inputs can trigger conservative fallback.
   A shallow/missing revision or failed diff is an error, never an empty change.
3. Normalize compile database file paths against each entry's directory. Preserve
   argument vectors and working directories. Retain all distinct commands for a
   unit instead of silently overwriting duplicates. Canonicalize aliases without
   escaping the repository or confusing duplicate basenames. Conflicting commands
   require analysis of each distinct context, or an actionable unsupported-context
   error until that support exists. Missing/invalid entries must remain visible.
   Do not invent flags, guess a nearby unit, or compile headers as standalone units.
4. Discover current dependencies with the configured compiler and each relevant
   compile command, using dependency-only output directed to temporary files.
   Remove compile/output/dependency side-effect flags while retaining language,
   defines, include directories, forced includes and working directory. Do not
   execute the command through a shell. Response files and wrappers must be
   resolved explicitly or reported unsupported. Include generated and system-marked
   project headers in discovery. Generated nodes can connect a tracked header to a
   corpus unit without becoming new measured corpus members. Discover every corpus
   unit/context to establish a complete reverse dependency map for this build.
5. Combine compiler dependencies with conservative literal-include reachability
   to account for inactive conditional includes. Use a separate resolver carrying
   provenance and uncertainty, not the architecture graph's basename heuristic.
   Recognize quoted and angle includes with actual search paths and forced includes.
   A successfully resolved unique include contributes an edge. Cycles use a visited
   set. Macro includes, ambiguous resolution, unreadable files, generated inputs or
   unsupported constructs must mark uncertainty rather than disappear. Compiler
   dependencies establish active coverage, while lexical edges conservatively
   broaden selection. Neither proves all preprocessor configurations are tested.
6. Select the union of directly changed surviving `.cpp` units and every transitive
   dependent corpus unit of changed surviving headers, across all configured
   contexts. Sort and deduplicate contexts deterministically. Keep project header
   findings from selected units, including unchanged files. Do not filter the
   findings back to the original changed list. Preserve current identity, digest,
   tier, analyzer-version and known-failure rules unchanged.

### Change types, fallback and failures

| Condition | Required behavior |
| --- | --- |
| Added/modified header | Resolve HEAD dependents and require active coverage in at least one supported compile context. Select all conservative dependents, not a representative unit. |
| Renamed header | Record old/new paths and select the entire current TU corpus. This avoids claiming HEAD can reconstruct old reverse edges. Check new-path coverage and report the removed identity. |
| Deleted header | Select the entire current TU corpus. Never invoke an analyzer or formatter on the removed path. Successful current analysis can validate removal when no dependency still requires it. A remaining unresolved include is an error. |
| Deleted source | Record deletion, do not analyze absent source. Conservatively select the current corpus when deletion affects dependency interpretation. |
| Include/build/config changes or uncertain graph | Select the entire current corpus with a recorded reason. No arbitrary fan-in cap or truncation. |
| Missing selected compile entry / malformed database | Report selection coverage failure and exit 2. A full fallback cannot repair missing compilation context. List paths and configure/build remedy. |
| Dependency scanner fails | Attempt full current-corpus analysis where valid commands exist and preserve diagnostics. Do not claim complete changed-header coverage unless usable dependency evidence is recovered. Otherwise exit 2. |
| Added/modified header has no active includer, even after fallback | Exit 2 with an explicit unvalidated-header report. Require a real project/test TU or supported configuration that consumes it. No fabricated standalone harness or silent exemption. This stricter coverage contract is proposed for approval. |
| Only inactive conditional coverage | Analyze conservative dependents, report inactive coverage, then exit 2 if no supported context actively includes the changed header. Testing every possible define combination remains outside scope. |
| No relevant changes | Emit a verified not-applicable selection with reason. Skip changed-file warning/tidy invocation explicitly. Full metrics and selftests still run. |
| Relevant changes yield zero targets | Full fallback where possible, otherwise exit 2. An empty selection must never silently become success or full scope through Python truthiness. |
| External/unsupported file types | Report exclusions explicitly. Keep `.cpp`/`.h` corpus policy. A changed include-like file consumed by a corpus unit (e.g. `.inc`) triggers full fallback and coverage checking. Unrecognized C++ extensions require explicit unsupported-scope reporting, not a clean header-coverage claim. |

Full fallback is conservative target selection, not permission to hide unresolved
coverage. New selection failures are infrastructure errors outside historical
analyzer-failure matching and are not baseline-regenerated away. Analyzer failures
from actual warning/tidy runs retain their current known/new matching rules.
Precedence remains infrastructure/measurement error 2, mandatory regression 1,
otherwise 0. Reports distinguish selection completeness from analyzer success.

The manifest records input revisions, corpus/database/config fingerprints, changed
statuses, selected contexts, header-to-unit reasons, unresolved inputs, fallbacks,
coverage status and timings. Consumers reject mismatched/stale manifests. Initially
reuse only within the same job, with no cross-run cache. Dependency scans must not
write build objects or overwrite compiler-generated dependency files.

### CLI, workflow and policy boundaries

Proposed CLI additions are `quality.py select --changed-from <base> --out <manifest>`
and `warnings|tidy --selection <manifest>`. Exact option names remain an
implementation detail. Reject ambiguous combinations with `--only`. Explicit
`--only` headers use the same planner without needing a Git change list. Local
no-scope calls require neither Git history nor a selection manifest, preserving
the staged-manifest full-corpus route and its existing known analyzer failures.

Quality creates and validates one selection manifest after its existing build,
then shares it across both mandatory analyzers. Keep `--gate` on both commands.
Keep full metrics measurement, architecture gates and unconditional selftests and
eight runner regressions. Publish the selection report and available analyzer
reports even on failure, while preserving the original failure exit status.

Formatting remains advisory and uses only existing changed source/header files,
never the expanded TU set. Deletions are reported and skipped. A verified empty
format selection prints not-applicable and never triggers whole-repository format.
Do not change `.clang-tidy`, gate policy, timeouts, worker limits or baseline JSONs.
Selection validation adds explicit coverage errors, subject to approval, without
reclassifying existing findings. B2-F003 closes only after implementation acceptance.

### Proposed permanent regression coverage

Each case must assert selected contexts, coverage reasons and exit status. Use
synthetic fixtures, then real compiler/clang-tidy integration in the pinned image.

| Case | Expected evidence |
| --- | --- |
| Q3.R1 Direct header-only change | Unchanged includer selected by both analyzers. New mandatory header finding exits 1. |
| Q3.R2 Transitive chain and cycle | All reachable units selected once per context, termination guaranteed. |
| Q3.R3 Mixed unrelated source/header changes | Union includes header dependents and changed source. No lost header coverage. |
| Q3.R4 Added header with/without consumer | Consumer analyzed, orphan explicitly exits 2. |
| Q3.R5 Rename, with and without Git rename detection | Old/new identity handled, full fallback, no removed path invocation. |
| Q3.R6 Deleted header | Full fallback passes valid removal, unresolved surviving include exits 2. |
| Q3.R7 Deleted/renamed TU | No absent-file invocation, correct surviving corpus/context selection. |
| Q3.R8 Missing/empty/malformed compile DB | Actionable exit 2, no success or arbitrary borrowed flags. |
| Q3.R9 Multiple commands, relative paths and spaces | Correct working directories, all contexts retained, NUL-safe names. |
| Q3.R10 Duplicate basenames/search-order ambiguity | Exact compiler resolution or recorded full fallback, no guessed unique identity. |
| Q3.R11 Angle, forced, macro and generated includes | Active dependencies found, unsupported discovery cannot yield false clean coverage. |
| Q3.R12 Conditional include and inactive-only header | Conservative selection, active/inactive distinction, unsupported coverage exits 2. |
| Q3.R13 Empty changes vs empty relevant selection | Verified not-applicable versus full fallback/error, omitted scope still full corpus. |
| Q3.R14 Scanner timeout/read error/stale manifest | Bounded failure, artifacts retained, exit 2 unless coverage is recovered. |
| Q3.R15 Existing baseline semantics | Historical digest subsets/line shifts pass, new digest/tier M blocks, tier I and version rules preserved, new/known analysis failures retain precedence. |
| Q3.R16 Formatting and local route | Only changed existing files formatted advisory, full-corpus local warning/tidy gate sequence unchanged, existing eight runner cases pass. |
| Q3.R17 Workflow integration and negative control | Header-only PR fixture reaches both real analyzer commands. Disabling expansion loses the expected header finding and makes the regression fail. |
| Q3.R18 Configuration and extension changes | Full fallback for changed include/build inputs, unsupported source types visible, no silently excluded dependency. |

Register these tests in permanent Quality validation, with tool absence an explicit
failure in the pinned integration environment. Retain all 60 existing selftests
and eight runner cases. Do not claim isolated planner mocks establish analyzer
header coverage. Verify mandatory fixture diagnostics in the header itself and
unchanged project header-filter configuration. New/known failure tests must avoid
silently broadening baseline exemptions.

### Performance and acceptance criteria

Reverse traversal is O(V+E) after discovery. Compiler discovery visits all configured
corpus contexts, so a header-only change can cost more than today's source-only
selection. A core header can select most of the corpus. Renames/deletions and
uncertainty deliberately trade speed for full analysis. Retain bounded worker pools
and existing per-file analyzer limits. Dependency discovery needs explicit bounded
per-command and overall budgets, chosen from measurements during implementation,
with timeout reported as failure rather than success. No timing figures are
estimated here.

Measure discovery, selection and analyzer wall times separately for a leaf header,
CadViewport.h, a transitive test helper and full fallback on the pinned image.
Record counts, peak resource observations and cold/warm conditions. Share the
manifest between analyzers and scan unchanged dependency inputs only once per job.
Any later persistent cache requires content/config/toolchain fingerprints and
invalidation tests. Do not change CI budgets to conceal a performance regression.

Acceptance requires all regression cases above plus existing 60+8 suites passing,
negative-control failure, real header-only mandatory diagnostic detection, complete
reasoned manifests, equivalent full-versus-selected findings for selected header
fixtures, and unchanged baseline bytes and gate identities. Validate rename/delete,
missing context and unresolved coverage outcomes in the actual workflow sequence.
Record performance before delivery. No production/CMake behavior change, baseline
regeneration or advisory-formatting change belongs in this package.

### B3-Q3.3 implementation record

`tools/quality/selection.py` supplies the shared compiler- and lexical-dependency
planner and integrity-checked selection manifest. Warnings and tidy consume every
retained command context, deduplicate findings, and retain their existing gate
semantics. GitHub Quality runs the permanent selection regressions and shares the
manifest across warning/tidy gates. Formatting remains advisory and scopes only
to changed existing files. The local no-scope route remains full corpus. No C++
production files or baseline JSON changed.

Verified in the pinned reference container: 60/60 quality selftests and 19/19
header-selection tests passed; the selection suite uses real g++, clang-tidy and
clang-format and its negative control fails when dependency expansion is removed.
The eight runner tests passed on the checkout (2.831 s); attempting those tests
inside the pinned staged container failed because staging intentionally omits
`ci/local-ci.sh`, which the tests inspect. No claim is made for an in-container
runner result. Focused selection regression suite time was 2.657 s in the
container. One leaf-header discovery probe scanned the 149-unit corpus in 57.418
s (57.522 s total), selecting all 149 units but returning `error` with 27 missing
context/coverage errors and 16 fallback reasons. This is a conservative refusal,
not an accepted clean gate result; missing compilation entries and the orphan
`tests/FaceSelectionTest.h` prevent complete coverage in this staged compile DB.
The production workflow therefore requires a complete supported compilation
database for changed-header validation. Only the leaf-header scenario was timed;
CadViewport, helper-header and full-fallback performance scenarios were not run.
No peak resource measurement was captured. Full reference-container `quality`
validation, full analyzer corpus checks, CTest, sanitizer, GUI and physical
Fedora KDE/Wayland/HiDPI checks were not run for this implementation task.

### B3-Q3.4 resumed reference-validation record

Resumed from `64e8444` on 2026-12-14 using approved Podman escalation on Kubuntu.
The existing pinned reference image verifies Clang/tidy 18.1.3, CMake 3.28.3,
Python 3.12.3, Qt 6.4.2 and OCCT 7.9.3. Initial reference build: 517/517 steps
PASS in 322.23 s. The unchanged full `ci/local-ci.sh quality` route passes,
exit 0, in 810.89 s. All **87 quality regressions PASS / 0 FAIL** (60 selftests,
19 real-tool selection cases, eight runner cases). The runner's staging exclusion
is handled with a byte-identical file through its existing test override. Container
ownership/cleanup regressions: eight PASS. The prior blocked record remains
historical; its timing CSV row is unchanged.

**B3-Q3 acceptance and B2-F003 remain open.** All four real-corpus selection
probes refuse with exit 2: 149 selected units, 349 available contexts, 26 errors
for 13 conditionally omitted units. Header scenarios have 15 fallback reasons;
CMake input adds a sixteenth. Header active consumer counts are 2/58/5. Discovery
is 56.746–57.737 s on warm inputs. The previous absent `FaceSelectionTest.h`
input explains the additional historical error/reason structurally; the old
manifest remains unavailable.

Full metrics gate: zero new findings, no measurement/worker failures, 31 baseline
unmeasured files. Direct diagnostics distinguish nine declaration-only headers,
four Qt include-context failures and 18 Boost include failures. Warning gate:
zero new findings; tidy: zero mandatory and two informational findings. Both
carry 13 known analyzer failures, which do not exempt new selection coverage
errors. Real clean-header gates also pass; all regression negative controls pass.
The common 349-context manifest workload was analyzed once: warnings 215.224 s,
tidy 1,589.252 s; both return exit 2 with coverage errors retained, no new analyzer
failures. Warning identities and tidy identity/digest pairs match no-scope output.
All four scenario units/context maps compare equal; no redundant analyzer sweep
per equivalent scenario was made. Final task-container inventory is empty.

The full [validation record](B3_Q3_4_VALIDATION.md) records exact commands,
results, timings, resources and targeted correction proposals. Implementation,
CMake, baselines, analyzer configuration and gate policies remain unchanged.
No Q3.5, push or PR. Next step is maintainer review of the proposed real-context
integration and diagnostic corrections in a separately authorized task.

### B3-Q3.4a — Corrective configured header coverage

From `abef375`, the corrective design was persisted before implementation in
[B3_Q3_4A_DESIGN.md](B3_Q3_4A_DESIGN.md). The user authorized distinguishing
intentionally inactive platform/toolkit units from genuinely missing commands.
The original strict gate/error semantics remain; only current-configuration scope
is made explicit with build-generated proof. No baseline-known-failure waiver.

The eleven experiment commands now come from the real Boost target and the Box
observer command from its supported enabled target in quality builds. Quality
configure requires the real prerequisites; ordinary runner routes remain OFF for
Box Shadow. The actual Qt<6.11 cross-screen branch supplies a hash-bound inactive
record. No other absent command can be inferred inactive. The schema-2 selection
manifest preserves all 149 corpus TUs, discloses the one inactive TU in JSON and
CLI output, and requires every configured active TU/context. Direct inactive
changes and headers without active consumers still return exit 2.

Reference configuration is now **417 DB rows, 148 active measured TUs, 361 distinct
contexts, one explicitly inactive Qt 6.11 TU**, resolving the 13 Q3.4 findings as
12 real commands plus one supported configuration distinction. Leaf header selects
only two TUs/14 contexts with zero errors/fallbacks; real compiler/tidy gates both
exit 0 with no new findings or analyzer failures. Observer header has three active
consumers and zero uncertainty. A directly changed inactive project TU exits 2.

Final reference regressions: **60 selftests + 8 runner + 28 selection = 96 PASS,
0 FAIL**; the original 19 selection cases and nine focused correction cases all
remain active. Ownership suite: **8 PASS / 0 FAIL**. Full metrics/architecture gate:
exit 0, zero mandatory/informational findings and measurement/worker failures;
13 unmeasured files remain (nine declarations, four Qt header-reference gaps).
All baseline bytes, gate policies, C++ production/tests and budgets are unchanged.

The initial live-wrapper-edit build command exited 127 after all 405 compile/link
steps completed; a fresh stable configure/build passed. Two approval-review
timeouts were resolved by approved narrower container actions. Full evidence,
commands, measured timings and residual limitations: [B3_Q3_4A_RESULTS.md](B3_Q3_4A_RESULTS.md).
No full no-scope analyzer sweep, CAD CTest, sanitizer or physical GUI acceptance
is claimed. No push, PR or Q4. B3-Q3/B2-F003 implementation acceptance remains for
maintainer review of this local corrective delivery.

### B3-Q3.4b — Final reference-container acceptance blocked

Validation of `e9d5039` on 2026-12-14 preserves the complete implementation,
CMake/CI, baseline bytes and gate policies. The full pinned quality route executes
and **fails exit 2** in 1,004.41 s: eleven new clang-tidy signal-11 failures on Boost
experiment TUs, plus three mandatory BoxShadowObservation.cpp finding identities.
The one-TU unchanged-check reproduction identifies `modernize-use-constraints`
processing `boost::multiprecision::abs` in Boost 1.83. No checker was disabled.
The legacy Qt missing command remains its one known inactive-platform failure;
it does not waive the new crash strings.

All **96 quality regressions and eight ownership checks pass**. Four real selection
scenarios succeed with complete active configured scope: leaf 2 TUs/14 contexts,
core 58/195, helper 5/5, full fallback 148/361. Each preserves the 149-TU inventory
and explicitly reports the Qt<6.11 inactive TU. Leaf/helper real warning/tidy gates
pass. Current Git/CLI header, mandatory, rename, delete and known-failure refusal
workflows pass with expected exits 0/1/2. Expanded core/full analyzer results and
actual per-scenario timings/resources are recorded in the validation report.

**B2-F003 remains OPEN.** Passing functional header coverage does not override the
failed full route or incomplete analyzer coverage. No source fix, policy relaxation,
baseline regeneration or Q4 work belongs in this documentation-only task. The next
step is separately authorized correction/investigation of the pinned analyzer
crash and mandatory observer findings, then fresh failed-check acceptance evidence.
See [B3_Q3_4B_VALIDATION.md](B3_Q3_4B_VALIDATION.md) for exact commands, counts,
platform limits, cleanup and task timing. No push, PR or merge.

### B3-Q3.4c — Analyzer investigation and corrective proposal

Documentation-only investigation of `4d95442` on 2026-12-14 reproduces all11
Boost crashes individually and all3 mandatory observer identities. Matched archived
pre-Q3 configuration has all417 normalized commands identical to current; its old
adapter reproduces crashes and the same complete observer finding list. New
compilation contexts exposed existing issues. A minimal valid C++ fixture and
upstream fix identify a null-TypeLoc bug in modernize-use-constraints. Proposed
correction retains dependency traversal and all enabled checks; upstream's separate
system-header exclusion is not proposed. Observer findings require distinct
allocation-free failure reporting, checked iterator offset, typed infinity and
TLS initialization/publication hardening. No changes implemented or approved.

See [investigation, exact reproductions and corrective design](B3_Q3_4C_INVESTIGATION.md).
Twelve current real compiler syntax checks pass; analyzer failures still block.
**B2-F003 remains OPEN.** Stop for maintainer approval before implementing the
proposed corrections. Q3.4b's96+8 suite results remain historical; not re-run here.
No code/configuration/baseline/policy edits, push, PR or Q4.

### B3-Q3.4d.1 — Pinned analyzer null-guard backport delivered locally

2026-12-14, baseline2f579fa: shared local/GitHub recipe applies only the PR92019
null-TypeLoc guard to LLVM18.1.3's checker. Rebuild one object and relink all stock
checker modules; preserve243 configured/537 available checks and system-header
traversal. Source/patch/packages/final binary are locked; independent builds and
reference image yield the same SHA. GitHub wiring validated locally, not remotely.

All11 real compiler/tidy calls complete;28 controls PASS,96 quality regressions
PASS. Real stock crash gates2. Patched11-file gate now exits1 with14 newly measurable
M/56 I identities and zero analyzer failures. Observer retains3 M identities/gate1;
no source repair, suppression, baseline/policy change. B2-F003 stays OPEN.
[Execution, provenance, exact commands/costs and remaining work](B3_Q3_4D1_RESULTS.md).
Full route/ownership/physical checks not rerun. Next: maintainer review, then
separately authorized observer and experiment-finding corrections. No push/PR/Q4.

### B3-Q3.4d.2 — Observer hardening; experiment findings classified

2026-12-14, baseline94ad93f: approved observer corrections delivered locally.
Failure status/catches do not allocate; Unresolved text is prepared in guarded
construction. Block-local TLS initialization retries safely, publication/read
commit by noexcept swap, infinity is typed double and iterator offsets checked.
All3 observer M identities disappear; real compiler/tidy gates0. Final5 focused/
geometry/receipt/history/Undo tests and96 quality regressions PASS. Header scope
4 consumers/10 contexts; complete150-TU inventory and explicit inactive Qt retained.
CI staging now includes the tracked analyzer recipe C++ sources with .odc exclusion,
repairing corpus presence without dropping manifest entries or changing policies.

The14 experimental identities/23 M occurrences remain unchanged (fresh gate1,
0 analyzer failures), with [locations/severity/evidence/proposals](B3_Q3_4D2_DIAGNOSTIC_CLASSIFICATION.md).
[Execution, exact commands/costs and limits](B3_Q3_4D2_RESULTS.md). No source fix
outside observer scope, baseline regeneration, tolerance/gate change, push/PR/Q4.
B2-F003 OPEN. Stop for maintainer review before those separately proposed fixes
or fresh complete reference acceptance.

### B3-Q3.4d.4 and B3-Q3.4e — Reference decision at 9a6d89e

The [six approved packages](B3_Q3_4D4_RESULTS.md) resolved all 14 remaining
mandatory tidy identities. [Reference acceptance](B3_Q3_4E_ACCEPTANCE.md)
confirmed zero crashes and no new mandatory analyzer diagnostics across all
configured contexts. The 96 quality regressions, eight ownership checks, header
and fallback gates passed. CAD recorded 189 passes and one timeout, which passed
alone under its unchanged budget. The official route stopped with exit 1 on a
metrics finding covering two changed test-tolerance line hashes. **B2-F003 stays
open** pending maintainer review and successful full acceptance.

### B3-Q3.4e.1–2 — Final acceptance and B2-F003 closure

On 2026-12-15 the maintainer approved exactly the SectionPrismDomainsTest.cpp
test-tolerance row migration after the classifier hash was restored in
`432916a`. The [pinned quality route](B3_Q3_4E_ACCEPTANCE.md#approved-migration-and-final-acceptance)
passed with exit 0. The complete header selection evidence, 96/96 quality
regressions, 8/8 ownership checks and unchanged policies satisfy the B3-Q3
acceptance criteria. **B2-F003 closed.** The 190/190 CAD result applies to
the isolated earlier build, with subsequent classifier coverage documented
in the focused follow-up.
