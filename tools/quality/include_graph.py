"""Project-header dependency graph for the OpenDesigner quality engine.

Edges are the ``#include`` relationships between files in the measured corpus.
The graph is the one audit phase A2 measured (docs/ARCHITECTURE_AUDIT.md section
4 and appendix A): quoted project includes, Tarjan SCC for cycles.

The architecture's acyclic include graph is a confirmed strength, so it is a
protected invariant: a newly introduced cycle is a mandatory-class finding.
"""

from __future__ import annotations

import os
import re
from collections import defaultdict

_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^">]*)[">]', re.M)

OCCT_PREFIXES = (
    "Topo", "Top", "BRep", "BOP", "Bisect", "Bvhtree", "Bnd", "Poly", "Geom",
    "Geom2D", "GCP", "Int", "Shape", "Standard_", "TShape", "Tolerance",
    "TCollection", "TPrs", "TDoc", "TDef", "TPrj", "TMat", "TCol", "NCollection",
    "Message", "ElHe", "ElGe", "GpSm", "Bv", "BOPP", "BOPB", "BOPF", "BOPC",
    "BOPAl", "BOPCheck", "ShapeComp", "ShapeFaceSpliter", "ShapeFill",
    "ChFi2D", "ChFi3d", "Fi2D", "Fi3D", "GeomFill", "GeomToSig", "IntCore",
    "Law", "Proj", "Handle_", "opencascade", "interface", "IntCurveSurface",
)

QT_PREFIXES = ("Q", "QtCore", "QtGui", "QtWidgets", "QtTest", "private/", "q")


def _resolve(includer: str, target: str, corpus_paths: set) -> str | None:
    """Resolve an include target to a corpus path, or None for external headers."""
    directory = os.path.dirname(includer)
    for candidate in (
        os.path.normpath(os.path.join(directory, target)),
        os.path.normpath(target),
        f"src/{target}",
        f"tests/{target}",
    ):
        if candidate in corpus_paths:
            return candidate
    base = os.path.basename(target)
    matches = [path for path in corpus_paths if os.path.basename(path) == base]
    if len(matches) == 1:
        return matches[0]
    return None


def _is_external(target: str, family: tuple) -> bool:
    head = target.split("/")[0]
    return head.startswith(family)


def measure(corpus_obj) -> dict:
    """Edges, cycles and degrees over the corpus include graph."""
    corpus_paths = set(corpus_obj.measured)
    edges = set()
    external = defaultdict(int)

    for path in corpus_obj.measured:
        try:
            text = open(f"{corpus_obj.repo_root}/{path}", encoding="utf-8",
                        errors="replace").read()
        except OSError:
            continue
        for target in _INCLUDE.findall(text):
            resolved = _resolve(path, target.strip(), corpus_paths)
            if resolved and resolved != path:
                edges.add((path, resolved))
            elif not _is_external(target, OCCT_PREFIXES) and not _is_external(target, QT_PREFIXES):
                external["other"] += 1
            elif _is_external(target, QT_PREFIXES):
                external["qt"] += 1
            else:
                external["occt"] += 1

    adjacency = defaultdict(set)
    in_degree = defaultdict(int)
    for source, target in edges:
        adjacency[source].add(target)
        in_degree[target] += 1

    cycles = _tarjan_cycles(adjacency, corpus_paths)

    fan_in = {node: in_degree[node] for node in corpus_paths}
    fan_out = {node: len(adjacency[node]) for node in corpus_paths}
    return {
        "summary": {
            "nodes": len(corpus_paths),
            "edges": len(edges),
            "cycles": len(cycles),
            "external_includes": dict(sorted(external.items())),
            "max_fan_in": max(fan_in.values(), default=0),
            "max_fan_out": max(fan_out.values(), default=0),
            "top_fan_in": sorted(
                ({"file": node, "fan_in": value} for node, value in fan_in.items()),
                key=lambda row: (-row["fan_in"], row["file"]))[:10],
        },
        "cycles": cycles,
        "edges": sorted(list(edge) for edge in edges),
        "fan_in": fan_in,
        "fan_out": fan_out,
    }


def _tarjan_cycles(adjacency: dict, nodes: set) -> list:
    """Tarjan SCC, returning only components with more than one member."""
    index_counter = [0]
    stack: list[str] = []
    lowlink: dict[str, int] = {}
    index: dict[str, int] = {}
    result: list[list[str]] = []
    on_stack: set[str] = set()

    def strong_connect(node: str) -> None:
        work = [(node, iter(adjacency.get(node, ())))]
        index[node] = lowlink[node] = index_counter[0]
        index_counter[0] += 1
        stack.append(node)
        on_stack.add(node)
        while work:
            frame_node, iterator = work[-1]
            advanced = False
            for successor in iterator:
                if successor not in index:
                    work.append((successor, iter(adjacency.get(successor, ()))))
                    index[successor] = lowlink[successor] = index_counter[0]
                    index_counter[0] += 1
                    stack.append(successor)
                    on_stack.add(successor)
                    advanced = True
                    break
                elif successor in on_stack:
                    lowlink[frame_node] = min(lowlink[frame_node], index[successor])
            if advanced:
                continue
            work.pop()
            if lowlink[frame_node] == index[frame_node]:
                component = []
                while True:
                    member = stack.pop()
                    on_stack.discard(member)
                    component.append(member)
                    if member == frame_node:
                        break
                if len(component) > 1:
                    result.append(sorted(component))
            if work:
                parent = work[-1][0]
                lowlink[parent] = min(lowlink[parent], lowlink[frame_node])

    for node in sorted(nodes):
        if node not in index:
            strong_connect(node)
    return result
