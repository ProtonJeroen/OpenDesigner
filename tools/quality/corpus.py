"""Corpus definition, classification and tool inventory for the quality engine.

The corpus is the set of files the quality engine measures. It is derived from
``git ls-files`` so that it is reproducible across machines and independent of
build directories, and every file is classified explicitly (production, test or
tooling) rather than being lumped together.

Documented exclusions (see docs/quality-baseline/README.md):

* ``build*/`` and any other untracked or generated directory - not tracked by git.
* ``third_party/`` - vendored code, measured only if it is tracked.
* ``*.odc`` and any other non-source file - not source.
* ``src/main.cpp`` is measured as production code and classified as the L5
  application shell by ``boundaries.py``, following the approved A2 layer table.
"""

from __future__ import annotations

import os
import shutil
import subprocess
from dataclasses import dataclass, replace
from pathlib import Path

SOURCE_SUFFIXES = (".cpp", ".h")

PRODUCTION_DIRS = ("src/",)
TEST_DIRS = ("tests/",)
TOOLING_DIRS = ("tools/", "ci/")

# Directories that are never part of the measured corpus even when tracked.
EXCLUDED_DIR_PREFIXES = ("third_party/", "build/", "docs/")


def git_files(repo_root: str) -> list[str]:
    """Tracked files, sorted, with forward slashes. Empty output is an error."""
    if shutil.which("git") is None:
        raise RuntimeError(
            "git is required to define the measurement corpus (git ls-files). "
            "Install git, or run inside the reference container whose B1 layer "
            "installs it (ci/Containerfile)."
        )
    proc = subprocess.run(
        ["git", "-C", repo_root, "ls-files"],
        capture_output=True,
        text=True,
        check=True,
    )
    files = sorted(line for line in proc.stdout.splitlines() if line)
    if not files:
        raise RuntimeError("git ls-files returned no files; not a usable repository root")
    return files


def classify(path: str) -> str:
    """Return the corpus class for a repo-relative path."""
    if any(path.startswith(prefix) for prefix in EXCLUDED_DIR_PREFIXES):
        return "excluded"
    if any(path.startswith(prefix) for prefix in PRODUCTION_DIRS):
        return "production"
    if any(path.startswith(prefix) for prefix in TEST_DIRS):
        return "test"
    if any(path.startswith(prefix) for prefix in TOOLING_DIRS):
        return "tooling"
    return "other"


def is_source(path: str) -> bool:
    return path.endswith(SOURCE_SUFFIXES)


@dataclass(frozen=True)
class Corpus:
    repo_root: str
    production: tuple[str, ...]
    tests: tuple[str, ...]
    tooling: tuple[str, ...]
    excluded: tuple[str, ...]
    source: str = "git ls-files"

    @property
    def measured(self) -> tuple[str, ...]:
        return tuple(sorted(self.production + self.tests))

    @property
    def production_headers(self) -> tuple[str, ...]:
        return tuple(p for p in self.production if p.endswith(".h"))

    @property
    def production_units(self) -> tuple[str, ...]:
        return tuple(p for p in self.production if p.endswith(".cpp"))


CORPUS_MANIFEST_ENV = "OPENDESIGNER_QUALITY_CORPUS_MANIFEST"


def manifest_files(repo_root: str, manifest: str) -> list[str]:
    """Corpus paths read from a manifest file.

    Used when the measurement runs outside a git checkout - the reference
    container receives a staged copy of the source tree with no ``.git``, so
    ``ci/local-ci.sh`` writes the host's ``git ls-files`` output to a manifest
    and passes it in. The corpus definition therefore stays the same one git
    gives on the host. Entries that are not source files are not checked for
    presence: a staged tree may legitimately omit documentation or scripts.
    """
    path = Path(manifest)
    if not path.is_file():
        raise RuntimeError(f"corpus manifest {manifest} does not exist")
    files = sorted(line.strip().replace("\\", "/") for line in path.read_text().splitlines() if line.strip())
    if not files:
        raise RuntimeError(f"corpus manifest {manifest} lists no files")
    missing = [f for f in files if is_source(f) and not (Path(repo_root) / f).is_file()]
    if missing:
        raise RuntimeError(
            f"corpus manifest {manifest} lists {len(missing)} source files that are "
            f"not present under {repo_root}, for example {missing[:5]}"
        )
    return files


def corpus_paths(repo_root: str) -> tuple[list[str], str]:
    """The corpus file list and the name of the mechanism that produced it."""
    manifest = os.environ.get(CORPUS_MANIFEST_ENV, "").strip()
    if manifest:
        return manifest_files(repo_root, manifest), f"manifest:{manifest}"
    return git_files(repo_root), "git ls-files"


def build_corpus(repo_root: str) -> Corpus:
    production, tests, tooling, excluded = [], [], [], []
    paths, source = corpus_paths(repo_root)
    for path in paths:
        if not is_source(path):
            continue
        kind = classify(path)
        if kind == "production":
            production.append(path)
        elif kind == "test":
            tests.append(path)
        elif kind == "tooling":
            tooling.append(path)
        else:
            excluded.append(path)
    return Corpus(
        repo_root=repo_root,
        source=source,
        production=tuple(sorted(production)),
        tests=tuple(sorted(tests)),
        tooling=tuple(sorted(tooling)),
        excluded=tuple(sorted(excluded)),
    )


def select(corpus_obj: Corpus, prefix: str) -> Corpus:
    """Restrict the corpus to files under a path prefix.

    Used by the module-level report so a developer or a coding assistant can
    measure one module (for example ``src/BRep`` or ``tests/move-face``) without
    paying for the whole corpus. The classification rules stay identical: this is
    a narrower corpus, not a different one.
    """
    return replace(
        corpus_obj,
        production=tuple(p for p in corpus_obj.production if p.startswith(prefix)),
        tests=tuple(p for p in corpus_obj.tests if p.startswith(prefix)),
    )


def read_compile_db(db_path: str) -> dict[str, dict[str, object]]:
    """Load a CMake compile database keyed by absolute source path."""
    import json

    with open(db_path, "r", encoding="utf-8") as handle:
        entries = json.load(handle)
    db: dict[str, dict[str, object]] = {}
    for entry in entries:
        path = entry.get("file")
        if not path:
            continue
        directory = entry.get("directory") or ""
        if "command" in entry:
            args = _split_command(entry["command"])
        else:
            args = list(entry.get("arguments") or [])
        db[path] = {"directory": directory, "args": args}
    return db


def _split_command(command: str) -> list[str]:
    """Split a compile command the way a shell would, without shell evaluation."""
    import shlex

    return shlex.split(command)


def parse_args_for(entry: dict[str, object], source_path: str) -> list[str]:
    """Compile-database arguments usable by libclang for one translation unit.

    libclang receives the source path separately, so the compiler binary, the
    ``-o <obj>`` pair, the ``-c`` flag and the trailing source path are removed.
    """
    args = [str(a) for a in entry["args"]]
    if not args:
        return []
    # Both compile-database forms put the compiler executable first; libclang
    # receives argv[0] implicitly and rejects it as an option.
    args = args[1:]
    out: list[str] = []
    index = 0
    while index < len(args):
        arg = args[index]
        if arg == "-o":
            index += 2
            continue
        if arg == "-c":
            index += 1
            continue
        if arg == source_path or arg.endswith("/" + source_path.rsplit("/", 1)[-1]):
            index += 1
            continue
        out.append(arg)
        index += 1
    return out


def tool_versions() -> dict[str, str]:
    """Record the versions of every tool the engine depends on.

    A missing tool is recorded as ``missing`` rather than raising: the engine
    reports actionable errors at the point of use, but the baseline must still
    state what was available.
    """
    import shutil
    import subprocess
    import sys

    versions: dict[str, str] = {}
    try:
        from clang import cindex

        # The libclang Python binding carries no version attribute, but its
        # CursorKind inventory is a stable fingerprint of the LLVM release it
        # came from, and that release decides the AST shape the complexity
        # metrics are counted over. Recorded instead of an absolute path.
        kinds = len([name for name in dir(cindex.CursorKind) if name.isupper()])
        versions["libclang-python"] = f"cursor-kinds={kinds}"
    except Exception as exc:  # pragma: no cover - environment dependent
        versions["libclang-python"] = f"missing ({exc})"

    for name, flag in (
        ("clang++", "--version"),
        ("clang-tidy", "--version"),
        ("clang-format", "--version"),
        ("g++", "--version"),
        ("cmake", "--version"),
    ):
        binary = shutil.which(name)
        if not binary:
            versions[name] = "missing"
            continue
        try:
            proc = subprocess.run(
                [binary, flag], capture_output=True, text=True, timeout=30, check=False
            )
            lines = (proc.stdout or proc.stderr).splitlines()
            # clang-tidy prints a banner first ("LLVM (http://llvm.org/):"), so
            # the first line is not the version. Prefer the first line that
            # actually carries a version number.
            first = next((line.strip() for line in lines[:4]
                          if line.strip() and "." in line
                          and any(ch.isdigit() for ch in line)), "")
            versions[name] = first or "unknown"
        except Exception:
            versions[name] = "error"

    versions["python-executable"] = sys.executable
    # The interpreter that produced a measurement is the one running this process,
    # not whatever `python` happens to be on PATH: the reference container ships
    # only `python3`, which left `python: missing` in the B1 baseline.
    try:
        proc = subprocess.run([sys.executable, "--version"], capture_output=True,
                              text=True, timeout=30, check=False)
        versions["python"] = (proc.stdout or proc.stderr).splitlines()[0].strip()
    except Exception:  # pragma: no cover - environment dependent
        versions["python"] = "error"
    return versions
