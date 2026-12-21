# LLVM 18.1.3 null-TypeLoc backport

Identity: `opendesigner-clang-tidy-18.1.3-nullguard1`, Ubuntu 24.04 amd64.
The binary SHA-256 is locked in `lock.json`; both local and GitHub builds must
produce that exact binary or fail. `clang-tidy --version` prints the base Ubuntu
LLVM version, our identity and the upstream fix commit. `provenance.json` beside
`bin/` records the binary, source, patch, compiler and link-library hashes.
The ordinary quality engine's version comparison is unchanged; the full version
banner and provenance distinguish this backport from stock 18.1.3.

## Provenance and scope

- Base: LLVM tag `llvmorg-18.1.3`, tag object
  `ae96967dcb2001160069230bbb94d549384b28c1`, commit
  `c13b7485b87909fcf739f62cfa382b55407433c0`.
- Fix: [LLVM commit ba3447601c435bb2b24ad9e3c8d146c578f00568](https://github.com/llvm/llvm-project/commit/ba3447601c435bb2b24ad9e3c8d146c578f00568),
  PR92019, fixing [issue91872](https://github.com/llvm/llvm-project/issues/91872).
  GitHub API commit/tag metadata and the exact code hunk were verified for Q3.4d.1.
- `null-typeloc.patch` copies **only** the two-line null guard in
  `matchEnableIfSpecializationImplTypename`, after
  `TheType = Dep.getQualifierLoc().getTypeLoc()`.
- The upstream `unless(isExpansionInSystemHeader())` matcher exclusion and its
  documentation changes are deliberately omitted. The validator has a positive
  system-header control that would fail if this exclusion were introduced.
- The source/header/patch and generated source checksums are in `lock.json`.
  The builder checks that the unified source delta equals the committed patch
  byte-for-byte before compiling. LLVM sources are Apache-2.0 WITH LLVM-exception;
  the reduced PR91872 fixture is derived from the upstream regression pattern.

Ubuntu ships the complete static checker libraries in `libclang-18-dev`.
We compile only the corrected checker object and a small entry point that adds
version metadata; the entry point delegates analysis to Ubuntu's clangTidyMain.
We replace exactly one member in a private copy of libclangTidyModernizeModule.a,
verify every other member is byte-identical, and relink all checker modules with
the distribution core/helper libraries and shared Clang/LLVM libraries. No
system package, compiler executable or original archive is overwritten.
Both complete and project-enabled check inventories must equal stock. `.clang-tidy`,
its 243 enabled checks, filters, compile commands and gate policies stay unchanged.

## Reproduce

Use the reference image's installed GCC 13 toolchain. Both Clang 18 compilations and the link use
`--gcc-install-dir=/usr/lib/gcc/x86_64-linux-gnu/13`. With GCC 14 also
installed, Clang's automatic selection changed the binary digest in the
reference image. Selecting GCC 13 restored the original locked SHA-256.
This option applies only to building the analyzer. The project compile
database and the compiler used to analyze each translation unit are unchanged.

On Ubuntu24.04 amd64, using the repository at its intended task commit:

```bash
sudo apt-get update
sudo bash ci/clang-tidy-backport/install-deps.sh
python3 ci/clang-tidy-backport/build.py \
  --prefix /opt/opendesigner-clang-tidy-18.1.3-nullguard1 \
  --build-dir /tmp/clang-tidy-backport-build
export PATH=/opt/opendesigner-clang-tidy-18.1.3-nullguard1/bin:$PATH
clang-tidy --version
sha256sum "$(command -v clang-tidy)"
```

Prepare/chown the prefix for the invoking user first when it is below /opt.
No sudo is needed for compilation. Builds are serial, within the -j4 limit.
The installer pins all seven LLVM/Clang binary/development packages to
`1:18.1.3-1ubuntu1`. CMake and application compiler settings do not change.
The 17.5KB upstream checker source is downloaded from its exact release commit;
`--source-cache <directory>` accepts an offline UseConstraintsCheck.cpp only after
the same SHA verification. A valid existing prefix is verified before reuse;
a mismatching cache is refused, not executed or silently rebuilt. Use a distinct
prefix for a deliberately changed recipe. Existing build directories are preserved.

`ci/Containerfile` calls this installer and builder and places the prefix first on
PATH. `ci/local-ci.sh image` stages the recipe with the image context. The GitHub
Quality workflow uses the identical installer, lock and builder, verifies a cached
installation on every use, and places the same prefix on GITHUB_PATH. There is
no restore-key fallback to another analyzer. The pinned output hash prevents a
locally different compiler/link input from silently yielding a different analyzer.
The recipe intentionally fails if pinned packages disappear or a rebuild differs;
a new binary requires separate provenance review/validation and a new identity.

```bash
python3 ci/clang-tidy-backport/validate.py \
  --analyzer /opt/opendesigner-clang-tidy-18.1.3-nullguard1/bin/clang-tidy \
  --repo "$PWD" --compile-db build-audit/compile_commands.json \
  --out /tmp/clang-tidy-nullguard-validation
```

The GitHub workflow runs `--controls-only` immediately after analyzer installation;
this runs the six synthetic/compiler controls without requiring a compile database.
The full validator needs the configured Boost target's eleven real commands and
pinned reference dependencies. It runs real compiler and analyzer processes,
two translation units concurrently at most, with 600-second per-process bounds.
Raw stdout/stderr and exact commands/exits/times are retained. The stock minimal
fixture is expected to crash; the patched fixture must complete. Both ordinary
positive controls and the patched system-header control must still diagnose
`modernize-use-constraints`. `-system-headers` is used only to expose diagnostics
in the synthetic traversal control; project invocation/filter policies are unchanged.

This backport addresses measurement crashes only. It does not repair or excuse
BoxShadowObservation's three mandatory identities. An analyzer failure remains
exit2, new mandatory findings remain exit1, baselines remain unchanged, and
B2-F003 cannot close without complete later acceptance.

Q3.4d.1 validation restored all eleven analyses. Their unchanged strict gate now
reports 14 newly measurable mandatory identities (exit1); these are retained for
separate triage, not suppressed or treated as analyzer failures. See
[the execution report](../../docs/B3_Q3_4D1_RESULTS.md).
