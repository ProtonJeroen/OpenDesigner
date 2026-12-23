"""AST-based source metrics for the OpenDesigner quality engine.

Methodology is the libclang AST walk established in audit phase A3 (see
docs/CODE_QUALITY_AUDIT.md section 4.2 and section 9): metrics are read from the
parsed syntax tree, not from a brace scanner. The metric definitions are the
approved A1 definitions in docs/CODE_QUALITY_AUDIT.md section 4.2:

* function length      - physical lines spanned by a function definition
* cyclomatic complexity - 1 + decision points, where a decision point is
  ``if``, ``for`` (including range-for), ``while``, ``do``, ``case``,
  ``catch``, ``?:`` and the short-circuit operators ``&&`` and ``||``
* nesting depth        - maximum nesting of control-flow statements
* parameter count      - declared parameters of the definition
* class size           - member function count, data member count and physical
  line span of a class/struct definition

Lambda bodies are not separate function records: their decision points and nesting
count into the enclosing function, which is what the approved A1 text rule does.
Nesting depth is the maximum depth of *nested* control-flow statements; sequential
siblings do not accumulate depth. Audit phase A3 reported nesting depth with a
counter that accumulated across siblings, so its depth figures are higher than
B1's for the same code; the difference is documented in
docs/quality-baseline/README.md rather than hidden.
"""

from __future__ import annotations

import os
import sys
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

from corpus import parse_args_for

FUNCTION_KINDS = (
    "FUNCTION_DECL",
    "CXX_METHOD",
    "CONSTRUCTOR",
    "DESTRUCTOR",
    "FUNCTION_TEMPLATE",
)

RECORD_KINDS = ("CLASS_DECL", "STRUCT_DECL", "UNION_DECL")

DECISION_KINDS = (
    "IF_STMT",
    "FOR_STMT",
    "CXX_FOR_RANGE_STMT",
    "WHILE_STMT",
    "DO_STMT",
    "CASE_STMT",
    "CXX_CATCH_STMT",
    "CONDITIONAL_OPERATOR",
)

NESTING_KINDS = (
    "IF_STMT",
    "FOR_STMT",
    "CXX_FOR_RANGE_STMT",
    "WHILE_STMT",
    "DO_STMT",
    "SWITCH_STMT",
    "CXX_TRY_STMT",
    "CXX_CATCH_STMT",
)


@dataclass
class FunctionRecord:
    file: str
    name: str
    qualified: str
    kind: str
    start_line: int
    end_line: int
    physical_lines: int
    code_lines: int
    cyclomatic: int
    nesting: int
    params: int
    signature: str
    identity: str


@dataclass
class ClassRecord:
    file: str
    name: str
    start_line: int
    end_line: int
    physical_lines: int
    methods: int
    data_members: int
    identity: str


def _signature_hash(signature: str) -> str:
    """Stable short hash of a function signature, used in function identities."""
    import hashlib

    normalised = " ".join(signature.split())
    return hashlib.sha1(normalised.encode("utf-8")).hexdigest()[:12]


def _pretty_signature(node) -> str:
    """Canonical return-and-parameter type of a callable, as a stable string.

    The binding generation matters. The libclang Python bindings installed here
    expose the type as ``Type.spelling`` and require an argument for
    ``Type.pretty_printed``; older generations expose ``Type.name`` and a
    ``pretty_printed`` property. The A3 script read ``get_canonical().pretty_printed``
    without calling it, which stringifies to
    ``<bound method Type.pretty_printed of <... at 0x7f...>>``: the signature -
    and therefore the function identity built from it - embedded a memory address,
    so identities differed between runs and collided across worker processes
    (B1-F012). Reading an attribute that does not exist would repeat the defect
    in the opposite direction, emptying every signature, so all three spellings
    are tried in order and the first non-empty string wins.
    """
    type_object = getattr(node, "type", None)
    if type_object is None:
        return ""
    for attribute in ("spelling", "name"):
        try:
            value = getattr(type_object, attribute, None)
        except Exception:
            continue
        if isinstance(value, str) and value:
            return " ".join(value.split())
    try:
        pretty = type_object.pretty_printed
    except Exception:
        return ""
    if callable(pretty):
        try:
            pretty = pretty()
        except Exception:
            return ""
    return " ".join(str(pretty or "").split())


def _extent_lines(node) -> tuple[int, int] | None:
    """Return the (start_line, end_line) span of a node.

    Current libclang bindings expose ``extent`` as a SourceRange with ``start``
    and ``end``; older bindings expose a two-element tuple. Accept both.
    """
    extent = getattr(node, "extent", None)
    if extent is None:
        return None
    start = getattr(extent, "start", None)
    end = getattr(extent, "end", None)
    if start is None or end is None:
        try:
            start, end = extent[0], extent[1]
        except Exception:
            return None
    if start is None or end is None:
        return None
    return (int(start.line), int(end.line))


def _node_name(node) -> str:
    """Identifier of a declaration node.

    Current libclang bindings expose the identifier as ``spelling``; older
    bindings expose ``name``. Accept both.
    """
    for attribute in ("spelling", "name"):
        value = getattr(node, attribute, None)
        if isinstance(value, str) and value:
            return value
    return "(anonymous)"


def _kind_name(node) -> str:
    try:
        kind = getattr(node, "kind", None)
    except ValueError as exc:
        # The libclang Python binding shipped by Ubuntu 24.04 (python3-clang
        # 18.1.3, the reference container) raises ValueError for cursor kinds
        # its table does not know - measured on tests/ActivePartSessionTest.cpp
        # as "Unknown template argument kind 154". The node is still walkable
        # and is neither a decision point nor a control-flow statement, so it
        # is named with a stable placeholder and its children are measured.
        return f"UNKNOWN_CURSOR_KIND:{exc}"
    if kind is None:
        return ""
    return str(kind).split(".")[-1]


def _children(node) -> list:
    try:
        return list(node.get_children())
    except Exception:
        return []


def _location_file(node) -> str | None:
    location = getattr(node, "location", None)
    if location is None:
        return None
    file_object = getattr(location, "file", None)
    if file_object is None:
        return None
    # libclang exposes this as a File object in current bindings and as a path
    # string in older ones; accept both.
    name = getattr(file_object, "name", None)
    if isinstance(name, str):
        return name
    return str(file_object)


def _walk(node, skip_nested_functions: bool = False, skip_kinds: tuple[str, ...] = ()):
    """Yield the subtree of ``node``.

    ``skip_nested_functions`` stops descent into nested function definitions
    (lambdas, local functions). ``skip_kinds`` stops descent into subtrees whose
    root has one of the given kinds, without yielding that root itself.
    """
    stack = [node]
    while stack:
        current = stack.pop()
        if current is not node and _kind_name(current) in skip_kinds:
            continue
        yield current
        if skip_nested_functions and current is not node:
            if _kind_name(current) in ("FUNCTION_DECL", "CXX_METHOD"):
                continue
        stack.extend(_children(current))


def _decision_count(node) -> int:
    count = 0
    for descendant in _walk(node, skip_nested_functions=True):
        kind = _kind_name(descendant)
        if kind in DECISION_KINDS:
            count += 1
        elif kind == "BINARY_OPERATOR":
            operator = getattr(descendant, "binary_operator", None)
            if operator in ("&&", "||"):
                count += 1
    return count


def _max_nesting(node) -> int:
    best = 0

    def descend(current, depth: int) -> None:
        nonlocal best
        kind = _kind_name(current)
        if kind in NESTING_KINDS:
            depth += 1
            if depth > best:
                best = depth
        for child in _children(current):
            descend(child, depth)

    descend(node, 0)
    return best


def _param_count(node) -> int:
    params = 0
    for child in _children(node):
        if _kind_name(child) == "PARM_DECL":
            params += 1
    if params == 0:
        try:
            types = getattr(node.type, "argument_types", None)
            if types:
                params = len(types)
        except Exception:
            params = 0
    return params


def _code_lines(text_lines: list[str], start_line: int, end_line: int) -> int:
    """Count non-blank, non-comment-only lines in the physical span."""
    count = 0
    in_block_comment = False
    for line in text_lines[start_line - 1 : end_line]:
        stripped = line.strip()
        if not stripped:
            continue
        if in_block_comment:
            if "*/" in stripped:
                in_block_comment = False
            continue
        if stripped.startswith("//"):
            continue
        if stripped.startswith("/*"):
            if "*/" not in stripped:
                in_block_comment = True
            continue
        count += 1
    return count


def _qualified_name(node, parents: list[str]) -> str:
    name = _node_name(node)
    if parents:
        return "::".join(parents) + "::" + name
    return name


def measure_translation_unit(
    tu,
    repo_root: str,
    source_relative: str,
    text_cache: dict[str, list[str]],
    functions: list[FunctionRecord],
    classes: list[ClassRecord],
) -> None:
    """Collect function and class records for one corpus file.

    Records are attributed only to ``source_relative``: every corpus file is
    parsed exactly once by the driver, so a header's inline functions are
    measured when the header itself is parsed and never counted again through
    the translation units that include it. This is what keeps the counts free of
    the translation-unit multiplication that a compile-database-wide analysis
    suffers (audit finding A3-F006).
    """
    root = str(repo_root).rstrip("/") + "/"

    def visit(node, parents: list[str]) -> None:
        kind = _kind_name(node)
        file_path = _location_file(node)
        if not file_path or not file_path.startswith(root):
            # System and third-party subtrees: skip entirely.
            return
        relative = file_path[len(root) :] if file_path.startswith(root) else file_path
        if relative != source_relative:
            # Attributed to another corpus file, which is parsed on its own.
            return

        if kind in FUNCTION_KINDS:
            try:
                is_definition = node.is_definition()
            except Exception:
                is_definition = False
            if not is_definition:
                return
            span = _extent_lines(node)
            if span is None:
                return
            start_line, end_line = span
            lines = text_cache.get(relative)
            if lines is None:
                try:
                    lines = Path(file_path).read_text(encoding="utf-8", errors="replace").splitlines()
                except Exception:
                    lines = []
                text_cache[relative] = lines
            name = _node_name(node)
            qualified = _qualified_name(node, parents)
            signature = _pretty_signature(node)

            functions.append(
                FunctionRecord(
                    file=relative,
                    name=name,
                    qualified=qualified,
                    kind=kind,
                    start_line=start_line,
                    end_line=end_line,
                    physical_lines=end_line - start_line + 1,
                    code_lines=_code_lines(lines, start_line, end_line),
                    cyclomatic=1 + _decision_count(node),
                    nesting=_max_nesting(node),
                    params=_param_count(node),
                    signature=signature,
                    identity="",
                )
            )
            return

        if kind in RECORD_KINDS:
            try:
                is_definition = node.is_definition()
            except Exception:
                is_definition = False
            if not is_definition:
                return
            record_name = _node_name(node)
            span = _extent_lines(node)
            if span is not None:
                relative = file_path[len(root) :] if file_path.startswith(root) else file_path
                methods = 0
                data_members = 0
                for descendant in _walk(node, skip_kinds=RECORD_KINDS):
                    if descendant is node:
                        continue
                    descendant_kind = _kind_name(descendant)
                    if descendant_kind in ("CXX_METHOD", "CONSTRUCTOR", "DESTRUCTOR"):
                        methods += 1
                    elif descendant_kind == "FIELD_DECL":
                        data_members += 1
                classes.append(
                    ClassRecord(
                        file=relative,
                        name=record_name,
                        start_line=span[0],
                        end_line=span[1],
                        physical_lines=span[1] - span[0] + 1,
                        methods=methods,
                        data_members=data_members,
                        identity="",
                    )
                )
            child_parents = parents + [record_name]
        else:
            child_parents = parents

        for child in _children(node):
            visit(child, child_parents)

    for top in tu.cursor.get_children():
        visit(top, [])

    # Identity deliberately excludes line numbers: a function must keep its identity
    # when unrelated code above it shifts, otherwise a diff produces phantom
    # "new" and "removed" findings. Renames and extractions are mapped explicitly
    # through the baseline renames table instead.
    for record in functions:
        record.identity = f"{record.file}:{record.qualified}:{_signature_hash(record.signature)}"
    for record in classes:
        record.identity = f"{record.file}:{record.name}:{_signature_hash(record.name)}"


def parse_unit(index, path: str, args: list[str], directory: str):
    """Parse one translation unit with libclang. Raises on load failure."""
    from clang import cindex

    previous = None
    try:
        import os

        previous = os.getcwd()
        os.chdir(directory)
        return index.parse(path=path, args=args)
    finally:
        if previous:
            import os

            os.chdir(previous)


HEADER_MAIN_FILE_ARTIFACTS = frozenset({"#pragma once in main file"})


def _parse_diagnostics(tu, source_absolute: str) -> list[str]:
    """libclang diagnostics located in the file that was parsed.

    A failed include does not make :func:`parse_unit` raise: the parse returns
    a translation unit whose subtree for that file is simply empty. That is
    how B1-F006 stayed invisible - headers parsed with flags that could not
    resolve their own includes produced no records and were reported as
    unmeasured with no explanation. The diagnostics are collected so a
    measurement hole can be told apart from a file that legitimately declares
    nothing.

    Only diagnostics located in the parsed file itself are kept: a diagnostic
    inside a third-party or system header is that header's problem, not
    evidence about this file. Notes and ignored diagnostics are dropped, and
    the messages are deduplicated and sorted so the report is stable across
    runs and worker counts. The entries in :data:`HEADER_MAIN_FILE_ARTIFACTS`
    are dropped as well: they are produced by the measurement method itself
    (a header parsed as the main translation unit) rather than by the file's
    content, and they appear for every such header, so they would make the
    hole classification fire on the whole header corpus.
    """
    try:
        diagnostics = list(getattr(tu, "diagnostics", None)
                           or tu.get_all_diagnostics())
    except Exception:
        return []
    found: set[str] = set()
    for diagnostic in diagnostics:
        try:
            severity = int(diagnostic.severity)
        except Exception:
            continue
        if severity < 2:
            continue
        name = _location_file(diagnostic)
        if not name or name != source_absolute:
            continue
        try:
            message = str(diagnostic.spelling)
        except Exception:
            message = ""
        if message in HEADER_MAIN_FILE_ARTIFACTS:
            continue
        found.add(f"severity={severity}: {message or '<no message>'}")
    return sorted(found)


def _measure_one(payload: tuple):
    """Worker body: parse one corpus file and return its records and diagnostics.

    The result is a 5-tuple ``(relative, functions, classes, error,
    diagnostics)``. Diagnostics travel with the records because a parse that
    resolves nothing does not raise (B1-F006): the driver needs them to tell a
    measurement hole from a declaration-only file.
    """
    (repo_root, relative, absolute, args, directory) = payload
    from clang import cindex

    index = cindex.Index.create()
    try:
        tu = parse_unit(index, absolute, args, directory)
    except Exception as exc:
        return (relative, [], [], f"parse failed: {exc}", [])
    diagnostics = _parse_diagnostics(tu, absolute)
    functions: list[FunctionRecord] = []
    classes: list[ClassRecord] = []
    try:
        measure_translation_unit(tu, repo_root, relative, {}, functions, classes)
    except Exception as exc:
        return (relative, [], [], f"walk failed: {exc}", diagnostics)
    return (relative, functions, classes, "", diagnostics)


def _assert_safe_worker_entrypoint() -> None:
    """Refuse to start workers when the entry point cannot be re-imported safely.

    Spawn and forkserver start methods re-import the program's main module in
    the child. If that module starts a worker pool at import time, each child
    starts another pool, which starts another child: the run never terminates
    and its log grows without bound. Python reports this as
    ``RuntimeError: An attempt has been made to start a new process before the
    current process has finished its bootstrapping phase``, but only after the
    recursion has already produced output.

    Two signals identify that situation: the spawn path replaces
    ``sys.modules["__main__"]`` with a module named ``__mp_main__``, while the
    forkserver path only runs the module body with that name, so the call stack
    is also walked. Either way the engine fails fast with an actionable message
    instead of recursing. The start method itself is deliberately left alone:
    the defect is the missing ``if __name__ == "__main__":`` guard in the caller.
    """
    main_module = sys.modules.get("__main__")
    if main_module is not None and getattr(main_module, "__name__", None) == "__mp_main__":
        raise RuntimeError(
            "unsafe multiprocessing entry point: the main module "
            f"{getattr(main_module, '__file__', '<unknown>')} runs worker-spawning code at "
            "import time, so every worker would re-import it and start another pool. "
            'Move that code under `if __name__ == "__main__":` in the calling script.')
    frame = sys._getframe()
    while frame is not None:
        if frame.f_globals.get("__name__") == "__mp_main__":
            raise RuntimeError(
                "unsafe multiprocessing entry point: "
                f"{frame.f_globals.get('__file__', '<unknown>')} runs worker-spawning code at "
                "import time, so every worker would re-import it and start another pool. "
                'Move that code under `if __name__ == "__main__":` in the calling script.')
        frame = frame.f_back


def _probe_task() -> None:
    """No-op task used to prove a pool can deliver one result before dispatching
    the corpus. Module-level so spawn and forkserver can pickle it by name.
    """
    return None


def _measure_parallel(payloads: list, workers: int, measure_fn=_measure_one,
                      probe_timeout: float = 30.0, result_timeout: float = 600.0,
                      max_pools: int = 2):
    """Run the worker body across processes with bounded failure handling.

    Returns ``(results, worker_failures)``. Three bounds keep a broken pool from
    turning into an overnight hang (see B1-F011):

    * at most ``max_pools`` pools are created, and a pool is only retried for a
      timeout or operating-system failure, so a dead worker cannot be replaced
      forever;
    * each pool first has to deliver one no-op probe task within ``probe_timeout``
      seconds, which is the cheap way to discover a start-method or entry-point
      defect before the whole corpus is dispatched; real results then wait
      ``result_timeout`` seconds;
    * while a pool runs, the process' standard error is redirected to a bounded
      log file, so a child that dies repeatedly cannot grow the caller's log
      without limit; a 1 KB excerpt is reported instead.

    Anything not finished when a pool is retired is measured in the parent, so
    every corpus file is still covered exactly once and the output stays
    deterministic. Worker failures are reported, never swallowed.
    """
    import multiprocessing as mp
    import multiprocessing.pool
    import tempfile

    _assert_safe_worker_entrypoint()
    results: list = []
    worker_failures: list[str] = []
    pools = 0
    while payloads and pools < max_pools:
        pools += 1
        log_path = os.path.join(tempfile.gettempdir(),
                                f"od-quality-workers-{os.getpid()}-{pools}.log")
        console = os.dup(2)
        handle = open(log_path, "w", encoding="utf-8", errors="replace")
        pool = None
        pending = []
        error: BaseException | None = None
        try:
            os.dup2(handle.fileno(), 2)
            pool = mp.Pool(processes=min(workers, len(payloads)))
            pool.apply_async(_probe_task).get(timeout=probe_timeout)
            pending = [pool.apply_async(measure_fn, (payload,)) for payload in payloads]
            for result in pending:
                results.append(result.get(timeout=result_timeout))
            payloads = []
        except Exception as exc:
            error = exc
        finally:
            # Runs on every exit path, including KeyboardInterrupt: the workers
            # of this pool are always terminated and joined, so an interrupted
            # quality run cannot leave processes behind. The failure bookkeeping
            # is deliberately outside the finally block - Python 3.14+ warns
            # about control flow inside finally, and the retry decision belongs
            # with the loop.
            os.dup2(console, 2)
            os.close(console)
            handle.close()
            if pool is not None:
                pool.terminate()
                pool.join()
        try:
            if error is not None:
                completed = {result[0] for result in results}
                remaining = [payload for payload in payloads if payload[1] not in completed]
                excerpt = ""
                try:
                    with open(log_path, encoding="utf-8", errors="replace") as log:
                        excerpt = log.read(4096).strip()
                except OSError:
                    pass
                worker_failures.append(
                    f"{type(error).__name__}: {error} ({len(remaining)} files fall back to "
                    f"serial measurement; worker stderr: {excerpt[:1000] or 'empty'})")
                payloads = remaining
                if not isinstance(error, (multiprocessing.pool.TimeoutError, OSError, EOFError)):
                    break
        finally:
            # The bounded stderr log is removed on every path, including the
            # non-retryable failure that breaks out of the pool loop and an
            # interruption: a finished quality run must leave no per-run file
            # behind in the temporary directory.
            try:
                os.unlink(log_path)
            except OSError:
                pass
    if payloads:
        results.extend(_call_measure(measure_fn, payload) for payload in payloads)
    return results, worker_failures


def _call_measure(measure_fn, payload: tuple):
    """Serial worker body with the failure shape of :func:`_measure_one`.

    Used for the fallback pass: a file that cannot be measured is reported as a
    failure record rather than aborting the whole corpus.
    """
    try:
        return measure_fn(payload)
    except Exception as exc:
        return (payload[1], [], [], f"worker failed: {exc}", [])


def measure_corpus(corpus_obj, db: dict[str, dict[str, object]], workers: int = 4,
                   result_timeout: float = 600.0, max_pools: int = 2):
    """Measure every corpus file exactly once.

    Returns the function and class records, the list of files that could not be
    parsed, the list of worker failures, and the list of corpus files that
    produced no records at all. A file that cannot be parsed is reported, never
    silently dropped, and a worker that fails degrades to serial measurement
    rather than aborting or looping.

    Three keys carry the B1-F006 header-coverage evidence: ``header_contexts``
    names the translation unit whose flags parsed each header,
    ``declaration_only_files`` lists headers that were parsed through such a
    context and legitimately contain no function or class definition, and
    ``parse_diagnostics`` details the libclang diagnostics behind every
    remaining zero-record file. ``unmeasured_files`` keeps its meaning: every
    file that produced no records without a proven declaration-only status.
    """
    repo_root = corpus_obj.repo_root
    root = str(repo_root).rstrip("/") + "/"
    # Headers have no compile-database entry, so the reference flags come from the
    # first corpus file that does. A module-level selection may contain no
    # production file at all, hence the search instead of production[0].
    reference = next((path for path in corpus_obj.measured
                      if db.get(os.path.join(repo_root, path))), None)
    if reference is None:
        reference = corpus_obj.production[0] if corpus_obj.production else None
    if reference is None:
        raise RuntimeError(
            "no compile-database entry for any selected file: pass --compile-db for this build "
            "tree or select a module that is compiled")
    fallback_args, fallback_dir = reference_args_for_header(db, root + reference)

    # B1-F006: a header is parsed with the flags of a translation unit that
    # actually includes it, not with the flags of an arbitrary production unit.
    # The context is resolved once per header and reported, so a reviewer can
    # see which unit supplied the include directories for each header metric.
    includes = header_inclusion_map(corpus_obj)
    contexts = header_reference_contexts(corpus_obj, db, includes)
    context_args: dict[str, tuple[list[str], str]] = {}

    payloads = []
    for relative in corpus_obj.measured:
        absolute = os.path.join(repo_root, relative)
        entry = db.get(absolute)
        if entry is not None:
            args = parse_args_for(entry, absolute)
            directory = str(entry["directory"])
        else:
            context = contexts.get(relative, {}).get("context")
            if context and context not in context_args:
                context_args[context] = reference_args_for_header(
                    db, os.path.join(repo_root, context))
            if context:
                args, directory = context_args[context]
            else:
                args, directory = list(fallback_args), fallback_dir
            if relative.endswith(".cpp"):
                args = [value for value in args if value != "-x" and value != "c++"]
        payloads.append((repo_root, relative, absolute, args, directory))

    functions: list[FunctionRecord] = []
    classes: list[ClassRecord] = []
    failures: list[str] = []
    if workers > 1:
        results, worker_failures = _measure_parallel(
            payloads, workers, result_timeout=result_timeout, max_pools=max_pools)
    else:
        results = [_measure_one(payload) for payload in payloads]
        worker_failures = []

    # A file that parses without an error yet yields neither a function nor a
    # class is either a hole in the measurement or a file that legitimately
    # declares nothing, and the two must not be merged: a hole read as clean
    # is how B1-F006 survived. libclang reports an unresolved include as a
    # diagnostic rather than an exception, so the diagnostics decide the
    # classification:
    #   * diagnostics located in the file  -> measurement hole, listed in
    #     ``unmeasured_files`` and detailed in ``parse_diagnostics``;
    #   * no diagnostics, a header parsed with a context that really includes
    #     it -> ``declaration_only_files``: the file was measured and contains
    #     no function or class definition;
    #   * anything else -> ``unmeasured_files``, because nothing proves the
    #     file was measured. Translation units always stay in this list when
    #     they produce no records, so no file is hidden.
    # Diagnostics are collected for every file that carries them, including
    # files that still produced records: a header can parse its own declarations
    # and still fail to resolve a base class, and that must stay visible.
    # ``HEADER_MAIN_FILE_ARTIFACTS`` entries are excluded from this evidence by
    # :func:`_parse_diagnostics`, because parsing a header as the main file
    # makes clang report its include guard: that signal is about the method,
    # not the file, and it would otherwise read as a hole for every header.
    unmeasured: list[str] = []
    declaration_only: list[str] = []
    diagnostics_detail: list[dict] = []
    for relative, file_functions, file_classes, error, file_diagnostics in results:
        if error:
            failures.append(f"{relative}: {error}")
            continue
        functions.extend(file_functions)
        classes.extend(file_classes)
        if file_diagnostics:
            diagnostics_detail.append({
                "file": relative,
                "errors": len(file_diagnostics),
                "first": file_diagnostics[0],
            })
        if file_functions or file_classes:
            continue
        if (not file_diagnostics and relative.endswith(".h")
                and contexts.get(relative, {}).get("context")):
            declaration_only.append(relative)
        else:
            unmeasured.append(relative)
    unmeasured.sort()
    declaration_only.sort()
    diagnostics_detail.sort(key=lambda row: row["file"])

    functions.sort(key=lambda record: (record.file, record.start_line, record.qualified))
    classes.sort(key=lambda record: (record.file, record.start_line, record.name))
    for record in functions:
        record.identity = f"{record.file}:{record.qualified}:{_signature_hash(record.signature)}"
    for record in classes:
        record.identity = f"{record.file}:{record.name}:{_signature_hash(record.name)}"
    header_context_report = [{"file": row["file"], "context": row["context"], "via": row["via"]}
                             for row in sorted(contexts.values(),
                                               key=lambda row: row["file"])]
    return {"functions": functions, "classes": classes, "failures": failures,
            "worker_failures": worker_failures, "unmeasured_files": unmeasured,
            "declaration_only_files": declaration_only,
            "parse_diagnostics": diagnostics_detail,
            "header_contexts": header_context_report}


def header_inclusion_map(corpus_obj) -> dict[str, list[str]]:
    """Which corpus files name each corpus header in a quoted include directive.

    A header has no compile-database entry, so its measurement depends on the
    flags of a translation unit that includes it (B1-F006). The map is built
    lexically from the corpus sources rather than from a preprocessed include
    chain: quoted includes are the project's convention for project headers,
    and angle-bracket includes name system or third-party headers that are
    outside the corpus by construction, so the lexical scan covers exactly the
    edges that can supply a consuming context.

    An include literal resolves to corpus paths by exact corpus-relative match
    first and by basename second, which mirrors how the compiler resolves
    ``#include "X.h"`` against the including file's directory and the include
    directories. A basename that matches several corpus files yields all of
    them as candidates: the search below is deterministic, and refusing to
    guess keeps a wrong context from being attributed to a header.
    """
    import re

    include_directive = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.MULTILINE)
    by_name: dict[str, list[str]] = {}
    for relative in corpus_obj.measured:
        by_name.setdefault(PurePosixPath(relative).name, []).append(relative)
    includes: dict[str, list[str]] = {}
    for includer in corpus_obj.measured:
        try:
            text = Path(os.path.join(corpus_obj.repo_root, includer)).read_text(
                encoding="utf-8", errors="replace")
        except OSError:
            continue
        for literal in include_directive.findall(text):
            literal = literal.strip().replace("\\", "/")
            candidates = by_name.get(PurePosixPath(literal).name, [])
            resolved = [relative for relative in candidates
                        if relative == literal or relative.endswith("/" + literal)]
            if not resolved:
                resolved = candidates
            for header in resolved:
                if header == includer:
                    continue
                includes.setdefault(header, []).append(includer)
    return {header: sorted(set(consumers)) for header, consumers in includes.items()}


def header_reference_contexts(corpus_obj, db: dict[str, dict[str, object]],
                              includes: dict[str, list[str]]) -> dict[str, dict]:
    """The translation unit whose compile flags are used for each header.

    The old rule took the first production file that had a compile-database
    entry, which is only a proxy for "includes this header": it happened to
    work for same-named translation units and silently failed for the four Qt
    headers of B1-F006, whose includes are only satisfiable from a consumer's
    context. The consumer is now searched for directly. A direct includer with
    a compile-database entry is used as is; a header included only by other
    headers is resolved through the shortest inclusion chain to such a
    translation unit. The search is breadth-first over a sorted frontier and
    stops at the first unit with an entry, so the shallowest includer wins and,
    within one depth, the first name in sorted order: the choice is reproducible
    across runs and worker counts, and the chain is reported so a reviewer can
    see which context supplied the flags.

    A header with no consumer in the corpus keeps ``context: None`` and falls
    back to the corpus-wide reference exactly as before. Nothing is hidden: if
    it still produces no records it stays in ``unmeasured_files``.
    """
    repo_root = str(corpus_obj.repo_root).rstrip("/") + "/"

    def has_entry(relative: str) -> bool:
        return db.get(os.path.join(corpus_obj.repo_root, relative)) is not None

    contexts: dict[str, dict] = {}
    for header in sorted(relative for relative in corpus_obj.measured
                         if relative.endswith(".h")):
        frontier = [header]
        seen = {header}
        parent: dict[str, str] = {header: ""}
        found: str | None = None
        while frontier and found is None:
            nxt: list[str] = []
            for current in sorted(frontier):
                for consumer in sorted(includes.get(current, [])):
                    if consumer in seen:
                        continue
                    seen.add(consumer)
                    parent[consumer] = current
                    if consumer.endswith(".cpp") and has_entry(consumer):
                        found = consumer
                        break
                    nxt.append(consumer)
                if found is not None:
                    break
            frontier = nxt
        if found is None:
            contexts[header] = {"file": header, "context": None, "via": []}
            continue
        via: list[str] = []
        node = found
        while node != header:
            via.append(node)
            node = parent[node]
        contexts[header] = {"file": header, "context": found,
                            "via": list(reversed(via)), "reference": repo_root + found}
    return contexts


def reference_args_for_header(
    db: dict[str, dict[str, object]], preferred_absolute: str
) -> tuple[list[str], str]:
    """Arguments used to parse a file that has no compile-database entry.

    The file is parsed as C++ with the flags of ``preferred_absolute``, which
    the driver now supplies as a translation unit that actually includes the
    header (see :func:`header_reference_contexts`), falling back to the first
    production unit with an entry when the corpus contains no consumer. The
    fallback keeps the previous behaviour for orphan headers rather than
    silently dropping them.
    """
    absolute = preferred_absolute
    entry = db.get(absolute)
    if entry is None:
        for candidate in sorted(db):
            if candidate.endswith(".cpp"):
                entry = db[candidate]
                absolute = candidate
                break
    if entry is None:
        raise RuntimeError("compile database contains no usable translation unit")
    args = parse_args_for(entry, absolute)
    if not args:
        raise RuntimeError(f"compile database entry for {absolute} has no usable arguments")
    return ["-x", "c++"] + args, str(entry["directory"])


def line_counts(corpus_obj) -> dict:
    """Physical and code lines per corpus class, each file counted once."""
    totals = {"physical": 0, "code": 0}
    per_class = {
        "production": {"physical": 0, "code": 0, "files": 0},
        "test": {"physical": 0, "code": 0, "files": 0},
    }
    for group, paths in (("production", corpus_obj.production), ("test", corpus_obj.tests)):
        for relative in paths:
            path = os.path.join(corpus_obj.repo_root, relative)
            try:
                text = Path(path).read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            lines = text.splitlines()
            physical = len(lines)
            code = _code_lines(lines, 1, physical)
            per_class[group]["physical"] += physical
            per_class[group]["code"] += code
            per_class[group]["files"] += 1
            totals["physical"] += physical
            totals["code"] += code
    return {"totals": totals, "by_class": per_class}


def summarize(functions: list, classes: list, corpus_obj) -> dict:
    """Aggregate the records into the committed baseline summary shape."""
    prod = [f for f in functions if f.file.startswith("src/")]
    test = [f for f in functions if f.file.startswith("tests/")]
    mean = lambda rows, key: round(sum(getattr(r, key) for r in rows) / max(1, len(rows)), 2)
    return {
        "files": {
            "corpus_source": corpus_obj.source,
            "production": len(corpus_obj.production),
            "test": len(corpus_obj.tests),
            "tooling": len(corpus_obj.tooling),
            "lines": line_counts(corpus_obj),
        },
        "functions": {
            "production": len(prod),
            "test": len(test),
            "total": len(functions),
        },
        "classes": {
            "production": len([c for c in classes if c.file.startswith("src/")]),
            "total": len(classes),
        },
        "length": {
            "gt_80_production": len([f for f in prod if f.physical_lines > 80]),
            "gt_80_test": len([f for f in test if f.physical_lines > 80]),
            "max_production": max((f.physical_lines for f in prod), default=0),
        },
        "complexity": {
            "ccn_gt_15_production": len([f for f in prod if f.cyclomatic > 15]),
            "ccn_gt_15_test": len([f for f in test if f.cyclomatic > 15]),
            "max_production": max((f.cyclomatic for f in prod), default=0),
            "mean_production": mean(prod, "cyclomatic"),
        },
        "nesting": {
            "max_production": max((f.nesting for f in prod), default=0),
            "gt_6_production": len([f for f in prod if f.nesting > 6]),
            "mean_production": mean(prod, "nesting"),
        },
        "parameters": {
            "gt_5_production": len([f for f in prod if f.params > 5]),
            "max_production": max((f.params for f in prod), default=0),
        },
        "classes_size": {
            "max_methods_production": max((c.methods for c in classes), default=0),
            "max_physical_lines_production": max(
                (c.physical_lines for c in classes if c.file.startswith("src/")), default=0),
        },
    }


def over_threshold(functions: list) -> list:
    """Production functions breaching the approved coding-standard thresholds.

    Thresholds (docs/CODING_STANDARDS.md): cyclomatic > 15, physical lines > 80,
    parameters > 5, nesting > 6. The list is the committed baseline's breach
    table: it is what a reviewer needs, and it is small enough to keep in git.
    """
    rows = []
    for record in functions:
        if not record.file.startswith("src/"):
            continue
        if (record.cyclomatic > 15 or record.physical_lines > 80
                or record.params > 5 or record.nesting > 6):
            rows.append({
                "identity": record.identity,
                "file": record.file,
                "qualified": record.qualified,
                "start_line": record.start_line,
                "physical_lines": record.physical_lines,
                "cyclomatic": record.cyclomatic,
                "nesting": record.nesting,
                "params": record.params,
            })
    rows.sort(key=lambda row: (row["file"], row["qualified"], row["start_line"]))
    return rows


def per_file(functions: list) -> list:
    """Per-file aggregates, used by the module-level report and the gate."""
    buckets: dict[str, dict] = {}
    for record in functions:
        row = buckets.setdefault(record.file, {
            "file": record.file, "functions": 0, "max_lines": 0,
            "max_cyclomatic": 0, "max_nesting": 0, "total_cyclomatic": 0,
        })
        row["functions"] += 1
        row["max_lines"] = max(row["max_lines"], record.physical_lines)
        row["max_cyclomatic"] = max(row["max_cyclomatic"], record.cyclomatic)
        row["max_nesting"] = max(row["max_nesting"], record.nesting)
        row["total_cyclomatic"] += record.cyclomatic
    rows = sorted(buckets.values(), key=lambda row: row["file"])
    for row in rows:
        row["mean_cyclomatic"] = round(row["total_cyclomatic"] / row["functions"], 2)
    return rows


def header_footprint(corpus_obj) -> dict:
    """Context cost per production header, for the ~32 K local-model budget.

    A4 §13 requires the header footprint to be tracked, because a single header
    can consume a third of the budget an agent has for one change. The count is
    a documented heuristic - one token per four characters - so it is comparable
    across headers and across time without depending on a specific tokenizer.
    """
    rows = []
    for relative in corpus_obj.production:
        if not relative.endswith(".h"):
            continue
        path = os.path.join(corpus_obj.repo_root, relative)
        try:
            text = Path(path).read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        rows.append({
            "file": relative,
            "physical_lines": len(text.splitlines()),
            "estimated_tokens": (len(text) + 3) // 4,
        })
    rows.sort(key=lambda row: (-row["estimated_tokens"], row["file"]))
    total = sum(row["estimated_tokens"] for row in rows)
    summary = {
        "headers": len(rows),
        "estimated_tokens_total": total,
        "heuristic": "estimated_tokens = ceil(chars / 4)",
    }
    if rows:
        summary["largest_header"] = rows[0]["file"]
        summary["largest_estimated_tokens"] = rows[0]["estimated_tokens"]
    return {"summary": summary, "headers": rows}
