"""Self-tests for the quality infrastructure itself (B1 section 15).

Every test runs against a synthetic temporary repository, never against the
production sources: the infrastructure is proven to detect things without
committing deliberately broken code. Run with:

    python3 tools/quality/quality.py selftest
"""

from __future__ import annotations

import copy
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import boundaries  # noqa: E402
import compiler_warnings as warnings  # noqa: E402
import corpus  # noqa: E402
import duplication  # noqa: E402
import formatting  # noqa: E402
import gate  # noqa: E402
import include_graph  # noqa: E402
import metrics  # noqa: E402
import tidy  # noqa: E402

CLANG = "/usr/bin/clang++"


def temp_repo(files: dict) -> str:
    root = tempfile.mkdtemp(prefix="od-quality-selftest-")
    for path, text in files.items():
        target = os.path.join(root, path)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        Path(target).write_text(text, encoding="utf-8")
    git(root, "init", "-q")
    git(root, "-c", "user.email=self@test", "-c", "user.name=self", "add", "-A")
    git(root, "-c", "user.email=self@test", "-c", "user.name=self",
        "commit", "-q", "-m", "selftest")
    return root


def git(root: str, *args: str) -> None:
    subprocess.run(["git", "-C", root, *args], capture_output=True, text=True, check=True)


def compile_db(root: str, cpp_paths: tuple) -> str:
    directory = os.path.join(root, "build-audit")
    os.makedirs(directory, exist_ok=True)
    entries = []
    for relative in cpp_paths:
        absolute = os.path.join(root, relative)
        entries.append({"directory": root, "file": absolute,
                        "command": f"{CLANG} -std=c++20 -c {absolute} -o {absolute}.o"})
    path = os.path.join(directory, "compile_commands.json")
    Path(path).write_text(json.dumps(entries), encoding="utf-8")
    return path


def skeleton(**detail_overrides) -> dict:
    report = {
        "metrics": {"files": {"production": 3, "test": 0, "tooling": 0}},
        "detail": {
            "cycles": [],
            "upward_edges": [],
            "boundary_findings": [],
            "protected_paths": {name: [] for name in boundaries.PROTECTED},
            "functions_over_threshold": [],
            "duplicate_blocks": [],
        },
    }
    report["detail"].update(copy.deepcopy(detail_overrides))
    return report


def write_json(path: str, payload: dict) -> str:
    Path(path).write_text(json.dumps(payload), encoding="utf-8")
    return path


def breach(file: str, qualified: str, cyclomatic: int = 20, physical_lines: int = 90,
           nesting: int = 7, params: int = 6) -> dict:
    return {"identity": f"{file}:{qualified}:deadbeef0000", "file": file, "qualified": qualified,
            "start_line": 1, "physical_lines": physical_lines, "cyclomatic": cyclomatic,
            "nesting": nesting, "params": params}


def protected(file: str, line: int, digest: str) -> dict:
    return {"file": file, "line": line, "hash": digest}


def gate_with(report: dict, baseline: dict) -> tuple:
    root = tempfile.mkdtemp(prefix="od-quality-selftest-gate-")
    path = write_json(os.path.join(root, "metrics.json"), baseline)
    buffer = __import__("io").StringIO()
    previous = sys.stdout
    sys.stdout = buffer
    try:
        status = gate.check(report, path, root=root)
    finally:
        sys.stdout = previous
    return status, buffer.getvalue()


def run() -> int:
    results = []
    # The scratch trees built below are their own git repositories. An inherited
    # OPENDESIGNER_QUALITY_CORPUS_MANIFEST - ci/local-ci.sh exports it for the
    # reference-container run, where the staged tree has no .git - would point
    # every scratch tree at the wrong file list, so it is cleared here and
    # restored afterwards. The manifest route has its own self-test.
    inherited = os.environ.pop(corpus.CORPUS_MANIFEST_ENV, None)
    try:
        for name, function in TESTS:
            try:
                ok, detail = function()
            except Exception as exc:  # noqa: BLE001 - the self-test reports, not raises
                ok, detail = False, f"raised {type(exc).__name__}: {exc}"
            results.append((name, ok, detail))
    finally:
        if inherited is not None:
            os.environ[corpus.CORPUS_MANIFEST_ENV] = inherited
    print("quality infrastructure self-tests")
    for name, ok, detail in results:
        print(f"  {'PASS' if ok else 'FAIL'} {name}: {detail}")
    failed = [name for name, ok, _ in results if not ok]
    print(f"self-tests: {len(results) - len(failed)} passed, {len(failed)} failed")
    return 1 if failed else 0


# --------------------------------------------------------------------------- tests


def t_cycle_detected() -> tuple:
    root = temp_repo({"src/a.h": '#include "b.h"\n',
                      "src/b.h": '#include "a.h"\n',
                      "src/main.cpp": '#include "a.h"\nint main() { return 0; }\n'})
    graph = include_graph.measure(corpus.build_corpus(root))
    report = skeleton(cycles=graph["cycles"])
    status, output = gate_with(report, skeleton())
    ok = len(graph["cycles"]) == 1 and status == 1 and "new_include_cycle" in output
    return ok, f"cycles={len(graph['cycles'])} gate={status}"


def t_upward_edge_detected() -> tuple:
    root = temp_repo({"src/CadViewport.h": "class CadViewport {};\n",
                      "src/Kernel.cpp": '#include "CadViewport.h"\nint main() { return 0; }\n',
                      "src/Kernel.h": "\n"})
    corpus_obj = corpus.build_corpus(root)
    graph = include_graph.measure(corpus_obj)
    bounds = boundaries.measure(corpus_obj, graph)
    report = skeleton(upward_edges=bounds["upward_edges"])
    status, output = gate_with(report, skeleton())
    ok = bounds["upward_edges"] and status == 1 and "new_upward_include_edge" in output
    layers = {edge["from_layer"] for edge in bounds["upward_edges"]}
    return ok, f"edges={len(bounds['upward_edges'])} layers={sorted(layers)} gate={status}"


def t_qt_include_detected() -> tuple:
    root = temp_repo({"src/Kernel.cpp": '#include <QWidget>\nint main() { return 0; }\n'})
    corpus_obj = corpus.build_corpus(root)
    bounds = boundaries.measure(corpus_obj, include_graph.measure(corpus_obj))
    report = skeleton(boundary_findings=bounds["findings"])
    status, output = gate_with(report, skeleton())
    ok = bounds["findings"] and status == 1 and "qt_include_in_kernel_layer" in output
    return ok, f"findings={len(bounds['findings'])} gate={status}"


def t_protected_change_detected() -> tuple:
    report = skeleton(protected_paths={"geometric_tolerance": [protected("src/G.cpp", 3, "aaaa") ]})
    baseline = skeleton(protected_paths={"geometric_tolerance": [protected("src/G.cpp", 3, "bbbb")]})
    status, output = gate_with(report, baseline)
    ok = status == 1 and "protected_path_change" in output
    return ok, f"gate={status}"


def t_line_shift_not_a_finding() -> tuple:
    report = skeleton(protected_paths={"geometric_tolerance": [protected("src/G.cpp", 9, "aaaa")]})
    baseline = skeleton(protected_paths={"geometric_tolerance": [protected("src/G.cpp", 3, "aaaa")]})
    status, output = gate_with(report, baseline)
    return status == 0 and "protected_path_change" not in output, f"gate={status}"


def t_complexity_informational() -> tuple:
    report = skeleton(functions_over_threshold=[breach("src/New.cpp", "newFunction")])
    status, output = gate_with(report, skeleton())
    return status == 0 and "new_complexity_breach" in output, f"gate={status}"


def t_historical_does_not_block() -> tuple:
    state = skeleton(
        cycles=[["src/a.h", "src/b.h"]],
        upward_edges=[{"from": "src/A.cpp", "to": "src/CadViewport.h",
                       "from_layer": "L4", "to_layer": "L5"}],
        boundary_findings=[{"file": "src/A.cpp", "layer": "L4", "finding": "historical"}],
        protected_paths={"geometric_tolerance": [protected("src/G.cpp", 3, "aaaa")]},
        functions_over_threshold=[breach("src/Old.cpp", "oldFunction")],
        duplicate_blocks=[{"window": 12, "tokens": 12, "files": ["src/a.cpp", "src/b.cpp"],
                           "occurrences": 2, "first_lines": []}],
    )
    status, output = gate_with(copy.deepcopy(state), copy.deepcopy(state))
    return status == 0 and "0 mandatory, 0 informational" in output, f"gate={status}"


def t_measurement_failure_not_clean() -> tuple:
    report = skeleton()
    report["measurement_failures"] = ["src/x.cpp: parse failed"]
    status, _ = gate_with(report, skeleton())
    return status == 2, f"gate={status}"


def t_warning_detected() -> tuple:
    root = temp_repo({"src/Bad.cpp": "int main() { int value; if (value) { return 1; } return 0; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/Bad.cpp",)))
    payload = warnings.measure(corpus_obj, db, workers=1)
    correctness = [row for row in payload["warnings"] if row["class"] == "correctness"]
    baseline = write_json(os.path.join(root, "warnings.json"), {"warnings": []})
    status = gate.check_list(payload["warnings"], baseline)
    ok = payload["summary"]["open_designer_warnings"] > 0 and correctness and status == 1
    return ok, (f"warnings={payload['summary']['open_designer_warnings']} "
                f"correctness={len(correctness)} gate={status}")


def t_tidy_detected() -> tuple:
    root = temp_repo({
        # The fixture uses the same machine-readable tier table as the project's
        # .clang-tidy, so the self-test exercises the real parser contract.
        ".clang-tidy": ("---\nChecks: >-\n  -*,\n  cppcoreguidelines-init-variables,\n"
                        "  readability-identifier-length,\n"
                        "# tier: M  cppcoreguidelines-*\n# tier: I  readability-*\n"
                        "# tier: D  readability-identifier-length\n"),
        "src/Bad.cpp": ("int main() { int value; return value; }\n"),
    })
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/Bad.cpp",)))
    payload = tidy.measure(corpus_obj, db, jobs=1)
    mandatory = [row for row in payload["findings"] if row["tier"] == "M"]
    baseline = write_json(os.path.join(root, "tidy.json"), {"findings": []})
    status = gate.check_list(payload["findings"], baseline, class_key="tier")
    ok = payload["findings"] and mandatory and status == 1
    return ok, (f"findings={payload['summary']['findings']} tierM={len(mandatory)} "
                f"gate={status} checks={payload['summary']['checks_configured']}")


def t_missing_tools_actionable() -> tuple:
    root = temp_repo({"src/A.cpp": "int main() { return 0; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp",)))
    messages = []
    saved = os.environ.get("PATH")
    os.environ["PATH"] = ""
    try:
        for name, call in (
            ("warnings", lambda: warnings.measure(corpus_obj, db, workers=1)),
            ("tidy", lambda: tidy.measure(corpus_obj, db, jobs=1)),
            ("format", lambda: formatting.measure(corpus_obj)),
        ):
            try:
                call()
                messages.append(f"{name}: no error")
            except RuntimeError as exc:
                messages.append(f"{name}: {str(exc)[:60]}")
    finally:
        os.environ["PATH"] = saved
    ok = all("no error" not in message for message in messages)
    return ok, "; ".join(messages)


def t_deterministic() -> tuple:
    root = temp_repo({"src/A.cpp": "int main() { int v = 1; if (v) { return 1; } return 0; }\n",
                      "src/B.cpp": "int other() { return 2; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp", "src/B.cpp")))
    first = _summary(corpus_obj, db)
    second = _summary(corpus_obj, db)
    graph_a = json.dumps(include_graph.measure(corpus_obj)["summary"], sort_keys=True)
    graph_b = json.dumps(include_graph.measure(corpus_obj)["summary"], sort_keys=True)
    ok = (json.dumps(first, sort_keys=True) == json.dumps(second, sort_keys=True)
          and graph_a == graph_b)
    return ok, f"identical={ok}"


def _summary(corpus_obj, db: dict) -> dict:
    measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    return metrics.summarize(measured["functions"], measured["classes"], corpus_obj)


def t_documentation_only_change() -> tuple:
    state = skeleton(functions_over_threshold=[breach("src/Old.cpp", "oldFunction")])
    root = tempfile.mkdtemp(prefix="od-quality-selftest-gate-")
    path = write_json(os.path.join(root, "metrics.json"), copy.deepcopy(state))
    buffer = __import__("io").StringIO()
    previous = sys.stdout
    sys.stdout = buffer
    try:
        status = gate.check(copy.deepcopy(state), path,
                            changed_files={"docs/ROADMAP.md"}, root=root)
    finally:
        sys.stdout = previous
    output = buffer.getvalue()
    return status == 0 and "0 mandatory, 0 informational" in output, f"gate={status}"


def t_duplication_detected() -> tuple:
    block = "\n".join(f"    value{index} = index * 2 + offset;"
                      for index in range(14)) + "\n"
    root = temp_repo({"src/A.cpp": f"void first() {{\n{block}}}\n",
                      "src/B.cpp": f"void second() {{\n{block}}}\n"})
    payload = duplication.measure(corpus.build_corpus(root))
    ok = (payload["summary"]["cross_file_windows"] >= 1
          and payload["summary"]["duplicated_lines"] >= 14)
    return ok, (f"windows={payload['summary']['cross_file_windows']} "
                f"lines={payload['summary']['duplicated_lines']}")


def t_formatting_deviation() -> tuple:
    config = ("---\nBasedOnStyle: Google\nIndentWidth: 4\nColumnLimit: 100\n...\n")
    root = temp_repo({"tools/quality/config/clang-format.yaml": config,
                      "src/A.cpp": "int  main( ) {   return 0; }\n"})
    payload = formatting.measure(corpus.build_corpus(root))
    ok = payload["summary"]["deviating_files"] == 1 and payload["summary"]["deviating_lines"] > 0
    return ok, (f"deviating_files={payload['summary']['deviating_files']} "
                f"lines={payload['summary']['deviating_lines']}")


def t_header_footprint_measured() -> tuple:
    root = temp_repo({"src/Big.h": "// " + "x" * 4000 + "\n", "src/Small.h": "// tiny\n"})
    payload = metrics.header_footprint(corpus.build_corpus(root))
    ok = (payload["summary"]["headers"] == 2
          and payload["headers"][0]["file"] == "src/Big.h"
          and payload["headers"][0]["estimated_tokens"]
          > payload["headers"][1]["estimated_tokens"])
    return ok, (f"headers={payload['summary']['headers']} "
                f"largest={payload['headers'][0]['file']}")


def t_certify_index_idempotent() -> tuple:
    root = temp_repo({"docs/FAST_DIRECT_MODELING_CERTIFICATION.md":
                      "# Certification\n\nintro\n\n## 1. First\n\nuses 1e-6 tolerance\n\n"
                      "## 2. Second\n\nplain text\n"})
    tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), "certify_index.py")
    doc = os.path.join(root, "docs/FAST_DIRECT_MODELING_CERTIFICATION.md")
    for _ in range(2):
        subprocess.run([sys.executable, tool, "--root", root, "--write"],
                       capture_output=True, text=True, check=True)
    text = Path(doc).read_text(encoding="utf-8")
    ok = text.count("## 0. Index") == 1 and "| 1e-6 |" in text
    return ok, f"indexes={text.count('## 0. Index')}"


def t_version_guard() -> tuple:
    """A new correctness-class finding is mandatory only when the toolchain
    matches the baseline. Measured fact: clang 18.1.3 and clang 23.1.6 count
    different decision points for identical source, and a different compiler
    emits a different diagnostic set, so a cross-version comparison would
    invent regressions. The gate must say so instead of blocking."""
    root = temp_repo({
        "docs/quality-baseline/metrics.json": json.dumps(
            {"tool_versions": {"clang++": "Clang 23.1.6",
                               "libclang-python": "cursor-kinds=290"}}),
        "docs/quality-baseline/warnings.json": json.dumps({"warnings": []}),
    })
    baseline_path = os.path.join(root, "docs/quality-baseline/warnings.json")
    new_finding = [{"identity": "src/Widget.cpp:-Wuninitialized", "file": "src/Widget.cpp",
                    "lines": [12], "flag": "-Wuninitialized", "class": "correctness",
                    "message": "uninitialized"}]
    same = gate.check_list(new_finding, baseline_path,
                           current_versions={"clang++": "Clang 23.1.6",
                                             "libclang-python": "cursor-kinds=290"})
    other = gate.check_list(new_finding, baseline_path,
                            current_versions={"clang++": "Clang 18.1.3",
                                              "libclang-python": "cursor-kinds=209"})
    ok = same == 1 and other == 0
    return ok, f"matching_exit={same} mismatched_exit={other}"


def t_corpus_manifest() -> tuple:
    root = temp_repo({"src/A.cpp": "#include \"A.h\"\nint main() { return f(); }\n",
                      "src/A.h": "int f();\n"})
    manifest = os.path.join(root, "corpus-manifest.txt")
    Path(manifest).write_text("src/A.cpp\nsrc/A.h\n", encoding="utf-8")
    os.environ[corpus.CORPUS_MANIFEST_ENV] = manifest
    try:
        measured = corpus.build_corpus(root)
    finally:
        os.environ.pop(corpus.CORPUS_MANIFEST_ENV, None)
    Path(manifest).write_text("src/A.cpp\nsrc/Missing.cpp\n", encoding="utf-8")
    os.environ[corpus.CORPUS_MANIFEST_ENV] = manifest
    try:
        corpus.build_corpus(root)
        refused = False
    except RuntimeError:
        refused = True
    finally:
        os.environ.pop(corpus.CORPUS_MANIFEST_ENV, None)
    ok = (measured.source.startswith("manifest:")
          and sorted(measured.production) == ["src/A.cpp", "src/A.h"]
          and refused)
    return ok, f"source={measured.source} production={len(measured.production)} missing_refused={refused}"


TESTS = (
    ("circular dependency detected", t_cycle_detected),
    ("kernel to UI dependency detected", t_upward_edge_detected),
    ("Qt include in kernel layer detected", t_qt_include_detected),
    ("protected tolerance change detected", t_protected_change_detected),
    ("source line shift is not a finding", t_line_shift_not_a_finding),
    ("complexity increase is informational", t_complexity_informational),
    ("historical findings do not block", t_historical_does_not_block),
    ("failed measurement is not clean", t_measurement_failure_not_clean),
    ("new correctness warning detected", t_warning_detected),
    ("toolchain mismatch downgrades cross-version findings", t_version_guard),
    ("new clang-tidy finding detected", t_tidy_detected),
    ("missing tools produce actionable errors", t_missing_tools_actionable),
    ("repeated measurement is identical", t_deterministic),
    ("documentation-only change is clean", t_documentation_only_change),
    ("cross-file duplication detected", t_duplication_detected),
    ("formatting deviation measured", t_formatting_deviation),
    ("header context footprint measured", t_header_footprint_measured),
    ("certification index is idempotent", t_certify_index_idempotent),
    ("corpus manifest defines the corpus", t_corpus_manifest),
)
