# Open CASCADE kernel policy

Status: **accepted** (maintainer decision, 2026-12-03). This document is the
architectural decision record for the geometry kernel. The repository has no
`docs/adr/` convention, so this file is the canonical record and is referenced
from `CMakeLists.txt`, `AGENTS.md`, `CLAUDE.md`, `README.md` and
`docs/ROADMAP.md`.

## Decision

| Policy | Value |
|---|---|
| Minimum supported Open CASCADE Technology | **7.9.3** |
| Pinned reference kernel (what CI and the regression matrix are certified on) | **7.9.3** |
| Kernels below 7.9.3 | **Unsupported.** CMake refuses them with an actionable error. |
| Kernels above 7.9.3 | Accepted by CMake, reported as *not officially supported* until the regression matrix has been run against them. |
| OCCT 8.x | Out of scope today; tracked as a controlled evaluation on the roadmap. |
| Development language standard | C++20 (`CMAKE_CXX_STANDARD 20` in `CMakeLists.txt`). OCCT's own `BUILD_CPP_STANDARD` is C++17; that is the kernel's requirement, not OpenDesigner's. |
| Application framework | Qt 6 (CI reference: Ubuntu 24.04's Qt 6.4.2; Fedora development hosts may be newer). |

## Why 7.9.3

OpenDesigner's direct-modeling layer is built on shared B-Rep reconstruction
(`BRepReconstruction`, `BRepTopology`, `BRepCertification`, `BRepMeasurement`)
and depends on kernel behaviour that only the modern OCCT series provides
reliably:

- **Same-domain unification of stacked cylindrical carriers.** The canonical
  carrier reconstruction and the stacked-seam release that turn a five-face
  Revolve tube into a four-face tube, and an obround-with-two-holes wall from
  eight cylindrical faces into four, run through `ShapeUpgrade_UnifySameDomain`.
  On OCCT 7.6.3 releasing those seams made `IntUnifyFaces` loop (observed hang
  in `cylindrical-boundary-follow-up-geometry`), and the same kernel produced a
  different, split-retaining topology census for the same geometry.
- **Source-independent topology.** The project requirement is that equivalent
  B-Rep geometry behaves identically whatever created it (primitive, Extrude,
  Revolve, Boolean, imported STEP). OCCT 7.6.3 kept construction-history seams
  that the certified 7.9.3 kernel unifies, so the same solid had different
  editability depending on the kernel. Supporting both would mean asserting two
  contradictory topology expectations in the same regression matrix.
- **Maintenance cost.** Every kernel below the reference version required a
  `OCC_VERSION_HEX` gate in production code *and* a matching branch in the
  tests, plus a permanently red-or-bifurcated CI leg. The gates were the only
  reason they existed; they added no geometric safety.

## What this means in practice

- `CMakeLists.txt` derives the kernel version from the OCCT package metadata
  and cross-checks it against `OCC_VERSION_COMPLETE` in
  `Standard_Version.hxx`. A package with no version, or headers that disagree
  with the package metadata, is refused: mixing installations would let the
  build certify against a kernel other than the one it links.
- A kernel older than 7.9.3 is a `FATAL_ERROR` naming the detected version and
  how to supply a supported one (`-DOpenCASCADE_DIR=…`,
  `-DCMAKE_PREFIX_PATH=…`, or `ci/local-ci.sh`).
- A kernel newer than 7.9.3 configures with a `WARNING`: above the minimum,
  but not officially supported until validated.
- Production code no longer branches on `OCC_VERSION_HEX`. The gates
  `stackedCylinderMergeSupported` and `canonicalCarrierMergeSupported`
  (both `>= 0x070900`) were removed together with the split-retaining test
  expectations, because their only purpose was to describe OCCT 7.6.3 behaviour.
- Kernel safety controls that protect against behaviour still present in 7.9.3
  are **kept**: `ShapeUpgrade_UnifySameDomain::SetSafeInputMode(true)`, the
  pinned-edge policy that keeps cylindrical trims from being merged, the
  `stackedCylinderSeams` scoping, and every certification gate (valid single
  solid, closed shells, manifold topology, material occupancy, 1e-6 deviation,
  1e-8 area, volume equivalence, strict face-correspondence checks, atomic
  refusal).
- The previous OCCT 7.6.3 CI failures (`source-independence-revolutions`,
  `move-face-stacked-cylinder-unification`) are **not repaired**; they are
  outside the supported kernel scope. They must not be reported as fixed.

## Validation status of the reference kernel (2026-12-04)

OCCT **7.9.3** is the settled minimum and reference kernel, and the evidence for
that status is now complete in the environments this repository can exercise:

| Environment | Kernel | Result |
|---|---|---|
| Native Fedora development host (g++ 16.2.1, CMake 4.3.0, Qt 6.11.2) | 7.9.3 from `/usr/lib64/cmake/opencascade` | Full local suite **188/188 PASS** |
| Reference container `ci/local-ci.sh` (Ubuntu 24.04, g++ 13.3.0, CMake 3.28.3, Qt 6.4.2) | 7.9.3 at `/opt/occt-7.9.3`, `system occt packages: 0` | **186/186 PASS** |
| GitHub Actions run `47224542217` (workflow `Build`, job `linux`) | 7.9.3 built from the pinned sha256-verified archive | **186/186 PASS**, `100% tests passed, 0 tests failed out of 186` |
| Fedora KDE/Wayland physical acceptance, PR #88 head `e71a543` | 7.9.3 | **19 PASS, 0 FAIL, 0 SKIP** (maintainer-reported manual round) |

The policy is therefore **accepted and validated on the reference kernel**, including
a physical desktop round at 100% and 200% scaling. Windows, macOS, mixed-DPI
multi-monitor, SpaceNavigator and the opt-in framebuffer leg remain outside this
validation and stay open. Kernels below 7.9.3 remain unsupported and their former
CI failures stay **out of scope, not repaired**; kernels above 7.9.3 remain
unvalidated until the procedure below has been followed.

## Procedure for validating a newer kernel

1. Build the reference container against the candidate version
   (`ci/occt-dependency.sh` with the candidate version, tag, commit and sha256).
2. Run the complete registered CTest suite in that container and natively.
3. Record the before/after topology counts the geometry tests print
   (Revolve tube, obround with two holes, stacked carriers).
4. Only if every mandatory test passes, raise
   `OPENDESIGNER_OCCT_MINIMUM_VERSION`/`OPENDESIGNER_OCCT_REFERENCE_VERSION`
   in `CMakeLists.txt` and update this document, `AGENTS.md`, `CLAUDE.md`,
   `README.md` and `docs/ROADMAP.md` in the same commit.
5. A candidate that changes certified topology is refused for support, not
   worked around with a version gate.

## Cross-platform dependency policy

The installed system OCCT of a user must not decide whether a packaged
OpenDesigner runs:

- **Linux** — native builds against a supported kernel where available;
  self-contained AppImage distribution where appropriate, bundling the OCCT
  runtime libraries.
- **Windows** — ship the compatible OCCT runtime DLLs with the application.
- **macOS** — include the compatible OCCT runtime libraries in the application
  bundle.
- **iPadOS / Android** — a native OCCT integration is a future investigation,
  not currently supported.
- Redistribution must comply with the licence of the pinned kernel. The OCCT 7.9.3 source
  archive carries `LICENSE_LGPL_21.txt`, and its own `dox/license.md` states that Open CASCADE
  Technology is available under the GNU Lesser General Public License (LGPL) version 2.1 with an
  additional exception; the older "Open CASCADE Public License" wording is not the licence of
  this kernel. Carry the applicable notices and see
  <https://www.opencascade.com/content/licensing/> for the terms to reproduce.

No installer, AppImage or mobile build is produced by this policy change; it
defines the dependency contract those deliverables must satisfy.

## Future work

- **OCCT 8.x** — controlled evaluation on the roadmap, following the validation
  procedure above. Not started.
- **Code Quality & Architecture Audit** — the next development phase
  (CODING_STANDARDS.md, architecture and dependency review, function/file
  complexity, duplication assessment, clang-format and clang-tidy integration,
  automated quality gates). Kernel policy is settled so that audit can assume
  one kernel.
