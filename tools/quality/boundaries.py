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
        "src/ConstructionPanel.h", "src/ConstructionPanel.cpp",
        "src/SketchDrawingPanel.h", "src/SketchDrawingPanel.cpp",
        "src/SketchConstructionPanel.h", "src/SketchConstructionPanel.cpp",
        "src/SketchOverdrawPanel.h", "src/SketchOverdrawPanel.cpp",
        "src/SketchProjectionPanel.h", "src/SketchProjectionPanel.cpp",
    ),
    "L4": (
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

PROTECTED = {
    "geometric_tolerance": re.compile(r"\b1e-6\b|\b1e-7\b|\b1e-8\b|\b1e-12\b|"
                                      r"\bTolerance(Angular|Linear|::Set)"),
    "certification_gate": re.compile(r"\bBRepCertification|areValidAndClosedShells|"
                                     r"\bCertif(y|ication)\b|\bIsShellValid\b"),
    "validity_requirement": re.compile(r"\bIsValid\(\)|\bBRep_IsAvailable\b|"
                                       r"\bShapeType\(\)\s*==\s*TopAbs_(SHELL|SOLID|FACE)"),
    "atomic_refusal": re.compile(r"\bthrow\s+std::invalid_argument|"
                                 r"\bthrow\s+Standard_(ConstructionError|DomainError)|"
                                 r"\bModelingError\b"),
    "kernel_safety": re.compile(r"\bSetSafeInputMode\b|\bSetDeflection\b|\bBRepMesh_IncrementalMesh\b"),
}


def layer_of(path: str) -> str:
    """Approved layer for a production file; L1 is the remainder of ``src/``."""
    for layer, members in LAYERS.items():
        if path in members:
            return layer
    return "L1"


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
        },
        "findings": findings + qt_free,
        "upward_edges": upward,
        "protected_paths": protected,
    }


def _count_pairs(rows: list) -> dict:
    counts: dict[str, int] = defaultdict(int)
    for row in rows:
        counts[f"{row['from_layer']}->{row['to_layer']}"] += 1
    return dict(sorted(counts.items()))
