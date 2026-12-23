"""Self-tests for the quality infrastructure itself (B1 section 15).

Every test runs against a synthetic temporary repository, never against the
production sources: the infrastructure is proven to detect things without
committing deliberately broken code. Run with:

    python3 tools/quality/quality.py selftest

The tolerance-protection legs added by package B3-Q1.2b prove the other half
of that contract: a changed or removed protected tolerance row is mandatory
in either direction, a new test threshold is informational while an existing
one stays protected, and an inventory from another detector revision is a
measurement failure rather than a set of phantom findings.
"""

from __future__ import annotations

import copy
import hashlib
import json
import multiprocessing
import os
import subprocess
import sys
import tempfile
import time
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


def tolerance_row(file: str, line: int, text: str) -> dict:
    """A protected-path row built from source text rather than a synthetic digest.

    Hashed the way the current detector hashes, ``sha1(line.strip())``. The fixture
    lines carry no indentation and no comment or string body, so the digest is
    identical under the whitespace-collapsed code basis the tolerance detector
    uses from package B3-Q1.2a: these gate legs stay valid across that change.
    """
    digest = hashlib.sha1(text.strip().encode("utf-8")).hexdigest()[:12]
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


def run(out: str = "") -> int:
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
    if out:
        # ci/local-ci.sh and the CI quality job both pass --out for this command,
        # so the machine-readable result has to be written: a console-only
        # self-test run leaves no artifact to compare against later.
        write_json(out, {"generated_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                         "summary": {"tests": len(results), "passed": len(results) - len(failed),
                                     "failed": len(failed), "failures": failed},
                         "results": [{"name": name, "ok": ok, "detail": detail}
                                     for name, ok, detail in results]})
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
    return (status == 0 and "protected_path_change" not in output
            and "protected_path_removal" not in output), f"gate={status}"


# --------------------------------------------------------------------------- B3-Q1.2b
# Gate legs for the tolerance-protection contract (docs/REFACTORING_PLAN.md §20.6,
# legs 1-4 and 11-18). They build protected-path rows the way the detector does,
# so the gate logic is proven without depending on the detector pattern that
# package B3-Q1.2a introduces.

def t_tolerance_relaxation_detected() -> tuple:
    """Leg 1: relaxing a protected tolerance in src/ is mandatory (Q1.06)."""
    old = tolerance_row("src/BRepReconstruction.cpp", 246,
                        "if (unaffectedArea >= 1.e-8) { return true; }")
    new = tolerance_row("src/BRepReconstruction.cpp", 246,
                        "if (unaffectedArea >= 1.e-4) { return true; }")
    report = skeleton(protected_paths={"geometric_tolerance": [new]})
    baseline = skeleton(protected_paths={"geometric_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = (status == 1 and "MANDATORY protected_path_change" in output
          and "MANDATORY protected_path_removal" in output)
    return ok, f"gate={status}"


def t_tolerance_literal_deletion_detected() -> tuple:
    """Leg 2: deleting a protected tolerance line is mandatory (Q1.06)."""
    old = tolerance_row("src/BRepReconstruction.cpp", 246,
                        "if (unaffectedArea >= 1.e-8) { return true; }")
    report = skeleton(protected_paths={"geometric_tolerance": []})
    baseline = skeleton(protected_paths={"geometric_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = (status == 1 and "MANDATORY protected_path_removal" in output
          and "protected_path_change" not in output)
    return ok, f"gate={status}"


def t_tolerance_replacement_outside_detector_detected() -> tuple:
    """Leg 3: `1.e-8` replaced by `0.5` removes a protected row and adds none.

    This is the hole B3-F001 left after the pattern fix: the replacement is
    invisible to the detector, so only removal detection can report it.
    """
    old = tolerance_row("src/BRepReconstruction.cpp", 246,
                        "if (unaffectedArea >= 1.e-8) { return true; }")
    report = skeleton(protected_paths={"geometric_tolerance": []})
    baseline = skeleton(protected_paths={"geometric_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = status == 1 and "MANDATORY protected_path_removal" in output
    return ok, f"gate={status}"


def t_tolerance_replaced_by_named_constant_detected() -> tuple:
    """Leg 4: `1.e-8` replaced by a named constant is mandatory for the same reason."""
    old = tolerance_row("src/BRepMeasurement.cpp", 26,
                        "constexpr double integrationTolerance = 1.e-12;")
    new = tolerance_row("src/BRepMeasurement.cpp", 26,
                        "constexpr double integrationTolerance = integrationCeiling();")
    report = skeleton(protected_paths={"geometric_tolerance": []})
    baseline = skeleton(protected_paths={"geometric_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = status == 1 and "MANDATORY protected_path_removal" in output
    return ok, f"gate={status} replacement_row_hashed={new['hash'] != old['hash']}"


def t_tolerance_comment_edit_not_a_finding() -> tuple:
    """Leg 11: editing tolerance prose is reported, never mandatory (Q1.02)."""
    old = tolerance_row("src/BRepReconstruction.h", 12,
                        "// keeps the 1e-6 reconstruction ceiling")
    new = tolerance_row("src/BRepReconstruction.h", 12,
                        "// keeps the 1e-6 reconstruction and topology ceiling")
    report = skeleton(protected_paths={"tolerance_prose": [new]})
    baseline = skeleton(protected_paths={"tolerance_prose": [old]})
    status, output = gate_with(report, baseline)
    ok = (status == 0 and "informational protected_path_change" in output
          and "MANDATORY" not in output)
    return ok, f"gate={status}"


def t_refusal_message_edit_not_a_finding() -> tuple:
    """Leg 12: deleting a refusal-message text line is prose, not a relaxed gate."""
    old = tolerance_row("src/BRepCertification.cpp", 88,
                        'throw std::invalid_argument("shell exceeds the 1e-6 ceiling");')
    report = skeleton(protected_paths={"tolerance_prose": []})
    baseline = skeleton(protected_paths={"tolerance_prose": [old]})
    status, output = gate_with(report, baseline)
    ok = status == 0 and "informational protected_path_removal" in output
    return ok, f"gate={status}"


def t_test_tolerance_change_detected() -> tuple:
    """Leg 13: relaxing an existing test threshold is mandatory (Q1.08)."""
    old = tolerance_row("tests/test_reconstruction.cpp", 412,
                        "ASSERT_NEAR(volume, 1.0, 1.e-7);")
    new = tolerance_row("tests/test_reconstruction.cpp", 412,
                        "ASSERT_NEAR(volume, 1.0, 1.e-4);")
    report = skeleton(protected_paths={"test_tolerance": [new]})
    baseline = skeleton(protected_paths={"test_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = (status == 1 and "MANDATORY protected_path_removal" in output
          and "informational new_test_tolerance" in output)
    return ok, f"gate={status}"


def t_test_tolerance_removal_detected() -> tuple:
    """Leg 14: deleting an existing test assertion is mandatory (Q1.08)."""
    old = tolerance_row("tests/test_reconstruction.cpp", 412,
                        "ASSERT_NEAR(volume, 1.0, 1.e-7);")
    report = skeleton(protected_paths={"test_tolerance": []})
    baseline = skeleton(protected_paths={"test_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = status == 1 and "MANDATORY protected_path_removal" in output
    return ok, f"gate={status}"


def t_new_test_tolerance_informational() -> tuple:
    """Leg 15: a test threshold that did not exist before is a reviewable fact."""
    new = tolerance_row("tests/test_reconstruction.cpp", 500,
                        "ASSERT_NEAR(area, 0.5, 1.e-9);")
    report = skeleton(protected_paths={"test_tolerance": [new]})
    baseline = skeleton(protected_paths={"test_tolerance": []})
    status, output = gate_with(report, baseline)
    ok = (status == 0 and "informational new_test_tolerance" in output
          and "MANDATORY" not in output)
    return ok, f"gate={status}"


def t_test_tolerance_line_shift_not_a_finding() -> tuple:
    """Leg 16: a reflowed test file moves lines, it does not relax thresholds."""
    old = tolerance_row("tests/test_reconstruction.cpp", 412,
                        "ASSERT_NEAR(volume, 1.0, 1.e-7);")
    shifted = dict(old, line=419)
    report = skeleton(protected_paths={"test_tolerance": [shifted]})
    baseline = skeleton(protected_paths={"test_tolerance": [old]})
    status, output = gate_with(report, baseline)
    ok = (status == 0 and "protected_path_change" not in output
          and "protected_path_removal" not in output)
    return ok, f"gate={status}"


def t_pre_q1_protected_path_baseline_refused() -> tuple:
    """Leg 17: a baseline from another detector revision is a measurement failure.

    Row sets are identical on both sides, so exit 2 can only come from the
    revision marker: comparing inventories produced by different pattern sets
    would otherwise read as hundreds of phantom findings.
    """
    rows = [tolerance_row("src/BRepReconstruction.cpp", 246,
                          "if (unaffectedArea >= 1.e-8) { return true; }")]
    fresh = skeleton(protected_paths={"geometric_tolerance": rows},
                     protected_path_detector=2)
    stale = skeleton(protected_paths={"geometric_tolerance": rows})
    forward, forward_output = gate_with(fresh, stale)
    reverse, reverse_output = gate_with(stale, fresh)
    ok = (forward == 2 and reverse == 2
          and "predates the tolerance detector revision" in forward_output
          and "ci/local-ci.sh quality" in forward_output
          and "protected_path_removal" not in forward_output)
    return ok, f"stale_baseline_exit={forward} newer_baseline_exit={reverse}"


def t_unrelated_protection_categories_preserved() -> tuple:
    """Leg 18: the four non-tolerance categories keep mandatory protection (Q1.09)."""
    categories = {
        "certification_gate": ["if (!BRepCertification::areValidAndClosedShells(candidate)) {",
                               "return BRepCertification::certifyShell(shape, tolerance);"],
        "validity_requirement": ["if (!face.IsValid()) { return false; }",
                                 "if (shape.ShapeType() == TopAbs_SHELL) { return true; }"],
        "atomic_refusal": ['throw std::invalid_argument("unsupported: mixed orientation");',
                           "throw ModelingError(\"refused: open shell\");"],
        "kernel_safety": ["BRepMesh_IncrementalMesh(shape, deflection, Standard_False, tolerance);",
                          "BRepGUtil::SetSafeInputMode(true);"],
    }
    baseline_rows = {name: [tolerance_row(f"src/G{order}.cpp", order + 1, text)
                            for order, text in enumerate(texts)]
                     for name, texts in categories.items()}
    baseline = skeleton(protected_paths=copy.deepcopy(baseline_rows))
    report = skeleton(protected_paths=copy.deepcopy(baseline_rows))
    clean_status, clean_output = gate_with(report, baseline)
    identical = (sorted(row["hash"] for rows in baseline_rows.values() for row in rows)
                 == sorted(row["hash"] for rows in report["detail"]["protected_paths"].values()
                           for row in rows))
    # The same inventory with one kernel-safety call removed must be mandatory.
    relaxed = skeleton(protected_paths=copy.deepcopy(baseline_rows))
    relaxed["detail"]["protected_paths"]["kernel_safety"].pop()
    removal_status, removal_output = gate_with(relaxed, baseline)
    ok = (clean_status == 0 and "0 mandatory, 0 informational" in clean_output
          and identical and removal_status == 1
          and "MANDATORY protected_path_removal" in removal_output
          and "category=kernel_safety" in removal_output)
    return ok, (f"clean={clean_status} identical={identical} "
                f"removal={removal_status}")


# --------------------------------------------------------------------------- B3-Q1.2a
# Detector legs for the tolerance detector and the C++ masking (docs/REFACTORING_PLAN.md
# §20.6, legs 5-10 and 19, plus the OCCT API and duplicate-row cases). They prove
# the detector sees every spelling of a tolerance, refuses the near-miss numbers,
# and cannot be fooled by a tolerance that only appears in a comment, a string
# body, a character literal or a raw string.

def t_tolerance_spellings_detected() -> tuple:
    """Leg 5: every documented spelling of a tolerance is inventoried (Q1.03)."""
    spellings = ("1e-8", "1.e-8", "1.0e-8", ".5e-6", "0.5e-6", "1E-8",
                 "1.e-8f", "1.e-8L", "1'000e-9", "0x1p-20", "0.000001")
    missed = [spelling for spelling in spellings
              if not boundaries.TOLERANCE_LITERAL.search(f"if (v >= {spelling}) {{ return; }}")]
    return not missed, f"spellings={len(spellings)} missed={missed}"


def t_tolerance_near_miss_numbers_excluded() -> tuple:
    """Leg 6: ordinary numbers and identifier fragments stay out of the inventory.

    A negative exponent is the discriminator, so the positive-exponent sentinels
    the audit refuses to inventory (1.e9, 1.e100, 1.e300) must not match, and
    neither may a tolerance-shaped tail of an identifier.
    """
    numbers = ("1.e9", "1.e7", "1.e100", "1.e300", "1e6", "1.5", "0.5", "100",
               "1e+8", "1.e-8x", "x1.e-8", "0x1p20", "1.5e+3", "1e6f")
    matched = [number for number in numbers
               if boundaries.TOLERANCE.search(f"if (v >= {number}) {{ return; }}")]
    return not matched, f"numbers={len(numbers)} matched={matched}"


def t_block_comment_suppressed() -> tuple:
    """Leg 7: a tolerance inside a multi-line block comment is prose, not code."""
    text = ("void f() {\n"
            "  /* the 1e-6 ceiling\n"
            "     and 1.e-8 coverage apply here */\n"
            "  if (v >= 1.e-7) { return; }\n"
            "}\n")
    masked = boundaries.code_only(text)
    code_rows = [number for number, line in enumerate(masked, 1)
                 if boundaries.TOLERANCE.search(line)]
    prose_rows = [number for number, (line, blank)
                  in enumerate(zip(text.splitlines(), masked), 1)
                  if boundaries.TOLERANCE.search(boundaries.prose_only(line, blank))]
    ok = code_rows == [4] and prose_rows == [2, 3]
    return ok, f"code_rows={code_rows} prose_rows={prose_rows}"


def t_escaped_quote_suppressed() -> tuple:
    """Leg 8: an escaped quote does not end a string, and code after it is scanned.

    The string body carries a tolerance that must not be inventoried as code;
    the ``\\"`` sequence must not close the string early, which would leak the
    rest of the message into the code inventory.
    """
    line = 'throw std::invalid_argument("says \\"1e-6\\" loudly"); if (v >= 1.e-7) { return; }'
    masked = boundaries.code_only(line)[0]
    prose = boundaries.prose_only(line, masked)
    ok = bool("1e-6" not in masked and "1.e-7" in masked
              and "1e-6" in prose and boundaries.TOLERANCE.search(prose))
    return ok, f"masked={masked!r}"


def t_character_literal_suppressed() -> tuple:
    """Leg 9: character literals are masked, including quote and backslash forms."""
    text = ("char quote = '\"'; char apostrophe = '\\''; char backslash = '\\\\';\n"
            "if (v >= 1.e-7) { return; }\n")
    masked = boundaries.code_only(text)
    code_rows = [number for number, line in enumerate(masked, 1)
                 if boundaries.TOLERANCE.search(line)]
    ok = (code_rows == [2] and "'" not in masked[0] and '"' not in masked[0]
          and len(masked[0]) == len(text.splitlines()[0]))
    return ok, f"code_rows={code_rows} masked_1={masked[0]!r}"


def t_raw_string_suppressed() -> tuple:
    """Leg 10: raw string bodies are masked, with and without a delimiter.

    An unterminated raw string runs to the end of the input rather than raising
    or leaking the body into the code inventory.
    """
    text = ('auto name = R"(the 1e-6 ceiling)"; if (v >= 1.e-7) { return; }\n'
            'auto other = R"d(1.e-8)d"; if (v >= 1.e-9) { return; }\n'
            'auto bad = R"y(1.e-8\n')
    masked = boundaries.code_only(text)
    code_rows = [number for number, line in enumerate(masked, 1)
                 if boundaries.TOLERANCE.search(line)]
    ok = (code_rows == [1, 2] and "1e-6" not in masked[0] and "1.e-7" in masked[0]
          and "1.e-8" not in masked[1] and "1.e-9" in masked[1]
          and "1.e-8" not in masked[2])
    return ok, f"code_rows={code_rows} masked_3={masked[2]!r}"


def _scanner_inventory_matches(text: str, expected: list[str]) -> tuple:
    """Check column-preserving masking and complete code/prose rows in both corpora."""
    masked = boundaries.code_only(text)
    root = temp_repo({"src/Kernel.cpp": text, "tests/ScannerTest.cpp": text})
    paths = boundaries.measure(corpus.build_corpus(root), {"edges": []})["protected_paths"]
    expected_prose = []
    ok = masked == expected
    counts = {}
    for path, category in (("src/Kernel.cpp", "geometric_tolerance"),
                           ("tests/ScannerTest.cpp", "test_tolerance")):
        rows = []
        for number, (source, code) in enumerate(zip(text.splitlines(), expected), 1):
            if boundaries.TOLERANCE.search(code):
                rows.append(dict(tolerance_row(path, number, " ".join(code.split())),
                                 layer=boundaries._row_layer(path), kind="literal"))
            prose = boundaries.prose_only(source, code)
            if boundaries.TOLERANCE.search(prose):
                expected_prose.append(
                    dict(tolerance_row(path, number, " ".join(prose.split())),
                         layer=boundaries._row_layer(path), kind="prose"))
        ok = ok and paths[category] == rows
        counts[category] = len(paths[category])
    expected_prose.sort(key=lambda row: (row["file"], row["line"]))
    ok = ok and paths["tolerance_prose"] == expected_prose
    return ok, f"mask_matches={masked == expected} code_rows={counts} prose_rows={len(paths['tolerance_prose'])}"


def t_decimal_digit_separators_scanned() -> tuple:
    lines = [f"double t = {number};" for number in
             ("1'000e-9", "1'000'000e-12", "1.000'001e-9", ".000'001e-6")]
    # Separators in integer and exponent tokens must not hide later tolerances.
    lines += ["auto n = 1'000; double t = 1.e-8;",
              "auto n = 1e1'0; double t = 1.e-8;", "double next = 1.e-7;"]
    return _scanner_inventory_matches("\n".join(lines), lines)


def t_hexadecimal_digit_separators_scanned() -> tuple:
    lines = [f"double t = {number};" for number in
             ("0x1'0p-20", "0xA'Bp-20", "0x1.A'Bp-20", "0Xf'Fp-20")]
    lines += ["auto n = 0xA'B; double t = 1.e-8;",
              "auto n = 0b1'0; double t = 1.e-8;", "double next = 1.e-7;"]
    return _scanner_inventory_matches("\n".join(lines), lines)


def t_character_literals_with_numbers_scanned() -> tuple:
    # A preceding digit in u8 must not make its quote a numeric separator.
    literals = ("'a'", "'1'", "'1e-8'", "'\\''", "'\\\\'", "'\"'",
                "u8'a'", "u'1'", "U'a'", "L'a'")
    lines = [f"auto n = 1'000; auto c = {literal}; double t = 1.e-8;"
             for literal in literals]
    expected = [line.replace(literal[literal.index("'"):],
                             " " * len(literal[literal.index("'"):]), 1)
                for line, literal in zip(lines, literals)]
    return _scanner_inventory_matches("\n".join(lines), expected)


def t_empty_line_comments_end_at_newline() -> tuple:
    lines = ["//", "double a = 1.e-8;", "  //", "double b = 1.e-7;",
             "double c = 1.e-6;//", "", "double d = 1.e-9;",
             "//", "//", "double e = 1.e-8;", "// ", "double f = 1.e-7;", "//"]
    expected = [line.split("//", 1)[0].ljust(len(line)) for line in lines]
    return _scanner_inventory_matches("\r\n".join(lines), expected)


def t_multiline_masking_preserved() -> tuple:
    lines = ["/* 1'000e-9 //", "0xA'Bp-20 */ double a = 1.e-8;",
             'auto s = R"tag(1\'000e-9 //', '0xA\'Bp-20)tag"; double b = 1.e-7;',
             'auto s = "1e-8\\', '1e-9"; double c = 1.e-6;',
             "auto c = '1e-8", "1e-9'; double d = 1.e-7;",
             "/* unterminated 1e-8", "double hidden = 1.e-9;"]
    expected = [" " * len(line) for line in lines]
    for index in (2, 4, 6):
        expected[index] = lines[index][:9] + " " * (len(lines[index]) - 9)
    for index in (1, 3, 5, 7):
        start = lines[index].index("; double") if index != 1 else lines[index].index(" double")
        expected[index] = " " * start + lines[index][start:]
    return _scanner_inventory_matches("\n".join(lines), expected)


def t_occt_tolerance_api_detected() -> tuple:
    """The OCCT tolerance APIs are inventoried; infinity guards are not."""
    apis = ("Precision::Confusion", "Precision::Intersection", "Precision::Approximation",
            "Precision::Angular", "Precision::PConfusion", "Precision::PIntersection",
            "Precision::PApproximation", "BRep_Tool::Tolerance(face)",
            "Shape::Tolerance(shape)", "GFTol::Tolerance(edge)",
            "BRepGUtil::Tolerance(shape)", "ToleranceAngular(edge)",
            "ToleranceLinear(edge, 1.e-7)", "topo.SetTolerance(1.e-6);")
    missed = [api for api in apis if not boundaries.TOLERANCE_API.search(api)]
    guards = ("Precision::IsInfinite(x)", "BRep_Tool::IsClosed(p, s)", "Shape::ToleranceX(s)")
    leaked = [guard for guard in guards if boundaries.TOLERANCE_API.search(guard)]
    return not missed and not leaked, f"apis={len(apis)} missed={missed} leaked={leaked}"


def t_tolerance_detector_corpus_probe() -> tuple:
    """Leg 19: one corpus measurement splits into code, test and prose inventories.

    The same tolerance value in a comment and in code must land in different
    categories, and the row must carry the layer and kind the gate reports.
    """
    root = temp_repo({
        "src/Kernel.cpp": ("// the 1e-6 reconstruction ceiling\n"
                           "void f() {\n"
                           "  if (v >= 1.e-8) { return; }\n"
                           "  throw std::invalid_argument(\"exceeds 1e-6\");\n"
                           "}\n"),
        "tests/test_reconstruction.cpp": ("// prose 1e-6 mention\n"
                                          "ASSERT_NEAR(volume, 1.0, 1.e-7);\n"),
    })
    corpus_obj = corpus.build_corpus(root)
    paths = boundaries.measure(corpus_obj, include_graph.measure(corpus_obj))
    geometric = [(row["file"], row["line"], row["kind"], row["layer"])
                 for row in paths["protected_paths"]["geometric_tolerance"]]
    test_rows = [(row["file"], row["line"], row["kind"], row["layer"])
                 for row in paths["protected_paths"]["test_tolerance"]]
    prose = sorted((row["file"], row["line"])
                   for row in paths["protected_paths"]["tolerance_prose"])
    ok = (geometric == [("src/Kernel.cpp", 3, "literal", "L1")]
          and test_rows == [("tests/test_reconstruction.cpp", 2, "literal", "test")]
          and prose == [("src/Kernel.cpp", 1), ("src/Kernel.cpp", 4),
                        ("tests/test_reconstruction.cpp", 1)]
          and paths["protected_path_detector"] == 2
          and paths["summary"]["protected_path_detector"] == 2)
    return ok, (f"geometric={geometric} test={test_rows} prose={prose} "
                f"detector={paths['protected_path_detector']}")


def t_duplicate_protected_row_removal_detected() -> tuple:
    """Two identical protected rows: shifting one must not account for deleting
    the other.

    Pairing additions against removals by existence rather than by count lets a
    single shifted row absorb two removals, so deleting one of two identical
    protected lines reports nothing (B3-F002).
    """
    first = tolerance_row("src/BRepMeasurement.cpp", 26, "constexpr double t = 1.e-12;")
    second = tolerance_row("src/BRepMeasurement.cpp", 40, "constexpr double t = 1.e-12;")
    shifted = dict(first, line=27)
    report = skeleton(protected_paths={"geometric_tolerance": [shifted]})
    baseline = skeleton(protected_paths={"geometric_tolerance": [first, second]})
    status, output = gate_with(report, baseline)
    ok = status == 1 and "MANDATORY protected_path_removal" in output
    return ok, f"gate={status}"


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


def t_zero_record_file_visible() -> tuple:
    """A corpus file that parses without an error yet yields neither a function
    nor a class must be listed, so an incomplete measurement can never be read
    as clean. A file already listed in the baseline is carried rather than
    reported as new debt."""
    root = temp_repo({"src/Records.cpp": "int probeValue() { return 1; }\n",
                      "src/NoRecords.cpp": "int probeGlobal = 1;\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/Records.cpp", "src/NoRecords.cpp")))
    measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    listed = measured["unmeasured_files"]
    report = skeleton()
    report["unmeasured_files"] = listed
    status, output = gate_with(report, skeleton())
    new_ok = status == 0 and "unmeasured_corpus_file" in output
    baseline = skeleton()
    baseline["unmeasured_files"] = listed
    carried_status, carried_output = gate_with(report, baseline)
    carried_ok = (carried_status == 0 and "unmeasured_corpus_file" not in carried_output
                  and "carried from the baseline: 1" in carried_output)
    ok = listed == ["src/NoRecords.cpp"] and new_ok and carried_ok
    return ok, (f"unmeasured={listed} new_gate={status} carried_gate={carried_status}")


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


def t_analysis_failure_not_clean() -> tuple:
    # A file the analyzer could not process yields no findings for that file.
    # If that failure is not already recorded in the baseline, the run must not
    # look clean: an empty report from a broken analyzer is a measurement failure
    # (exit 2), not a pass.
    root = temp_repo({"src/A.cpp": "int main() { return 0; }\n",
                      "src/Missing.cpp": "int main() { return 0; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp",)))
    payload = warnings.measure(corpus_obj, db, workers=1)
    baseline = write_json(os.path.join(root, "warnings.json"),
                          {"warnings": [], "failures": []})
    status = gate.check_list(payload["warnings"], baseline,
                             failures=payload["failures"])
    ok = bool(payload["failures"]) and status == 2
    return ok, f"failures={len(payload['failures'])} gate={status}"


def t_known_failure_stays_visible() -> tuple:
    # The same failure, already recorded in the baseline, is counted on every
    # run but does not block: this is what keeps the one corpus file that has
    # no compile-database entry from failing every merge, while keeping it
    # visible instead of silently dropped.
    root = temp_repo({"src/A.cpp": "int main() { return 0; }\n",
                      "src/Missing.cpp": "int main() { return 0; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp",)))
    payload = warnings.measure(corpus_obj, db, workers=1)
    if not payload["failures"]:
        return False, "fixture produced no analysis failure to carry"
    baseline = write_json(os.path.join(root, "warnings.json"),
                          {"warnings": [], "failures": payload["failures"]})
    status = gate.check_list(payload["warnings"], baseline,
                             failures=payload["failures"])
    return status == 0, f"carried={len(payload['failures'])} gate={status}"


def t_historical_finding_in_touched_file() -> tuple:
    # The changed-file gates analyse whole files, not changed lines. A PR that
    # touches a file carrying historical findings must not be blocked by them:
    # the finding identity is in the baseline, so it is not new debt.
    root = temp_repo({"src/Touch.cpp": "int main() { int value; if (value) { return 1; } return 0; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/Touch.cpp",)))
    payload = warnings.measure(corpus_obj, db, workers=1)
    if not payload["warnings"]:
        return False, "fixture produced no warning to carry"
    baseline = write_json(os.path.join(root, "warnings.json"),
                          {"warnings": payload["warnings"],
                           "failures": payload["failures"]})
    status = gate.check_list(payload["warnings"], baseline,
                             failures=payload["failures"])
    return status == 0, (f"warnings={payload['summary']['open_designer_warnings']} "
                         f"gate={status}")


def t_scoped_signature_subset_is_historical() -> tuple:
    # The clang-tidy identity is (file, check) and the messages at that pair
    # are compared as a set. A run scoped to fewer translation units sees a
    # subset of the messages a full-corpus run saw - measured on the real
    # corpus: src/CadViewport.h has 12 recorded occurrences, a run over two
    # translation units sees 10. The narrowed run must not report the
    # historical signature as new debt.
    root = temp_repo({
        # HeaderFilterRegex is not optional here, and its value must match the
        # path clang-tidy prints. tidy.py analyses with absolute paths, so an
        # anchored '^(src|tests)/' matches nothing. Measured truth table for
        # this fixture on both supported toolchains (Fedora Clang 23.1.6 and
        # the reference container Clang 18.1.3): no entry -> 2 findings on
        # 23.1.6, 0 on 18.1.3; anchored '^(src|tests)/' -> 0 on both; '.*'
        # and the project's '(^|/)(src|tests)/' -> 2 on both. The fixture
        # therefore uses the project's own value so it cannot drift from
        # .clang-tidy.
        ".clang-tidy": ("---\nChecks: >-\n  -*,\n  readability-inconsistent-declaration-parameter-name,\n"
                        "HeaderFilterRegex: '(^|/)(src|tests)/'\n"
                        "# tier: M  readability-*\n"),
        "src/Shared.h": "int adjust(int width);\nint adjust(int height);\n",
        "src/One.cpp": '#include "Shared.h"\nint main() { return adjust(1); }\n',
        "src/Two.cpp": '#include "Shared.h"\nint main() { return adjust(2); }\n',
    })
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/One.cpp", "src/Two.cpp")))
    full = tidy.measure(corpus_obj, db, jobs=1)
    if not full["findings"]:
        return False, ("fixture produced no clang-tidy finding: "
                       f"files_analysed={full['summary']['files_analysed']} "
                       f"checks_enabled={full['summary']['checks_enabled']} "
                       f"failures={full['failures'] or 'none'}")
    baseline = write_json(os.path.join(root, "tidy.json"),
                          {"findings": full["findings"], "failures": full["failures"]})
    scoped_db = corpus.read_compile_db(compile_db(root, ("src/One.cpp",)))
    scoped = tidy.measure(corpus_obj, scoped_db, only=("src/One.cpp",), jobs=1)
    status = gate.check_list(scoped["findings"], baseline, class_key="tier",
                             failures=scoped["failures"])
    ok = status == 0
    return ok, (f"full={full['summary']['findings']} scoped={scoped['summary']['findings']} "
                f"gate={status}")


def t_new_message_at_known_signature() -> tuple:
    # Same (file, check) identity, one message the baseline has never recorded:
    # that is new debt even though the signature itself is historical.
    row = {"identity": "src/Shared.h:readability-x", "file": "src/Shared.h",
           "check": "readability-x", "tier": "M", "count": 2, "lines": [3],
           "message_digests": ["aaaa1111aaaa", "bbbb2222bbbb"]}
    root = tempfile.mkdtemp(prefix="od-quality-selftest-")
    baseline = write_json(os.path.join(root, "tidy.json"),
                          {"findings": [dict(row, message_digests=["aaaa1111aaaa"])],
                           "failures": []})
    subset = gate.check_list([dict(row, message_digests=["aaaa1111aaaa"])], baseline,
                             class_key="tier")
    extended = gate.check_list([row], baseline, class_key="tier")
    return subset == 0 and extended == 1, f"subset={subset} extended={extended}"


def t_project_header_filter_reports_headers() -> tuple:
    # B1-F020 regression guard: HeaderFilterRegex is matched against the path
    # clang-tidy prints, which is absolute when tidy.py analyses. The project's
    # previous anchored '^(src|tests)/' matched nothing, so findings in project
    # headers were invisible: measured on the real corpus, src/NativeDocument.cpp
    # reported 116 diagnostics with the old filter and 163 with the project's
    # current value, the extra 47 sitting in src/SketchGeometry.h and
    # src/ConstructionGeometry.h. This fixture fails if that coverage is lost.
    project_filter = ""
    repo_root = os.path.dirname(os.path.dirname(
        os.path.dirname(os.path.abspath(__file__))))
    for line in open(os.path.join(repo_root, tidy.CONFIG), encoding="utf-8"):
        if line.startswith("HeaderFilterRegex:"):
            project_filter = line.split(":", 1)[1].strip().strip("'\"")
    if not project_filter:
        return False, "no HeaderFilterRegex in the project .clang-tidy"
    root = temp_repo({
        # The fixture copies the project's value rather than restating it, so
        # the two cannot drift apart.
        ".clang-tidy": ("---\nChecks: >-\n  -*,\n  readability-inconsistent-declaration-parameter-name,\n"
                        f"HeaderFilterRegex: '{project_filter}'\n"
                        "# tier: M  readability-*\n"),
        "src/Shared.h": "int adjust(int width);\nint adjust(int height);\n",
        "src/One.cpp": '#include "Shared.h"\nint main() { return adjust(1); }\n',
    })
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/One.cpp",)))
    payload = tidy.measure(corpus_obj, db, jobs=1)
    header_rows = [row for row in payload["findings"] if row["file"].endswith(".h")]
    ok = bool(header_rows)
    return ok, (f"project_filter={project_filter} findings={payload['summary']['findings']} "
                f"header_rows={len(header_rows)} failures={payload['failures'] or 'none'}")


def t_third_party_header_excluded() -> tuple:
    # A header outside src/ and tests/ must never enter the project baseline,
    # even when the path regex admits it: a vendor tree can legitimately live
    # in a directory named src, so no regex can do this job. The raw clang-tidy
    # run proves the vendor findings are emitted; tidy.measure must drop them
    # through its realpath post-filter, which is what keeps third-party noise
    # out of the baseline without hiding project headers.
    root = temp_repo({
        ".clang-tidy": ("---\nChecks: >-\n  -*,\n  readability-inconsistent-declaration-parameter-name,\n"
                        "HeaderFilterRegex: '(^|/)(src|tests)/'\n"
                        "# tier: M  readability-*\n"),
        "src/Shared.h": "int adjust(int width);\nint adjust(int height);\n",
        "vendor/Vendor.h": "int vendorAdjust(int width);\nint vendorAdjust(int height);\n",
        "deps/src/Dep.h": "int depAdjust(int width);\nint depAdjust(int height);\n",
        "src/One.cpp": ('#include "Shared.h"\n#include "../vendor/Vendor.h"\n'
                        '#include "../deps/src/Dep.h"\n'
                        "int main() { return adjust(1) + vendorAdjust(2) + depAdjust(3); }\n"),
    })
    absolute = os.path.join(root, "src/One.cpp")
    raw = subprocess.run(["clang-tidy", "-quiet", "-config-file",
                          os.path.join(root, ".clang-tidy"), absolute, "--",
                          CLANG, "-std=c++20", "-c", absolute, "-o", absolute + ".o"],
                         capture_output=True, text=True, timeout=120, check=False)
    raw_text = raw.stdout + raw.stderr
    raw_vendor = [path for path in ("vendor/Vendor.h", "deps/src/Dep.h")
                  if path in raw_text]
    if not raw_vendor:
        return False, f"fixture produced no third-party finding to exclude: {raw_text[:200]}"
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/One.cpp",)))
    payload = tidy.measure(corpus_obj, db, jobs=1)
    files = sorted({row["file"] for row in payload["findings"]})
    leaked = [path for path in files if not path.startswith(("src/", "tests/"))]
    ok = not leaked and any(path.endswith(".h") for path in files)
    return ok, f"raw_third_party={raw_vendor} reported={files} leaked={leaked}"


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


def compile_db_with_includes(root: str, entries: tuple) -> str:
    """Compile database with per-translation-unit include directories.

    :func:`compile_db` gives every unit the same command line, which cannot
    reproduce B1-F006: the defect is that a header's own includes resolve only
    from a consumer's context, so the fixture needs one unit with the include
    directory and one without it.
    """
    directory = os.path.join(root, "build-audit")
    os.makedirs(directory, exist_ok=True)
    rows = []
    for relative, flags in entries:
        absolute = os.path.join(root, relative)
        joined = " ".join(flags)
        rows.append({"directory": root, "file": absolute,
                     "command": f"{CLANG} -std=c++20 {joined} -c {absolute} -o {absolute}.o"})
    path = os.path.join(directory, "compile_commands.json")
    Path(path).write_text(json.dumps(rows), encoding="utf-8")
    return path


def t_header_measured_through_consuming_context() -> tuple:
    """B1-F006: a header is parsed with the flags of a unit that includes it.

    ``src/QtLike.h`` includes ``Support.h``, which only the consumer's include
    path can find. The old rule parsed every header with the flags of the first
    production unit that had a compile-database entry, so this header resolved
    nothing, produced no records and was reported as unmeasured with no
    explanation. The context is now searched for: a direct includer with an
    entry is used, and a header included only by headers is resolved through
    the inclusion chain, which is reported so the choice is auditable.

    ``src/Orphan.h`` has no consumer in the corpus and must stay in
    ``unmeasured_files``: the fix explains coverage, it never hides a file.
    """
    root = temp_repo({
        "src/APlain.cpp": "int plainValue() { return 1; }\n",
        "src/BConsumer.cpp": '#include "QtLike.h"\nint consumerValue() { return supportValue(); }\n',
        "src/QtLike.h": '#include "Support.h"\nclass QtLike { public: int value() const '
                        "{ return supportValue(); } };\n",
        "src/qtstub/Support.h": "int supportValue();\n",
        "src/Orphan.h": "int orphanValue();\n",
    })
    db_path = compile_db_with_includes(
        root, (("src/APlain.cpp", ()),
               ("src/BConsumer.cpp", (f"-I {os.path.join(root, 'src/qtstub')}",))))
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(db_path)
    measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    contexts = {row["file"]: row for row in measured["header_contexts"]}
    classes = sorted(record.identity for record in measured["classes"])
    direct = contexts.get("src/QtLike.h", {})
    transitive = contexts.get("src/qtstub/Support.h", {})
    ok = (direct.get("context") == "src/BConsumer.cpp"
          and direct.get("via") == ["src/BConsumer.cpp"]
          and transitive.get("context") == "src/BConsumer.cpp"
          and transitive.get("via") == ["src/QtLike.h", "src/BConsumer.cpp"]
          and any("src/QtLike.h" in identity and "QtLike" in identity
                  for identity in classes)
          and measured["declaration_only_files"] == ["src/qtstub/Support.h"]
          and measured["unmeasured_files"] == ["src/Orphan.h"]
          and measured["parse_diagnostics"] == []
          and measured["failures"] == [])
    return ok, (f"direct={direct.get('context')} via={transitive.get('via')} "
                f"classes={len(classes)} declaration_only={measured['declaration_only_files']} "
                f"unmeasured={measured['unmeasured_files']}")


def t_header_without_context_reports_diagnostics() -> tuple:
    """Negative control for the fix above: the gap is real and it is reported.

    With the consumer removed from the corpus, ``src/QtLike.h`` has no context
    that can resolve its includes, so the parse emits a diagnostic. libclang
    still recovers enough to record the class, which is exactly why the old
    engine could not see the hole from the record counts alone: the diagnostic
    is the evidence, and it must be reported. ``src/qtstub/Support.h`` is the
    other half of the control - it parses cleanly, produces no records and has
    no consumer, so it must stay in ``unmeasured_files`` rather than be excused
    as declaration-only. Otherwise the new classification would be a way to
    hide measurement holes instead of a way to explain them.
    """
    root = temp_repo({
        "src/APlain.cpp": "int plainValue() { return 1; }\n",
        "src/BConsumer.cpp": '#include "QtLike.h"\nint consumerValue() { return supportValue(); }\n',
        "src/QtLike.h": '#include "Support.h"\nclass QtLike { public: int value() const '
                        "{ return supportValue(); } };\n",
        "src/qtstub/Support.h": "int supportValue();\n",
    })
    manifest = os.path.join(root, "corpus-manifest.txt")
    Path(manifest).write_text("src/APlain.cpp\nsrc/QtLike.h\nsrc/qtstub/Support.h\n",
                              encoding="utf-8")
    db_path = compile_db_with_includes(
        root, (("src/APlain.cpp", ()),
               ("src/BConsumer.cpp", (f"-I {os.path.join(root, 'src/qtstub')}",))))
    os.environ[corpus.CORPUS_MANIFEST_ENV] = manifest
    try:
        corpus_obj = corpus.build_corpus(root)
        db = corpus.read_compile_db(db_path)
        measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    finally:
        os.environ.pop(corpus.CORPUS_MANIFEST_ENV, None)
    contexts = {row["file"]: row for row in measured["header_contexts"]}
    diagnostics = {row["file"]: row for row in measured["parse_diagnostics"]}
    ok = (contexts.get("src/QtLike.h", {}).get("context") is None
          and contexts.get("src/qtstub/Support.h", {}).get("context") is None
          and measured["declaration_only_files"] == []
          and measured["unmeasured_files"] == ["src/qtstub/Support.h"]
          and "file not found" in diagnostics.get("src/QtLike.h", {}).get("first", "")
          and diagnostics["src/QtLike.h"]["errors"] >= 1)
    return ok, (f"unmeasured={measured['unmeasured_files']} "
                f"declaration_only={measured['declaration_only_files']} "
                f"diagnostics={diagnostics.get('src/QtLike.h', {}).get('first', 'none')[:72]}")


def t_header_main_file_artifact_is_not_a_measurement_hole() -> tuple:
    """The include-guard diagnostic must not read as a measurement hole.

    A header is measured by parsing it as the main translation unit with the
    flags of a unit that includes it. clang reports ``#pragma once in main
    file`` for every such header: the signal comes from the measurement method,
    not from the file, so treating it as evidence of a hole would put the
    whole header corpus back into ``unmeasured_files`` - the exact failure
    mode B1-F006 was. ``src/Guarded.h`` declares one function and defines
    nothing, so with a real consuming context it must land in
    ``declaration_only_files`` with no ``parse_diagnostics`` row. Remove the
    artifact rule and this leg fails on both counts.
    """
    root = temp_repo({
        "src/APlain.cpp": "int plainValue() { return 1; }\n",
        "src/BConsumer.cpp": '#include "Guarded.h"\nint consumerValue() { return 1; }\n',
        "src/Guarded.h": '#pragma once\nint guardedValue();\n',
    })
    db_path = compile_db_with_includes(
        root, (("src/APlain.cpp", ()),
               ("src/BConsumer.cpp", ())))
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(db_path)
    measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    contexts = {row["file"]: row for row in measured["header_contexts"]}
    ok = ("#pragma once" in Path(os.path.join(root, "src/Guarded.h")).read_text(encoding="utf-8")
          and contexts.get("src/Guarded.h", {}).get("context") == "src/BConsumer.cpp"
          and measured["declaration_only_files"] == ["src/Guarded.h"]
          and measured["parse_diagnostics"] == []
          and measured["unmeasured_files"] == [])
    return ok, (f"declaration_only={measured['declaration_only_files']} "
                f"unmeasured={measured['unmeasured_files']} "
                f"diagnostics={measured['parse_diagnostics']}")


def t_header_reference_context_prefers_first_includer() -> tuple:
    """B1-F006 follow-up: the context search stops at the first includer.

    ``src/Shared.h`` is included by two headers, each pulled in by a unit with
    a compile-database entry, and only the alphabetically first unit defines
    ``OD_ENABLE_API``, the guard around the header's only class. The search
    used to keep scanning a level after finding a match, so the last unit in
    sorted order won and the header was parsed with flags that hid its
    declaration: the class vanished from the metrics and the header was filed
    under ``declaration_only_files``, which is how a measurement hole gets
    excused rather than seen. Two intermediate headers are needed because the
    overwrite happens between frontier nodes at the same depth, not between
    the consumers of one file. The search now stops at the first match, so
    ``src/AA.cpp`` supplies the flags and the class is measured.
    """
    root = temp_repo({
        "src/AA.cpp": '#include "MidA.h"\nint aValue() { return 1; }\n',
        "src/ZB.cpp": '#include "MidZ.h"\nint zValue() { return 2; }\n',
        "src/MidA.h": '#include "Shared.h"\n',
        "src/MidZ.h": '#include "Shared.h"\n',
        "src/Shared.h": '#ifdef OD_ENABLE_API\nclass Shared { public: int value() const '
                        '{ return 1; } };\n#endif\n',
    })
    db_path = compile_db_with_includes(
        root, (("src/AA.cpp", ("-D OD_ENABLE_API",)),
               ("src/ZB.cpp", ())))
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(db_path)
    measured = metrics.measure_corpus(corpus_obj, db, workers=1)
    contexts = {row["file"]: row for row in measured["header_contexts"]}
    classes = sorted(record.identity for record in measured["classes"])
    direct = contexts.get("src/Shared.h", {})
    ok = (direct.get("context") == "src/AA.cpp"
          and direct.get("via") == ["src/MidA.h", "src/AA.cpp"]
          and any("src/Shared.h" in identity and "Shared" in identity
                  for identity in classes)
          and measured["declaration_only_files"] == ["src/MidA.h", "src/MidZ.h"]
          and measured["unmeasured_files"] == []
          and measured["parse_diagnostics"] == [])
    return ok, (f"context={direct.get('context')} via={direct.get('via')} "
                f"classes={len(classes)} declaration_only={measured['declaration_only_files']} "
                f"unmeasured={measured['unmeasured_files']}")


def _failing_measure(payload):
    """Module-level worker body for :func:`t_worker_failure_falls_back`.

    It must be importable by name: spawn and forkserver start methods pickle the
    worker function by qualified name, so a local closure cannot reach a worker.
    """
    if payload[1] == "src/Bad.cpp":
        raise MemoryError("simulated worker death")
    return (payload[1], [], [], "")


def t_worker_entrypoint_guard() -> tuple:
    """B1-F011: an unguarded entry point must fail fast, not recurse.

    A script that starts a worker pool at import time makes a spawn or forkserver
    child re-import it and start another pool. Observed consequence: 9 h 39 min
    of CPU and 1.5 GB of stderr. Two things are proven here: the engine's own
    entry-point check refuses, and an end-to-end unguarded run stays bounded and
    still measures every file. On start methods that re-import the entry point
    (`spawn`, `forkserver`) the pool failure is recorded and the serial fallback
    is used; on `fork` the pool works, so the assertion on the failure count is
    start-method aware rather than host-specific.
    """
    root = temp_repo({"src/A.cpp": "int main() { int v = 1; if (v) { return 1; } return 0; }\n"})
    db_path = compile_db(root, ("src/A.cpp",))
    tool_dir = os.path.dirname(os.path.abspath(__file__))
    script = os.path.join(root, "unguarded.py")
    Path(script).write_text(
        "import sys, types\n"
        f"sys.path.insert(0, {tool_dir!r})\n"
        "import corpus, metrics\n"
        "saved = sys.modules['__main__']\n"
        "fake = types.ModuleType('__main__'); fake.__name__ = '__mp_main__'\n"
        "sys.modules['__main__'] = fake\n"
        "try:\n"
        "    metrics._assert_safe_worker_entrypoint()\n"
        "    print('guard_refused=False')\n"
        "except RuntimeError as exc:\n"
        "    print('guard_refused=True', 'unsafe multiprocessing entry point' in str(exc))\n"
        "finally:\n"
        "    sys.modules['__main__'] = saved\n"
        f"root = {root!r}\n"
        "c = corpus.build_corpus(root)\n"
        f"db = corpus.read_compile_db({db_path!r})\n"
        "m = metrics.measure_corpus(c, db, workers=2)\n"
        "print('measured', __name__, len(m['functions']), len(m['worker_failures']))\n", encoding="utf-8")
    started = time.monotonic()
    proc = subprocess.run([sys.executable, script], capture_output=True, text=True,
                          timeout=300)
    elapsed = time.monotonic() - started
    output = proc.stdout + proc.stderr
    measured = [line for line in proc.stdout.splitlines()
                if line.startswith("measured __main__")]
    failures = int(measured[0].split()[3]) if measured else -1
    # The worker-failure count is start-method dependent, and that difference is
    # expected rather than a defect: `fork` does not re-import `__main__` in the
    # child, so an unguarded pool succeeds there and records no failure, while
    # `spawn` and `forkserver` re-import it, the engine's entry-point check
    # kills the worker and the parent records the failure before falling back
    # to serial measurement. The boundedness assertions hold on every method.
    start_method = multiprocessing.get_start_method()
    expected_failures = 1 if start_method in ("spawn", "forkserver") else 0
    ok = ("guard_refused=True True" in proc.stdout
          and len(measured) == 1
          and measured[0].split()[2] == "1"
          and failures >= expected_failures
          and elapsed < 120.0
          and len(output) < 262144)
    return ok, (f"start_method={start_method} worker_failures={failures} "
                f"expected_min={expected_failures} seconds={elapsed:.1f} "
                f"output_bytes={len(output)}")


def t_parallel_matches_serial() -> tuple:
    """One worker and several workers must produce identical records.

    Worker dispatch must not change any record: the corpus order and the stable
    function identities are rebuilt in the parent, and the signature must be a
    real type string rather than a bound-method repr, which embeds a memory
    address and made identities differ between processes (B1-F012).
    """
    root = temp_repo({"src/A.cpp": "int main() { int v = 1; if (v) { return 1; } return 0; }\n",
                      "src/B.cpp": "int other() { for (int i = 0; i < 3; ++i) { if (i) { return i; } } return 0; }\n",
                      "src/C.cpp": "int third() { return 3; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp", "src/B.cpp", "src/C.cpp")))
    serial = metrics.measure_corpus(corpus_obj, db, workers=1)
    parallel = metrics.measure_corpus(corpus_obj, db, workers=3)
    second = metrics.measure_corpus(corpus_obj, db, workers=2)
    same_functions = ([record.identity for record in parallel["functions"]]
                      == [record.identity for record in serial["functions"]])
    same_classes = ([record.identity for record in parallel["classes"]]
                    == [record.identity for record in serial["classes"]])
    stable_second = ([record.identity for record in second["functions"]]
                     == [record.identity for record in serial["functions"]])
    address_free = all("bound method" not in record.signature and "0x" not in record.identity
                       for record in parallel["functions"])
    ok = (same_functions and same_classes and stable_second and address_free
          and parallel["worker_failures"] == []
          and len(parallel["functions"]) == 3)
    return ok, (f"functions={len(parallel['functions'])} identical={same_functions} "
                f"stable={stable_second} address_free={address_free} "
                f"worker_failures={len(parallel['worker_failures'])}")


def t_worker_failure_falls_back() -> tuple:
    """A worker that dies must not lose files or loop: the rest is measured in
    the parent and the failure is recorded in the report."""
    root = temp_repo({"src/A.cpp": "int main() { return 0; }\n",
                      "src/Bad.cpp": "int bad() { return 1; }\n",
                      "src/C.cpp": "int third() { return 3; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/A.cpp", "src/Bad.cpp", "src/C.cpp")))
    payloads = [(root, relative, os.path.join(root, relative), [], root)
                for relative in corpus_obj.measured]
    results, failures = metrics._measure_parallel(payloads, 2, measure_fn=_failing_measure)
    covered = sorted(result[0] for result in results)
    reported = [result[0] for result in results if result[3]]
    ok = (covered == sorted(corpus_obj.measured)
          and len(failures) == 1
          and reported == ["src/Bad.cpp"]
          and "MemoryError" in failures[0])
    return ok, (f"covered={len(covered)} failures={len(failures)} "
                f"reported={reported or 'none'}")


def _quiet_measure(payload):
    """Module-level worker body for :func:`t_worker_stderr_logs_removed`.

    Succeeds for every payload, so the pool loop takes its clean exit path.
    Importable by name for the spawn and forkserver start methods.
    """
    return (payload[1], [], [], "")


def t_worker_stderr_logs_removed() -> tuple:
    """B1-F011: the bounded worker stderr log must not survive the run.

    The incident grew a log to 1.5 GB. The engine redirects worker stderr to
    one file per pool and reports only a 1 KB excerpt, so that file must be
    removed on every exit path: clean completion and the non-retryable worker
    failure that leaves the pool loop early.
    """
    root = temp_repo({"src/A.cpp": "int main() { return 0; }\n",
                      "src/Bad.cpp": "int bad() { return 1; }\n"})
    corpus_obj = corpus.build_corpus(root)
    payloads = [(root, relative, os.path.join(root, relative), [], root)
                for relative in corpus_obj.measured]
    with tempfile.TemporaryDirectory(prefix="od-quality-tmp-") as scratch:
        original = tempfile.gettempdir
        tempfile.gettempdir = lambda: scratch
        try:
            clean = metrics._measure_parallel(payloads, 2, measure_fn=_quiet_measure)
            failing = metrics._measure_parallel(payloads, 2, measure_fn=_failing_measure)
        finally:
            tempfile.gettempdir = original
        leftovers = sorted(name for name in os.listdir(scratch)
                           if name.startswith("od-quality-workers-"))
    ok = (leftovers == [] and clean[1] == [] and len(failing[1]) == 1
          and "MemoryError" in failing[1][0])
    return ok, (f"leftover_logs={len(leftovers)} clean_failures={len(clean[1])} "
                f"failure_recorded={failing[1] != []}")


def t_identity_stability() -> tuple:
    """Function identities must be stable across runs and across workers, and
    must distinguish overloads. The A3 methodology stringified a bound method,
    so every identity embedded a memory address (B1-F012); a signature read that
    silently returns the empty string is the mirror-image defect, because then
    every function of a file collapses onto one identity."""
    root = temp_repo({"src/IdentityProbe.cpp":
                      "int value(int a) { return a; }\n"
                      "int value(double a) { return 1; }\n"
                      "int value(int a, int b) { return a + b; }\n"})
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db(root, ("src/IdentityProbe.cpp",)))
    serial = metrics.measure_corpus(corpus_obj, db, workers=1)["functions"]
    parallel = metrics.measure_corpus(corpus_obj, db, workers=2)["functions"]
    identities = sorted(record.identity for record in serial)
    empty_hash = metrics._signature_hash("")
    distinct = len(set(identities)) == len(identities) == 3
    stable = identities == sorted(record.identity for record in parallel)
    clean = not any(empty_hash in identity or "0x" in identity for identity in identities)
    ok = distinct and stable and clean
    return ok, (f"identities={len(identities)} distinct={distinct} "
                f"stable={stable} no_address_or_empty={clean}")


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


def _workflow_problems(workflow_dir: Path) -> list:
    """Structural problems in the CI workflow files. Text-level guard, not a
    schema validator: PyYAML is not a dependency of this toolchain and it
    accepted the invalid root-level `timeout-minutes` key without complaint."""
    problems = []
    for path in sorted(workflow_dir.glob("*.yml")):
        text = path.read_text(encoding="utf-8")
        for number, line in enumerate(text.splitlines(), start=1):
            if line.startswith("timeout-minutes:"):
                problems.append(f"{path.name}:{number} timeout-minutes at the workflow root")
        if "git diff --name-only" in text and not any(
                line.strip().startswith("fetch-depth: 0") for line in text.splitlines()):
            problems.append(f"{path.name} diffs against a merge base without fetch-depth: 0")
        if path.name in ("quality.yml", "sanitizer.yml"):
            if not any(line.startswith("    timeout-minutes:") for line in text.splitlines()):
                problems.append(f"{path.name} has no job-level timeout-minutes")
    return problems


def t_workflow_guards() -> tuple:
    """The CI workflows must not repeat the two structural mistakes B1 found
    only by pushing them. A root-level `timeout-minutes` key is not valid
    workflow syntax: the run fails with zero jobs and no log (B1-F015). A
    workflow that diffs against a merge base needs `fetch-depth: 0`, because
    the default shallow checkout does not contain the base commit, and the
    gate then analyses nothing while exiting 0 (B1-F017). An empty workflow
    directory is a failure, not a clean result: a leg that inspects nothing
    proves nothing."""
    repo = Path(__file__).resolve().parents[2]
    workflow_dir = repo / ".github/workflows"
    found = sorted(workflow_dir.glob("*.yml"))
    problems = _workflow_problems(workflow_dir)
    owned = [path.name for path in found if path.name in ("quality.yml", "sanitizer.yml")]
    if not found:
        problems.append("no workflow files found: the guard inspected nothing")
    if len(owned) != 2:
        problems.append(f"expected quality.yml and sanitizer.yml, found {owned}")
    return not problems, f"workflows={len(found)} problems={problems or 'none'}"


def t_workflow_guard_detects() -> tuple:
    """The guard above must actually fire on the two shapes it is meant to
    catch, otherwise it is a comment rather than a control."""
    root = temp_repo({".github/workflows/quality.yml":
                      "timeout-minutes: 90\njobs:\n  quality:\n    steps:\n"
                      "      - run: git diff --name-only \"$base\" HEAD -- 'src/*'\n"})
    problems = _workflow_problems(Path(root) / ".github/workflows")
    ok = (len(problems) == 3
          and any("workflow root" in p for p in problems)
          and any("fetch-depth" in p for p in problems)
          and any("job-level" in p for p in problems))
    return ok, f"problems={len(problems)}"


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
    ("tolerance relaxation detected", t_tolerance_relaxation_detected),
    ("tolerance literal deletion detected", t_tolerance_literal_deletion_detected),
    ("tolerance replacement outside detector detected",
     t_tolerance_replacement_outside_detector_detected),
    ("tolerance replaced by named constant detected",
     t_tolerance_replaced_by_named_constant_detected),
    ("tolerance comment edit not a finding", t_tolerance_comment_edit_not_a_finding),
    ("refusal message edit not a finding", t_refusal_message_edit_not_a_finding),
    ("test tolerance change detected", t_test_tolerance_change_detected),
    ("test tolerance removal detected", t_test_tolerance_removal_detected),
    ("new test tolerance informational", t_new_test_tolerance_informational),
    ("test tolerance line shift not a finding", t_test_tolerance_line_shift_not_a_finding),
    ("pre-Q1 protected-path baseline refused", t_pre_q1_protected_path_baseline_refused),
    ("unrelated protection categories preserved", t_unrelated_protection_categories_preserved),
    ("tolerance spellings detected", t_tolerance_spellings_detected),
    ("tolerance near-miss numbers excluded", t_tolerance_near_miss_numbers_excluded),
    ("block comment tolerance suppressed", t_block_comment_suppressed),
    ("escaped quote tolerance suppressed", t_escaped_quote_suppressed),
    ("character literal suppressed", t_character_literal_suppressed),
    ("raw string tolerance suppressed", t_raw_string_suppressed),
    ("decimal digit separators scanned", t_decimal_digit_separators_scanned),
    ("hexadecimal digit separators scanned", t_hexadecimal_digit_separators_scanned),
    ("character literals with numbers scanned", t_character_literals_with_numbers_scanned),
    ("empty line comments end at newline", t_empty_line_comments_end_at_newline),
    ("multiline masking preserved", t_multiline_masking_preserved),
    ("OCCT tolerance API detected", t_occt_tolerance_api_detected),
    ("tolerance detector splits corpus", t_tolerance_detector_corpus_probe),
    ("duplicate protected row removal detected", t_duplicate_protected_row_removal_detected),
    ("complexity increase is informational", t_complexity_informational),
    ("historical findings do not block", t_historical_does_not_block),
    ("failed measurement is not clean", t_measurement_failure_not_clean),
    ("zero-record corpus file is reported", t_zero_record_file_visible),
    ("new correctness warning detected", t_warning_detected),
    ("toolchain mismatch downgrades cross-version findings", t_version_guard),
    ("new clang-tidy finding detected", t_tidy_detected),
    ("analysis failure is not a clean report", t_analysis_failure_not_clean),
    ("baseline-known analysis failure stays visible", t_known_failure_stays_visible),
    ("historical finding in a touched file does not block", t_historical_finding_in_touched_file),
    ("scoped clang-tidy run is a subset of the baseline", t_scoped_signature_subset_is_historical),
    ("new message at a known clang-tidy signature is new debt", t_new_message_at_known_signature),
    ("project header filter reports project headers", t_project_header_filter_reports_headers),
    ("third-party header findings stay out of the baseline", t_third_party_header_excluded),
    ("missing tools produce actionable errors", t_missing_tools_actionable),
    ("repeated measurement is identical", t_deterministic),
    ("documentation-only change is clean", t_documentation_only_change),
    ("cross-file duplication detected", t_duplication_detected),
    ("formatting deviation measured", t_formatting_deviation),
    ("header context footprint measured", t_header_footprint_measured),
    ("header measured through its consuming context",
     t_header_measured_through_consuming_context),
    ("header without a context reports its diagnostics",
     t_header_without_context_reports_diagnostics),
    ("include-guard artifact is not a measurement hole",
     t_header_main_file_artifact_is_not_a_measurement_hole),
    ("header context search stops at the first includer",
     t_header_reference_context_prefers_first_includer),
    ("certification index is idempotent", t_certify_index_idempotent),
    ("corpus manifest defines the corpus", t_corpus_manifest),
    ("unguarded multiprocessing entry point fails fast", t_worker_entrypoint_guard),
    ("parallel measurement matches serial", t_parallel_matches_serial),
    ("worker failure falls back without losing files", t_worker_failure_falls_back),
    ("worker stderr logs are removed after the run", t_worker_stderr_logs_removed),
    ("function identities are stable and distinct", t_identity_stability),
    ("CI workflow structure is valid", t_workflow_guards),
    ("workflow guard fires on the shapes it catches", t_workflow_guard_detects),
)
