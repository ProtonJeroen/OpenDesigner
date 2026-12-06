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
from dataclasses import dataclass, field
from pathlib import Path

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
            signature = ""
            try:
                signature = str(node.type.get_canonical().pretty_printed or "")
            except Exception:
                signature = ""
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


def _measure_one(payload: tuple):
    """Worker body: parse one corpus file and return its records."""
    (repo_root, relative, absolute, args, directory) = payload
    from clang import cindex

    index = cindex.Index.create()
    try:
        tu = parse_unit(index, absolute, args, directory)
    except Exception as exc:
        return (relative, [], [], f"parse failed: {exc}")
    functions: list[FunctionRecord] = []
    classes: list[ClassRecord] = []
    try:
        measure_translation_unit(tu, repo_root, relative, {}, functions, classes)
    except Exception as exc:
        return (relative, [], [], f"walk failed: {exc}")
    return (relative, functions, classes, "")


def measure_corpus(corpus_obj, db: dict[str, dict[str, object]], workers: int = 4):
    """Measure every corpus file exactly once.

    Returns the function and class records plus the list of files that could not
    be parsed. A file that cannot be parsed is reported, never silently dropped.
    """
    import multiprocessing as mp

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
    header_args, header_dir = reference_args_for_header(db, root + reference)

    payloads = []
    for relative in corpus_obj.measured:
        absolute = os.path.join(repo_root, relative)
        entry = db.get(absolute)
        if entry is not None:
            args = parse_args_for(entry, absolute)
            directory = str(entry["directory"])
        else:
            args = list(header_args)
            directory = header_dir
            if relative.endswith(".cpp"):
                args = [value for value in args if value != "-x" and value != "c++"]
        payloads.append((repo_root, relative, absolute, args, directory))

    functions: list[FunctionRecord] = []
    classes: list[ClassRecord] = []
    failures: list[str] = []
    if workers > 1:
        with mp.Pool(processes=workers) as pool:
            results = pool.map(_measure_one, payloads, chunksize=4)
    else:
        results = [_measure_one(payload) for payload in payloads]

    for relative, file_functions, file_classes, error in results:
        if error:
            failures.append(f"{relative}: {error}")
        functions.extend(file_functions)
        classes.extend(file_classes)

    functions.sort(key=lambda record: (record.file, record.start_line, record.qualified))
    classes.sort(key=lambda record: (record.file, record.start_line, record.name))
    for record in functions:
        record.identity = f"{record.file}:{record.qualified}:{_signature_hash(record.signature)}"
    for record in classes:
        record.identity = f"{record.file}:{record.name}:{_signature_hash(record.name)}"
    return {"functions": functions, "classes": classes, "failures": failures}


def reference_args_for_header(
    db: dict[str, dict[str, object]], preferred_absolute: str
) -> tuple[list[str], str]:
    """Arguments used to parse a header standalone.

    A header is parsed as C++ with the include directories of one chosen
    production translation unit, so the header metrics do not depend on which
    unit happened to include it first. ``preferred_absolute`` is supplied by the
    driver from the corpus, which keeps the choice deterministic.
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
