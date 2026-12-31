"""Architecture boundary and protected-path checks for the quality engine.

Layer classification is the approved A2 classification from
docs/ARCHITECTURE_AUDIT.md section 4: L5 UI shell (17), L4 command/session
(24), L3 document model (3), L2 kernel adapter (17), L1 geometry kernels
(49 = the remainder of ``src/``). It is encoded here explicitly rather than
inferred from file names, so a file that moves layer is a visible change.

Two families of checks:

* boundary direction - an include edge that points from a lower layer to a
  higher layer. The 21 L4 -> L5 edges through ``CadViewport.h`` are the
  documented coupling from A2 finding A2-F002; they are recorded in the baseline
  and only *new* edges are findings. ``CadViewport::`` member-definition files
  are classified as L4 command-layer files, never as independent consumers.
* protected paths - geometric tolerances, certification gates, validity
  requirements and atomic-refusal boundaries. Every occurrence is recorded with
  a content hash so a change to any of them is visible to the gate and to a
  reviewer. Text scanning cannot prove geometric correctness; it makes the
  change reviewable, which is the approved scope (T2).

Protected-path detector revision 2 (package B3-Q1.2a, docs/REFACTORING_PLAN.md
section 20.2) splits tolerances into three categories - executable code under
``src/``, executable code under ``tests/`` and prose - and scans all three
through ``code_only``, which blanks comments, string and raw-string bodies and
character literals first. A tolerance named in a comment is therefore never
counted as executable code, and a tolerance in code is never counted as prose.
The remaining categories keep their raw-line matching and their
``sha1(line.strip())`` hashing unchanged, so their committed inventories stay
row for row identical. ``PROTECTED_PATH_DETECTOR`` records the revision so the
gate can refuse to compare a revision-1 inventory against a revision-2 one.
"""

from __future__ import annotations

import hashlib
import os
import re
from collections import defaultdict

LAYERS = {
    "L5": (
        "src/main.cpp",
        "src/MainWindow.h", "src/MainWindow.cpp",
        "src/CadViewport.h", "src/CadViewport.cpp",
        "src/CommandPanelPositioner.h", "src/CommandPanelPositioner.cpp",
        "src/CommandPanelOverlay.h", "src/CommandPanelOverlay.cpp",
        "src/ConstructionPanel.h", "src/ConstructionPanel.cpp",
        "src/SketchDrawingPanel.h", "src/SketchDrawingPanel.cpp",
        "src/SketchConstructionPanel.h", "src/SketchConstructionPanel.cpp",
        "src/SketchOverdrawPanel.h", "src/SketchOverdrawPanel.cpp",
        "src/SketchProjectionPanel.h", "src/SketchProjectionPanel.cpp",
    ),
    "L4": (
        "src/CommandLineEdit.h",
        "src/BooleanOperations.cpp", "src/ConstructionTools.cpp", "src/DebugExport.cpp",
        "src/DeleteFace.cpp", "src/EdgeBlendOperations.cpp", "src/FaceOperations.cpp",
        "src/ModelingErrors.cpp", "src/MoveFace.cpp", "src/ReferencePicking.cpp",
        "src/SelectionContext.cpp", "src/SketchTools.cpp", "src/SketchCurveEditor.cpp",
        "src/SketchDrawing.cpp", "src/SketchEllipseDrawing.cpp", "src/SketchExtendTools.cpp",
        "src/SketchTrimTools.cpp", "src/SketchOverdrawTools.cpp", "src/SketchConstructionTools.cpp",
        "src/SketchProjectionTools.cpp", "src/SketchProfileExtrusionTools.cpp",
        "src/SketchProfileRevolutionTools.cpp", "src/ModelingOperation.h",
        "src/EdgeBlendValidation.h", "src/ProfileSweepSelection.h",
    ),
    "L3": ("src/NativeDocument.h", "src/NativeDocument.cpp", "src/PartPresentation.h"),
    "L2": (
        "src/BRepReconstruction.h", "src/BRepReconstruction.cpp",
        "src/BRepTopology.h", "src/BRepTopology.cpp",
        "src/BRepCertification.h", "src/BRepCertification.cpp",
        "src/BRepMeasurement.h", "src/BRepMeasurement.cpp", "src/BRepMeasurementPrivate.h",
        "src/BRepInvariantSupport.cpp", "src/BRepInvariantExtrusion.cpp",
        "src/BRepTiming.h", "src/BRepProvisional.h", "src/BRepProvisionalNegotiation.h",
        "src/BRepProvisionalProviders.h", "src/BRepSweepClearance.h",
        "src/BRepSweepConstruction.h",
    ),
}

RANK = {"L1": 1, "L2": 2, "L3": 3, "L4": 4, "L5": 5}

# The audit's Qt-free kernel probe (docs/ARCHITECTURE_AUDIT.md section 2).
QT_UI_INCLUDE = re.compile(
    r'#\s*include\s*[<"](Q(Widget|PushButton|ComboBox|Label|Menu|MessageBox|MainWindow|'
    r'Toolbar|Frame|LineEdit|CheckBox|Slider|Application|Painter|Image|Cursor|Event|'
    r'Vector|Point|Rect|String|List|Map|Vector)|Qt(Core|Gui|Widgets|Test)/)', re.M)

# --- tolerance detector (protected-path detector revision 2) ----------------
# A negative exponent is the discriminator: 1.e9, 1.e7, 1.e100, 1.e300, 1e6,
# 1e+8, 1.5, 0.5 and 100 are ordinary numbers, not tolerances, and must stay
# out of the inventory. Word boundaries cannot be used: the leading-dot spelling
# ``.5e-6`` starts on a non-word character, so ``\b`` would refuse it. The
# boundaries are explicit lookarounds rejecting identifier characters and digit
# separators on either side, which is what keeps ``x1.e-8`` and ``1.e-8x``
# unmatched.
_DIGITS = r"[0-9](?:[0-9'])*"
_MANT = rf"(?:{_DIGITS}\.(?:{_DIGITS})?|\.{_DIGITS}|{_DIGITS})"
_FLOAT = rf"{_MANT}[eE]-[0-9]+[fFlL]?"
_HEX = rf"0[xX][0-9a-fA-F](?:[0-9a-fA-F'])*(?:\.(?:[0-9a-fA-F']+))?[pP]-[0-9]+[fFlL]?"
_SMALL = r"0?\.[0]{5,}[0-9]*"
TOLERANCE_LITERAL = re.compile(rf"(?<![\w.'])(?:{_FLOAT}|{_HEX}|{_SMALL})(?![\w'])")
TOLERANCE_API = re.compile(
    r"\bPrecision::(?:Confusion|Intersection|Approximation|Angular|"
    r"PConfusion|PIntersection|PApproximation)\b"
    r"|\b(?:BRep_Tool|Shape|GFTol|BRepGUtil)::Tolerance\b"
    r"|\bTolerance(?:Angular|Linear)\b|\bSetTolerance\s*\(")
# Precision::IsInfinite is deliberately not a tolerance: it is an infinity guard
# and would need its own numeric_guard category, which is out of scope here.
TOLERANCE = re.compile(rf"(?:{TOLERANCE_LITERAL.pattern}|{TOLERANCE_API.pattern})")

PROTECTED = {
    # Scanned through code_only() with the TOLERANCE detector above; see
    # TOLERANCE_SCANS for the corpus and the masked remainder each uses.
    "geometric_tolerance": TOLERANCE,
    "test_tolerance": TOLERANCE,
    "tolerance_prose": TOLERANCE,
    # Unchanged from detector revision 1: raw-line matching over production,
    # hashed with sha1(line.strip()).
    "certification_gate": re.compile(r"\bBRepCertification|areValidAndClosedShells|"
                                     r"\bCertif(y|ication)\b|\bIsShellValid\b"),
    "validity_requirement": re.compile(r"\bIsValid\(\)|\bBRep_IsAvailable\b|"
                                       r"\bShapeType\(\)\s*==\s*TopAbs_(SHELL|SOLID|FACE)"),
    "atomic_refusal": re.compile(r"\bthrow\s+std::invalid_argument|"
                                 r"\bthrow\s+Standard_(ConstructionError|DomainError)|"
                                 r"\bModelingError\b"),
    "kernel_safety": re.compile(r"\bSetSafeInputMode\b|\bSetDeflection\b|\bBRepMesh_IncrementalMesh\b"),
}

# category -> (corpus attributes to scan, remainder to scan). ``code`` is the
# masked code remainder of a line, ``prose`` is exactly what the mask blanked.
TOLERANCE_SCANS = {
    "geometric_tolerance": (("production",), "code"),
    "test_tolerance": (("tests",), "code"),
    "tolerance_prose": (("production", "tests"), "prose"),
}

PROTECTED_PATH_DETECTOR = 2

# Consume preprocessing-number tokens before looking for quoted bodies. Their
# apostrophes separate digits (including hex letters), never character literals.
# The left boundary keeps the 8 in a u8'a' character literal out of this path.
# This is lexical masking only; TOLERANCE still decides which numbers to protect.
_CPP_NUMBER = re.compile(
    r"(?<![\w.])(?:[0-9]|\.[0-9])(?:[eEpP][+-]|[a-zA-Z0-9_.]|'[a-zA-Z0-9_])*")


def layer_of(path: str) -> str:
    """Approved layer for a production file; L1 is the remainder of ``src/``."""
    for layer, members in LAYERS.items():
        if path in members:
            return layer
    return "L1"


def _row_layer(path: str) -> str:
    """Layer recorded on a protected-path row; tests are not a build layer."""
    return "test" if path.startswith("tests/") else layer_of(path)


def _scan_quoted(line: str, start: int, quote: str) -> tuple[int, bool]:
    """Scan a quoted body beginning at *start*; return (end, closed_on_line).

    A backslash escapes the character after it, so an escaped quote does not
    end the body and an escaped backslash does not escape the following quote.
    """
    j, n = start, len(line)
    while j < n:
        if line[j] == "\\":
            j += 2
            continue
        if line[j] == quote:
            return j + 1, True
        j += 1
    return min(j, n), False


def code_only(text: str) -> list[str]:
    """The code of every physical line of *text*, one entry per line.

    Line comments, block comments, string and raw-string bodies and character
    literals are replaced by spaces of the same length, so the result aligns
    column for column with the source and the prose remainder is recoverable
    by difference. The state machine is deterministic: an unterminated block
    comment, string or raw string runs to the end of the input, and no input
    raises.
    """
    masked: list[str] = []
    state = "code"
    raw_delim = ""
    for line in text.splitlines():
        out: list[str] = []
        i, n = 0, len(line)
        while i < n:
            ch = line[i]
            nxt = line[i + 1] if i + 1 < n else ""
            if state == "code":
                if ch == "/" and nxt == "/":
                    # Mask the rest now, even when // is the end of the line.
                    # No line-comment state may survive a physical newline.
                    out.append(" " * (n - i))
                    i = n
                    continue
                if ch == "/" and nxt == "*":
                    out.append("  ")
                    i += 2
                    state = "block"
                    continue
                if ch == "R" and nxt == '"':
                    j = line.find("(", i + 2)
                    if j != -1:
                        raw_delim = line[i + 2:j]
                        out.append(" " * (j + 1 - i))
                        i = j + 1
                        state = "raw"
                        continue
                if ch in "0123456789" or (ch == "." and nxt and nxt in "0123456789"):
                    number = _CPP_NUMBER.match(line, i)
                    if number:
                        out.append(number.group())
                        i = number.end()
                        continue
                if ch in "\"'":
                    j, closed = _scan_quoted(line, i + 1, ch)
                    out.append(" " * (j - i))
                    i = j
                    state = "code" if closed else ("string" if ch == '"' else "char")
                    continue
                out.append(ch)
                i += 1
                continue
            if state == "block":
                j = line.find("*/", i)
                if j == -1:
                    out.append(" " * (n - i))
                    i = n
                else:
                    out.append(" " * (j + 2 - i))
                    i = j + 2
                    state = "code"
                continue
            if state == "string" or state == "char":
                quote = '"' if state == "string" else "'"
                j, closed = _scan_quoted(line, i, quote)
                out.append(" " * (j - i))
                i = j
                state = "code" if closed else state
                continue
            if state == "raw":
                closer = ")" + raw_delim + '"'
                j = line.find(closer, i)
                if j == -1:
                    out.append(" " * (n - i))
                    i = n
                else:
                    out.append(" " * (j + len(closer) - i))
                    i = j + len(closer)
                    state = "code"
                continue
        masked.append("".join(out))
    return masked


def prose_only(original: str, masked: str) -> str:
    """The comment/string remainder of a line: exactly what code_only blanked."""
    return "".join(
        char if (char != " " and blank == " ") else " "
        for char, blank in zip(original, masked)
    )


def _tolerance_hash(portion: str) -> str:
    """Hash the whitespace-collapsed remainder the row was detected in."""
    return hashlib.sha1(" ".join(portion.split()).encode("utf-8")).hexdigest()[:12]


def _tolerance_rows(corpus_obj, attributes, mode: str) -> list:
    """Inventory the tolerance rows of one category over the corpus parts.

    ``code`` rows carry ``kind`` literal or api (literal wins when a line holds
    both); ``prose`` rows carry kind prose. Neither ``layer`` nor ``kind`` is
    part of row identity, which stays (file, line, hash).
    """
    rows: list[dict] = []
    for attribute in attributes:
        for path in getattr(corpus_obj, attribute):
            text = open(f"{corpus_obj.repo_root}/{path}", encoding="utf-8",
                        errors="replace").read()
            source = text.splitlines()
            masked = code_only(text)
            for number, line in enumerate(source, start=1):
                code_part = masked[number - 1]
                portion = code_part if mode == "code" else prose_only(line, code_part)
                if not portion.strip():
                    continue
                if mode == "prose":
                    if not TOLERANCE.search(portion):
                        continue
                    kind = "prose"
                elif TOLERANCE_LITERAL.search(portion):
                    kind = "literal"
                elif TOLERANCE_API.search(portion):
                    kind = "api"
                else:
                    continue
                rows.append({"file": path, "line": number,
                             "hash": _tolerance_hash(portion),
                             "layer": _row_layer(path),
                             "kind": kind})
    rows.sort(key=lambda row: (row["file"], row["line"]))
    return rows


def measure(corpus_obj, graph: dict) -> dict:
    """Boundary findings and protected-path inventory."""
    edges = {tuple(edge) for edge in graph["edges"]}
    findings: list[dict] = []
    upward: list[dict] = []
    for source, target in sorted(edges):
        if not source.startswith("src/") or not target.startswith("src/"):
            continue
        lower, higher = layer_of(source), layer_of(target)
        if RANK[lower] < RANK[higher]:
            upward.append({"from": source, "to": target,
                           "from_layer": lower, "to_layer": higher})

    qt_free = []
    for path in corpus_obj.production:
        text = open(f"{corpus_obj.repo_root}/{path}", encoding="utf-8",
                    errors="replace").read()
        layer = layer_of(path)
        if QT_UI_INCLUDE.search(text) and RANK[layer] <= 3:
            qt_free.append({"file": path, "layer": layer,
                            "finding": "Qt UI include in a kernel/adapter/document layer file"})

    protected: dict[str, list] = {}
    for name, pattern in PROTECTED.items():
        if name in TOLERANCE_SCANS:
            rows = _tolerance_rows(corpus_obj, *TOLERANCE_SCANS[name])
            protected[name] = rows
            continue
        rows = []
        for path in corpus_obj.production:
            text = open(f"{corpus_obj.repo_root}/{path}", encoding="utf-8",
                        errors="replace").read()
            for number, line in enumerate(text.splitlines(), start=1):
                if pattern.search(line):
                    rows.append({"file": path, "line": number,
                                 "hash": hashlib.sha1(line.strip().encode("utf-8")).hexdigest()[:12]})
        rows.sort(key=lambda row: (row["file"], row["line"]))
        protected[name] = rows

    layer_counts = defaultdict(int)
    for path in corpus_obj.production:
        layer_counts[layer_of(path)] += 1

    return {
        "summary": {
            "layers": dict(sorted(layer_counts.items())),
            "approved_layer_sizes": {
                "L5": len(LAYERS["L5"]), "L4": len(LAYERS["L4"]),
                "L3": len(LAYERS["L3"]), "L2": len(LAYERS["L2"]),
            },
            "upward_edges": len(upward),
            "upward_edges_by_pair": _count_pairs(upward),
            "qt_ui_in_lower_layers": len(qt_free),
            "protected_occurrences": {
                name: len(rows) for name, rows in protected.items()},
            "protected_path_detector": PROTECTED_PATH_DETECTOR,
        },
        "findings": findings + qt_free,
        "upward_edges": upward,
        "protected_paths": protected,
        "protected_path_detector": PROTECTED_PATH_DETECTOR,
    }


def _count_pairs(rows: list) -> dict:
    counts: dict[str, int] = defaultdict(int)
    for row in rows:
        counts[f"{row['from_layer']}->{row['to_layer']}"] += 1
    return dict(sorted(counts.items()))
