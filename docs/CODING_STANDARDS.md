# OpenDesigner Coding Standards

Status: **proposed baseline, established by Phase A1 of the Code Quality & Architecture Audit.**
This document records the conventions OpenDesigner already follows, states which of them are
required and which are recommended, and resolves the places where upstream guidance disagrees
with the existing code base. It changes no source file: adoption is gated and measured in
`docs/CODE_QUALITY_AUDIT.md`.

- Established on branch `audit/v0.5.7-a1-coding-standards`, baseline `develop` @ `2198cc7`
  (PR #88 merged, P3B.2.4 corrective physical acceptance complete).
- Every "current practice" count in this document was measured in this session against
  `src/` and `tests/` at that baseline. Every upstream rule is quoted from a fetched upstream
  source, listed in section 2.

## 1. Scope and precedence

Standards apply in this order of authority:

1. **Architecture principles in `AGENTS.md`** — non-negotiable, never overridden by style
   preference (geometry-first B-Rep editing, isolated candidate + certification before commit,
   tolerance ceilings, no uncontrolled healing, reuse of existing modules).
2. **Kernel and safety rules** — `docs/OCCT_KERNEL_POLICY.md` (OpenCASCADE 7.9.3 minimum,
   pinned reference 7.9.3, no `OCC_VERSION_HEX` gates below the minimum).
3. **This document** — coding conventions.
4. **Upstream guidelines** — C++ Core Guidelines, OCCT coding rules, Qt style, Modern CMake.
   These inform and justify the conventions; they do not override 1–3.

Rule classes used throughout this document:

| Class | Meaning |
|---|---|
| **Required** | Violation is a defect. Enforced by compiler, test, or review gate. |
| **Recommended** | Adopt unless a project reason says otherwise. Enforced by review, not by tool. |
| **Convention** | Established project practice. Preserve unless a justified change is proposed. |
| **Aspirational** | New work follows it; existing code is grandfathered until Phase A5. |

## 2. Official sources consulted

| # | Source | What it governs here |
|---|---|---|
| S1 | ISO C++ — `isocpp.org/std/the-standard`, C++20 as the project's selected language level | Language level and standard-library usage |
| S2 | C++ Core Guidelines, `isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines` | Ownership, RAII, interfaces, error handling, function design |
| S3 | OCCT official coding rules, `Open-Cascade-SAS/OCCT` `dox/contribution/coding_rules.md` | Geometry-kernel interaction, shape ownership, float comparison, iteration order, warnings |
| S4 | OCCT repository `.clang-format` (same repo, root) | Proof that a kernel-style config exists and why it must not be applied to OpenDesigner |
| S5 | Qt 6 "Qt Coding Style" and "Coding Conventions", `wiki.qt.io` | Qt naming, brace style, macro-free Qt usage |
| S6 | Modern CMake: `cmake-buildsystem.7` manual, `target_link_libraries` manual, `cliutils.gitlab.io/modern-cmake` | Target-scoped dependencies, no global commands, no file globbing |
| S7 | Clang-Tidy check catalogue, `clang.llvm.org/extra/clang-tidy/checks/list.html` | Static-analysis rule selection in A3 |
| S8 | Clang-Format style options, `clang.llvm.org/docs/ClangFormatStyleOptions.html` | Formatting gate design in A3/A5 |
| S9 | Clang sanitizer docs: `AddressSanitizer.html`, `UndefinedBehaviorSanitizer.html`, `ThreadSanitizer.html` | Memory-safety methodology in A3/A5 |
| S10 | cppcheck (`cppcheck.sourceforge.io`), Lizard (`github.com/terryyin/lizard`) | Complexity/duplication metrics in A3 |

Not cited, for the record: `modern-cmake.dev` (unreachable in this session), the Qt Quire
guidelines at `contribute.qt-project.org/quide/*` (404), and the GCC sanitizer manual pages
(404). GCC sanitizer behaviour is cited through the Clang docs plus the GCC flag names.

## 3. Naming conventions

| Kind | Convention (project) | Upstream basis | Class |
|---|---|---|---|
| Class / type | `UpperCamelCase`, OCCT `Q`-prefixed types kept verbatim | Qt style, OCCT `Package_ClassName` | Convention |
| Function / method | `lowerCamelCase` for free functions in geometry modules; Qt overrides keep their Qt names | OCCT camelCase rule; Qt lowerCamel | Convention |
| Private data member | trailing underscore (`statusMessage_`, `viewCube_`) — 203 unique instances measured in `src/*.h` | Qt style (`m_` or trailing `_`), Core Guidelines "clearly mark members" | Convention, **Required** for new members |
| Local variable | `lowerCamelCase`, no `a`/`the` prefixes | **Deviation from OCCT** (`aXxx` locals, `theXxx` params) — see section 12 | Convention |
| Constant / `enum class` enumerator | `UpperCamelCase` inside `enum class` (47 measured) | Core Guidelines: prefer `enum class` | Convention |
| Namespace | module name, `UpperCamelCase` (`BRepTopology`, `BReCert`, `MoveFaceGeometry`, `Sketch`) | OCCT `Package_*` idea, adapted | Convention |
| File name | matches the dominant class/module it declares; `PascalCase.cpp` / `PascalCase.h` | Qt style ("file name matches the class") | Convention |
| Test name | `<area>-<behaviour>` kebab-case CTest name, one per `add_test(` | Project convention | Convention, **Required** |
| Acronyms | camel-cased (`OdDocument`, not `ODDocument`) | Qt style | Recommended |

**Do not adopt OCCT naming.** OCCT requires `theXxx` parameters, `myXxx` members, `aXxx`
locals and `Package_ClassName` types. OpenDesigner uses Qt-style naming throughout, and the
code base interacts with OCCT through handles and value types, not by deriving from OCCT
classes. Renaming to OCCT style would touch every file for no behavioural gain. This is a
deliberate, recorded deviation (section 12, item C1).

## 4. File and class organization

### 4.1 Layout (measured at baseline)

| Area | Files | Notes |
|---|---|---|
| `src/` | 50 `.h`, 60 `.cpp`, 0 `.hpp`, 110 files, 24,898 lines | Flat: no subdirectories |
| `tests/` | 106 files, 27,343 lines | One executable per test area |
| `docs/` | Roadmap, architecture, kernel policy, handover documents | Authoritative for process, not for code truth |

### 4.2 Rules

- **R4.2.1** Headers use `#pragma once`. All 50 headers already comply; include guards are
  forbidden in new files.
- **R4.2.2** Include order, already the practice in `src/`: own header first, then project
  headers in `"..."`, then OCCT `<X.hxx>`, then Qt, then standard library — each group
  alphabetically sorted. This matches the OCCT rule "headers are grouped and sorted" while
  keeping OpenDesigner's group order.
- **R4.2.3** One logical module per `.h`/`.cpp` pair. A new class gets a new pair; do not
  append unrelated classes to an existing large file. `src/CadViewport.cpp` (3,437 lines) and
  `src/CadViewport.h` (943 lines) are the counter-examples and are A5 refactoring targets,
  not templates.
- **R4.2.4** Geometry-layer modules expose free functions in a module namespace plus an
  anonymous namespace for internals. This is the established pattern for
  `BRepReconstruction`, `BRepTopology`, `BRepCertification`, `BRepMeasurement`,
  `MoveFaceGeometry`, `Sketch`, `FilletGeometry`, `EdgeBlendFeatures`.
- **R4.2.5** A file is a candidate for splitting when it exceeds the length threshold in
  section 10 (function length) or section 11 (file length). Splitting is an A5 action, never
  an A2/A3 action.
- **C4.2.6** Test files mirror the area they certify (`MoveFaceTest.cpp`,
  `SourceIndependenceTest.cpp`). A new capability gets a new test file, not new cases bolted
  onto an unrelated file.

### 4.3 Class responsibility rule

A class holds either **state + invariants** (document model, viewport, command) or **pure
geometry computation** (namespace of free functions). It does not do both. A geometry module
that needs UI feedback returns a diagnostic value; it never calls a widget. This is the
mechanical form of the architecture principle in `AGENTS.md` and is the property A2 measures.

## 5. Formatting and readability

Measured at baseline: 4-space indentation (19,542 leading-space runs are multiples of 4,
371 are not), zero tab characters, attached braces everywhere including function definitions
(0 files put `{` on its own line after a function signature), maximum line length 376.

| Rule | Project position | Upstream basis | Class |
|---|---|---|---|
| Indent 4 spaces, no tabs | Convention, keep | Qt style uses 4; OCCT mandates 2 — deviation C2 | Convention |
| Attached braces, function `{` on the same line | Convention, keep | Qt style puts the brace of a *function definition* on the next line — deviation C3 | Convention |
| Braces around every compound statement | **Required** | OCCT mandatory rule; prevents `if`-body accidents | Required |
| Line length | **Recommended ceiling 120**, existing 7,334 lines over 80 and 2,146 over 120 are grandfathered | OCCT ~100, Qt ~120 | Recommended |
| One statement per line; one variable per line, initialised | **Required** for new code | Qt style, Core Guidelines (initialise every variable) | Required |
| No magic numbers in geometry code | **Required** — a tolerance or angle is a named constant | OCCT mandatory rule | Required |
| No `#define` for constants or inline logic | **Required** | OCCT mandatory rule (constants and inlines) | Required |
| Early return for guard conditions | Recommended | OCCT rule | Recommended |
| No Yoda comparisons | Required | OCCT rule | Required |
| Member-init list in declaration order | Required | OCCT mandatory rule, and it is a real `-Wreorder` defect class | Required |
| Trailing newline at end of file | Required | OCCT mandatory rule | Required |

**Formatting is not applied automatically to existing sources.** A `clang-format` configuration
is *proposed* in A1 and *measured* in A3 as a diff-only baseline. Reformatting happens only in
A5, one file at a time, with the test suite as the control. See section 13 for the exact
conflict that makes OCCT's own `.clang-format` unusable here.

## 6. Ownership, RAII and memory management

### 6.1 Measured baseline

| Pattern | Count in `src/` | Assessment |
|---|---|---|
| `new` | 245 | Dominated by Qt widgets with a parent (`QLabel` 29, `QComboBox` 20, `QPushButton` 19, `QVBoxLayout` 10) and OCCT ref-counted handles (`new Geom_*` 9, `new AIS_Shape` 12, `new Prs_*` 8) |
| `delete` | 6 | Consistent with parent-ownership and handle semantics |
| `std::unique_ptr` | 6, `make_unique` 1 | Under-used |
| `std::shared_ptr` / `make_shared` | 20 / 31 | Used for document-model sharing |
| `TopoDS_Shape` by value | 121 | Correct: handles are shallow-copy ref-counted |
| `Handle(T` | 37 | Correct OCCT idiom |

### 6.2 Rules

- **R6.1** Every resource acquired in a function is released on all paths. For C++ resources
  that means RAII; for Qt it means parent ownership; for OCCT it means a handle or a value
  handle. Core Guidelines R.1/R.12 and OCCT "match new and delete" both require this.
- **R6.2** A raw pointer or reference parameter is non-owning (Core Guidelines R.3/R.4, OCCT
  "cross-referenced handles → raw pointer on the subordinate side"). The owner is stated in a
  comment when the relationship is not obvious from the Qt parent.
- **R6.3** Qt widgets are created with their parent in the constructor and are never deleted
  manually. `delete` on a widget is a defect unless the widget is provably parentless.
- **R6.4** OCCT shapes are held by value (`TopoDS_Shape`) or by `Handle(...)`. Never take
  the address of a handle to extend its lifetime, and never store a `TopoDS_Iterator`-derived
  reference past the shape's lifetime.
- **R6.5** Non-Qt, non-OCCT heap allocation goes to `std::make_unique` / `std::make_shared`
  immediately (Core Guidelines R.11/R.12). A bare `new` outside those three families is a
  finding for A3.
- **R6.6** A class that owns dynamic memory declares destructor, copy and move (OCCT mandatory
  rule; Core Guidelines C.31). Prefer making the class non-owning instead.
- **R6.7** Never throw from a destructor (Core Guidelines E.16, OCCT rule).
- **R6.8** `OSD::SetSignal()` is called once at application start so OCCT floating-point
  exceptions become C++ exceptions (OCCT rule). Verified as an A3 checklist item.

## 7. Const correctness and value semantics

- **R7.1** Anything that does not modify an object is `const`: parameters by `const T&`,
  member functions `const`, locals `const` where the value is not reassigned. OCCT mandates
  `const` everywhere; Core Guidelines P.10 prefers immutable data.
- **R7.2** Geometry functions are pure where possible: same input shape and parameters
  produce the same output, no document mutation (Core Guidelines F.8). This is the same
  property the certification gates assert at a higher level.
- **R7.3** Cheaply-copied types (`double`, `int`, small enums, `TopoDS_Shape` handle copies)
  pass by value; everything else by `const T&` (Core Guidelines F.16).
- **R7.4** Output is returned, not written through out-parameters (Core Guidelines F.20/F.21).
  Multiple outputs return a small `struct`.
- **R7.5** `std::optional` is the established "no result" type (117 uses measured). A
  geometry query that can legitimately have no answer returns `std::optional<T>`; it does
  not return a sentinel.
- **R7.6** `override` is required on every redefined virtual (27 measured, all correct);
  `virtual` is not repeated on overrides.
- **Aspirational** `[[nodiscard]]` on query functions (0 uses measured), `noexcept` where
  the function cannot throw (0 uses measured), `std::string_view` for read-only text
  (0 uses measured). These are adoption items for A5, not defects today.

## 8. Error handling and diagnostics

OpenDesigner uses **two deliberate, separated strategies**:

1. **Refusal path (exceptions).** Unsupported or unsafe operations throw. Measured: 163
   `throw`, 190 `Standard_Failure` interactions, 83 `std::runtime_error`, 16 `catch`.
   OCCT mandates a single strategy per interface and "throw by value, catch by reference"
   (Core Guidelines E.15); the project's rule is that a refusal throws **before** any
   model mutation and leaves the document untouched.
2. **Diagnostic path (return values).** A command reports to the user through the
   `statusMessage` channel (179 occurrences) and through typed result values, not by
   printing. Geometry modules return a result/diagnostic struct; they never touch a widget.

Rules:

- **R8.1** A failure is specific and atomic: the message names the operation and the reason,
  and no partial geometry is committed. This restates the `AGENTS.md` architecture principle
  as a coding rule.
- **R8.2** Never swallow an exception. An empty `catch` is a defect. A `catch` that converts
  an OCCT failure into a user-facing refusal must preserve the reason.
- **R8.3** Never throw for control flow inside a geometry loop (Core Guidelines E.3).
- **R8.4** Preconditions that indicate a programming error are asserted, not repaired
  (Core Guidelines I.6). Postconditions on topology and volume are the existing certification
  gates — they are never weakened.
- **R8.5** No `printf`/`std::cout` in library code; user-visible text goes through the
  diagnostic channel and is translatable where the UI already translates it.
- **R8.6** Compiler warnings are minimised (OCCT mandatory). **Measured gap: `CMakeLists.txt`
  contains zero `target_compile_options` calls — there is no `-Wall -Wextra` baseline.**
  Recorded as finding **A1-W1**; adding warnings is an A3/A5 action because it can surface
  real defects that must be fixed under tests, not papered over.

## 9. Qt: signals, slots and object lifetime

- **R9.1** Signals are connected with the Qt 6 function-pointer / lambda overload. Measured:
  215 `connect(` calls, **zero** `private slots:` / `public slots:` sections — the legacy
  `Q_SLOTS` macro style is forbidden in new code.
- **R9.2** Only two classes use `Q_OBJECT` (`CadViewport.h`, `MainWindow.h`). A class gets
  `Q_OBJECT` only if it signals or is a `QObject`. Plain helper classes stay plain C++.
- **R9.3** A lambda connected to a signal captures the receiver explicitly and passes
  `this` as the connect context (`emit`-safe lifetime), so the connection is removed when
  the owner dies. Unbounded captures of `this` without a context object are a finding.
- **R9.4** Widgets are parented (section 6.3). `QScopedPointer` is not used today (0 uses)
  and is not mandated; parent ownership is the project's mechanism.
- **R9.5** UI state changes are applied to the model only through the command layer, never
  from inside a paint or interaction callback.
- **R9.6** Qt naming is kept for overrides (`paint`, `onResize`, …) and Qt macros are used
  as-is (`QStringLiteral` is the established literal form).

## 10. OCCT shape ownership and geometry handling

These come straight from the OCCT coding rules and are **Required** because they are the
defect classes that corrupt geometry:

- **R10.1** Never compare floating-point values with `==`. Use a tolerance and the OCCT
  constants `Precision::Confusion()` / `Precision::Angular()` (OCCT mandatory).
- **R10.2** Tolerances are named constants and never exceed the project ceilings: 1e-6
  reconstruction/topology, 1e-7 sketch geometry, 1e-8 coverage, 1e-12 adaptive integration
  precision. Relaxing a tolerance to make a test pass is forbidden by `AGENTS.md`.
- **R10.3** Iteration over `TopTools_MapOfShape` / `TopTools_HSequenceOfShape` is order-
  dependent (the hash depends on the `TopoDS_TShape` address, per OCCT). Any algorithm whose
  result depends on traversal order must sort deterministically first. This is the same
  hazard the source-independence matrix (PR #84, P3B.2.4) exists to catch.
- **R10.4** No uncontrolled shape healing. `BRepFill`/`ShapeFill`/sewing are used only where
  the shared reconstruction layer certifies the result.
- **R10.5** Shapes are treated as immutable values; an edit builds a candidate on an isolated
  copy and commits only after certification (`AGENTS.md`, and the reason `TopoDS_Shape` is
  copied by value 121 times).
- **R10.6** Kernel safety controls that still apply to 7.9.3 stay in place:
  `SetSafeInputMode(true)`, the pinned-edge policy in the unifier, the certification gates.
  No `OCC_VERSION_HEX` gate for kernels below 7.9.3 may be reintroduced.
- **R10.7** Prefer native C++ types over legacy `Standard_*` aliases in new code (OCCT rule),
  except where an OCCT API requires them.
- **R10.8** `sizeof()` over manual size arithmetic (OCCT mandatory).

## 11. Complexity and length thresholds (the numbers A3 measures against)

| Metric | Threshold | Rationale |
|---|---|---|
| Function length | ≤ 80 lines hard, ≤ 50 preferred | Core Guidelines F.3 "keep functions short and simple" |
| Cyclomatic complexity | ≤ 15 per function | Lizard `CCN` baseline; A3 records the actual distribution before setting the gate |
| Function parameters | ≤ 5 | Core Guidelines F.15 / Qt style |
| File length | ≤ 1,000 lines for `src/` | Measured outliers: `CadViewport.cpp` 3,437, `CylindricalMoveGeometry.cpp` 1,727, `BRepReconstruction.cpp` 1,189, `MainWindow.cpp` 747 |
| Class public surface | ≤ 25 public members | A2 responsibility metric |
| Test file length | ≤ 1,500 lines, split by behaviour | `MoveFaceTest.cpp` 3,340 and `SourceIndependenceTest.cpp` 1,734 are the outliers |

Thresholds are **proposed in A1 and confirmed against measurement in A3**. They are not
retro-applied as failures in A1.

**A3 measured against these thresholds** (`docs/CODE_QUALITY_BASELINE.md` §4.1–§4.2,
954 production functions): length median 9 / p90 53 / p99 160 / max 542; cyclomatic
complexity median 3 / p90 15 / p99 47 / max 73; nesting depth median 2 / p90 7 / p99 12
/ max 14; parameters median 1 / p90 4 / p99 7 / max 10. Breaches: 47 functions > 80
lines, 87 with complexity > 15, 105 with depth > 6, 27 with > 5 parameters, 3 files
> 1,000 lines, 13 files > 500 lines. Test files: 3,340-line `MoveFaceTest.cpp` and
1,734-line `SourceIndependenceTest.cpp` remain the outliers, with longest test functions
343 and 210 lines respectively.

Reading of these numbers for A4: the thresholds are **not** violated by the codebase as a
whole — the median function already satisfies all four — so they are useful as a gate on
*new* code and as a target list for the 47–105-function tail, not as evidence of a
project-wide problem.

## 12. Conflicts between upstream recommendations and project convention

Each conflict is recorded with the decision taken. No conflict is resolved by changing
existing code in A1.

| ID | Upstream recommendation | Project convention | Decision |
|---|---|---|---|
| C1 | OCCT: `theXxx` params, `myXxx` members, `aXxx` locals, `Package_ClassName` types | Qt-style naming, trailing-underscore members | **Keep project naming.** OpenDesigner is not an OCCT package and does not derive from OCCT classes. Renaming is out of scope for all phases. |
| C2 | OCCT `.clang-format`: `IndentWidth: 2`, `BasedOnStyle: Microsoft` | 4-space indent | **Keep 4 spaces.** A project `.clang-format` is proposed in A1 with `IndentWidth: 4`; OCCT's config is never applied to OpenDesigner sources. |
| C3 | Qt style: brace of a function definition on the next line; OCCT: braces on dedicated lines | Attached braces on everything (0 counter-examples measured) | **Keep attached braces.** Consistency inside the code base beats either upstream; the proposed `.clang-format` sets `BreakBeforeBraces: Attach`. |
| C4 | OCCT file extensions `.cxx` / `.hxx` / `.lxx` | `.cpp` / `.h` | **Keep `.cpp`/`.h`.** They match CMake, Qt and editor tooling; renaming would break the build for no gain. |
| C5 | OCCT: 2-space indent, ~100-column limit | 4-space, 376-column maximum measured | **Adopt 120 as the ceiling going forward**, grandfather existing lines, and let A5 reflow only files it already touches. |
| C6 | Core Guidelines: prefer `std::expected` (C++23) for refusal values | C++20, exceptions + `std::optional` | **Keep exceptions + `std::optional`.** The project selects C++20; introducing C++23 library features is a version-policy change, not a style change. |
| C7 | Core Guidelines: avoid `using namespace` at namespace scope (S-section) | `using namespace <Module>;` inside `.cpp` bodies to reach module free functions | **Keep, scoped to the `.cpp` file body**, never in a header. Recorded as an A3 review item: any header-level `using namespace` is a defect. |
| C8 | Qt style: `m_` member prefix | trailing underscore | **Keep trailing underscore** (203 instances). |
| C9 | Modern CMake: prefer `target_*` properties everywhere | `OPENDESIGNER_LIBRARIES` variable enumerating OCCT toolkits | **Keep the variable** as the single OCCT toolkit list, but require every consumer to link it with explicit `PRIVATE`/`PUBLIC` scope (already the practice: 49 PRIVATE, 11 PUBLIC). |
| C10 | OCCT documentation: Doxygen `//! @param @return` on classes and methods is mandatory | No Doxygen in the toolchain (`doxygen` not installed), comments are prose | **Adopt as aspirational now, gate in A3.** Do not install Doxygen without maintainer approval. |

## 13. Proposed `.clang-format` (A1 proposal, not applied)

The configuration below is the project's own style expressed in Clang-Format terms. It was
committed as a **proposal inside this document only** in A1; package B1 now commits it in
Clang-Format syntax at `tools/quality/config/clang-format.yaml`, where `quality.py format`
measures deviations against it. It is still deliberately **not** installed as a repository-root
`.clang-format`, because that would make every editor reformat files B1 is not allowed to
touch, and no source file is reformatted by B1.

```yaml
BasedOnStyle: Google
IndentWidth: 4
ColumnLimit: 120
BreakBeforeBraces: Attach
PointerAlignment: Left
AllowReferenceAlignment: Left
DerivePointerAlignment: false
SortIncludes: true
IncludeCategories:            # own header, project, OCCT, Qt, system
  - Regex: '^"[A-Za-z0-9]+\.h"$'      Priority: 1
  - Regex: '^"[A-Za-z0-9/]+\.h"$'     Priority: 2
  - Regex: '^<[A-Za-z0-9]+\.hxx>$'    Priority: 3
  - Regex: '^<Q.*>$'                Priority: 4
  - Regex: '^<.*>$'                 Priority: 5
TabWidth: 4
UseTab: Never
IndentCaseLabels: true
NamespaceIndentation: None
AllowBreakBeforeBinaryOperators: NonAssignment
```

Verification command proposed for A3 (read-only, diff-only):

```sh
clang-format --dry-run $(git ls-files 'src/*.h' 'src/*.cpp')   # counts, never writes
```

**A3 correction (A3-F003):** the `-W` flag originally written into this command is
**rejected** by clang-format 23.1.6 (`Unknown command line argument '-W'`); `--dry-run`
alone already prints the per-file diff that the count is taken from.

**A3 measured result:** 68,409 drift lines over 143 of the 198 corpus files under this
configuration, and 69,895 under a more permissive variant that allows short bodies and
skips include sorting. The repository has never been clang-format-clean, so adopting
this configuration is a single isolated whole-tree commit that A4 must decide on and
A5 must execute separately from any refactoring. See `docs/CODE_QUALITY_BASELINE.md`
§8.

## 14. AI-generated code quality requirements

Every AI-authored change in this repository must:

1. **A14.1** Add no new file outside the requested scope; no drive-by formatting, no drive-by
   renames, no unused imports removed "while passing".
2. **A14.2** Preserve established conventions in the file it edits (indent, brace style,
   naming, diagnostic channel) even when the file itself violates the aspirational rules.
3. **A14.3** Never weaken a test, a tolerance, an assertion or a certification gate. A failing
   test is a signal about the code, not about the test.
4. **A14.4** Ship with a test that fails without the change, registered through `add_test(`
   with a kebab-case name, and with the test actually executed in the same session.
5. **A14.5** State the reproduction commands in the handover so a fresh session can re-run them
   (the rule already in `AGENTS.md`).
6. **A14.6** Prefer reuse of `FilletGeometry`, `EdgeBlendFeatures`, `NativeDocument` and the
   shared B-Rep layer over a new parallel engine or persistence format.
7. **A14.7** Keep the diff reviewable: one logical change per commit, ≤ ~400 lines of source
   per commit, documentation and code in separate commits.
8. **A14.8** Never claim a test passed that was not run in the current session.

## 15. What A1 does *not* decide

- No `.clang-format`, `.clang-tidy` or `CMakeLists.txt` change is committed in A1.
- No threshold in section 11 is asserted as a failure until A3 measures the distribution.
- No new tool is installed. Missing tools are reported with the exact install path a maintainer
  would take, pending approval.
- The OCCT licence wording question raised while reading the upstream sources
  (`LICENSE_LGPL_21.txt` + `OCCT_LGPL_EXCEPTION.txt` upstream versus "Open CASCADE Public
  License" in `docs/OCCT_KERNEL_POLICY.md`) is recorded as an A4 documentation finding for
  maintainer review. The kernel policy itself is not changed.


## 16. What package B1 now enforces (measured, not aspirational)

The proposals in sections 11-13 became reproducible infrastructure in package B1: the engine
lives in `tools/quality/`, the committed baseline in `docs/quality-baseline/`. The standard
itself did not change; what changed is that compliance is measured instead of asserted, and
that only *new* findings gate a change.

| Standard | B1 mechanism | Gate behaviour |
|---|---|---|
| Section 11 thresholds (80 lines, CCN 15, depth 6, 5 parameters, 1,000-line files) | `quality.py measure` and `quality.py module` report per-function breaches | informational: a newly introduced breach is reported, an existing one is not re-reported |
| Section 12 convention conflicts | `tools/quality/config/clang-tidy.yaml` tier D disables the contradicting checks | disabled with a written justification in `docs/quality-baseline/README.md` |
| Section 13 clang-format | `tools/quality/config/clang-format.yaml` plus `quality.py format` | advisory: deviations are reported for changed code, never auto-applied |
| Sections 6-9 correctness rules (ownership, lifetime, uninitialized values, narrowing) | clang-tidy tier M, and `-Wall -Wextra -Wpedantic` through `quality.py warnings` | mandatory on changed code: a new correctness-class finding fails the gate |
| Architecture (kernel independence, acyclic includes, tolerance and certification paths) | `quality.py check` | mandatory: a new include cycle, a new kernel-to-UI edge or a changed protected path fails the gate |

**Exception and approval policy.**

- A finding enters the baseline only by regenerating it with the commands recorded in
  `docs/quality-baseline/README.md`, on the branch that produced it, with the reason stated in
  the commit message. Baseline JSONs are never hand-edited.
- A tier M finding on changed code is fixed in the change that introduced it. It is baselined
  away only when it is demonstrably a false positive, and then the justification is written
  into `docs/quality-baseline/README.md` so the next session can audit the decision.
- A repository-wide formatting commit, a geometric tolerance change, a certification-gate
  change or an OCCT kernel-policy change requires explicit maintainer approval. The protected
  path check makes such a change visible rather than silent; it does not prove correctness.
- Historical findings stay in the baseline. Unchanged code is never blocked by them, and
  moved source lines do not create new findings because identities are content-hashed.
