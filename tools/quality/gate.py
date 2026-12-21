"""The incremental no-new-regressions gate (approved A4/D10 policy).

A fresh measurement is compared with the committed baseline in
docs/quality-baseline/. Findings are split into two classes:

  mandatory   architecture cycles, new upward (kernel -> UI) include edges,
              Qt UI includes appearing in a kernel/adapter/document layer file,
              a change to or a removal of a protected path (tolerances,
              certification gates, validity requirements, atomic-refusal
              boundaries, kernel safety calls), a change to or a removal of an
              existing test tolerance, and any new correctness-class compiler or
              clang-tidy finding. These exit 1 and require a documented review.

  informational complexity, length, duplication, file growth,
              informational-class static-analysis findings, a newly added
              test tolerance and any change to tolerance prose. These are
              reported and exit 0.

A protected-path row is compared by ``(file, line, hash)``. A row that moved
line with an unchanged hash is a line shift and is not a finding; a row that
disappeared without reappearing in the same file with the same hash is a
removal of protected code, mandatory even when the replacement is no longer
recognisable to the detector (B3-F001, package B3-Q1.2b). The protected-path
detector revision is recorded in the measurement and in the baseline; a
mismatch is a measurement failure (exit 2) with a regeneration command rather
than a comparison of two incompatible inventories.

Historical findings stay in the baseline and never block a merge. A rename or
extraction is recorded in docs/quality-baseline/renames.json so that a moved
function is reported as moved rather than as new debt.
"""

from __future__ import annotations

import json
import os
from collections import Counter


def check_list(report_rows: list, baseline_path: str, class_key: str = "class",
               current_versions: dict | None = None, failures: list | None = None) -> int:
    """Compare a normalised finding list against its baseline file.

    Used by the compiler-warning and clang-tidy checks: the identity of a
    finding excludes the line number, so a source shift is not a new finding.
    New correctness-class findings are mandatory; new style or informational
    findings are reported only. When ``current_versions`` shows that this
    measurement was taken with a different toolchain than the baseline, new
    findings are reported as version-sensitive instead of mandatory: a different
    compiler or analyzer emits a different diagnostic set for unchanged code.

    ``failures`` is the list of files the analyzer could not process. A failure
    that is not in the baseline exits 2: an analyzer that could not read a file
    produces no findings for it, and an empty report must never look clean. A
    failure already recorded in the baseline stays visible in the output but does
    not block, so a known unanalysable file cannot be used to hide new debt
    silently: it is counted on every run.
    """
    baseline = _load(baseline_path)
    old = {row["identity"]: row for row in baseline.get("warnings", baseline.get("findings", []))}
    mismatch = _version_mismatch(_baseline_versions(baseline_path), current_versions or {})
    mandatory: list[dict] = []
    informational: list[dict] = []
    for row in report_rows:
        known = old.get(row["identity"])
        if known is not None and not _new_messages(row, known):
            continue
        if row.get(class_key) in ("correctness", "M") and not mismatch:
            mandatory.append(row)
        elif row.get(class_key) in ("correctness", "M"):
            row = dict(row)
            row["version_sensitive"] = True
            informational.append(row)
        else:
            informational.append(row)
    if mismatch:
        print("quality gate: analyzer versions differ from the baseline, "
              "new correctness-class findings are reported as version-sensitive:")
        for entry in mismatch:
            print(f"  {entry}")
    print(f"quality gate: {len(mandatory)} mandatory, {len(informational)} "
          f"new findings against {os.path.basename(baseline_path)}")
    known_failures = set(baseline.get("failures", []))
    carried = sorted(row for row in (failures or ()) if row in known_failures)
    new_failures = sorted(row for row in (failures or ()) if row not in known_failures)
    if carried:
        print(f"  pre-existing analysis failures: {len(carried)}")
        for row in carried[:10]:
            print(f"    {row}")
    if new_failures:
        print(f"  ANALYSIS FAILURES not recorded in the baseline: {len(new_failures)}")
        for row in new_failures[:10]:
            print(f"    {row}")
    # A compact baseline keeps only a sample message (see tidy.py), so the
    # detail printed here can be empty for informational rows: the full text is
    # always available in the fresh report the gate was given.
    def detail(finding: dict) -> str:
        return (finding.get("message") or finding.get("sample_message") or "")[:120]

    for finding in mandatory[:20]:
        print(f"  MANDATORY {finding.get('flag', finding.get('check'))}: "
              f"{finding['file']}:{','.join(map(str, finding['lines'][:3]))} "
              f"{detail(finding)}")
    for finding in informational[:20]:
        print(f"  informational {finding.get('flag', finding.get('check'))}: "
              f"{finding['file']}:{','.join(map(str, finding['lines'][:3]))} "
              f"{detail(finding)}")
    return 2 if new_failures else (1 if mandatory else 0)


def _new_messages(row: dict, known: dict) -> bool:
    """True when a row whose identity is already known carries a new message.

    The clang-tidy identity is (file, check): one signature covers every message
    that check produced in that file. A run scoped to the changed files sees a
    subset of the messages a full-corpus run saw, so the two sets are compared
    as sets rather than as a digest of the whole set: a subset of known messages
    is historical, only a message the baseline has never recorded is new. Rows
    without a digest list (compiler warnings, whose identity already includes
    the message) are never treated as new on this account.
    """
    fresh = set(row.get("message_digests") or ())
    if not fresh:
        return False
    carried = known.get("message_digests")
    if carried is None:
        # A baseline written before digest lists existed: the messages cannot be
        # compared, so the signature is treated as historical rather than inventing
        # a finding for every row.
        return False
    return bool(fresh - set(carried))


def _load(path: str) -> dict:
    try:
        with open(path, encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError) as exc:
        raise SystemExit(f"quality gate: cannot read baseline {path}: {exc}")


# Version-sensitive classes. Cyclomatic complexity and nesting depth are counts
# over the libclang AST, and the AST shape is a property of the analyzer: the
# same source measured with clang 23.1.6 and clang 18.1.3 gives 67 and 127 for
# SketchProfileValidator::validate at identical physical_lines, because the
# older binding represents more of the statement tree explicitly. Compiler
# warnings depend on the compiler version for the same reason. Comparing a
# fresh measurement against a baseline produced by a different toolchain would
# invent regressions, so those classes are reported as version-sensitive
# information rather than as new debt. Architecture checks, protected-path
# hashes and corpus counts have no analyzer dependency and stay mandatory.
VERSION_SENSITIVE_TOOLS = ("libclang-python", "clang++", "g++", "clang-tidy",
                           "clang-format", "python")


def _version_mismatch(baseline: dict, current: dict) -> list[str]:
    """Tool versions that differ between the baseline and this measurement."""
    if not baseline or not current:
        return []
    return [f"{key}: baseline={baseline.get(key, '-')} current={current.get(key, '-')}"
            for key in VERSION_SENSITIVE_TOOLS
            if baseline.get(key) != current.get(key)]


def _baseline_versions(baseline_path: str) -> dict:
    """Tool versions of the environment that produced a baseline file.

    The warning, tidy and formatting baselines do not carry their own version
    block; the metrics baseline in the same directory records the environment
    the whole set was produced in.
    """
    metrics_path = os.path.join(os.path.dirname(baseline_path), "metrics.json")
    if metrics_path == baseline_path:
        return {}
    try:
        with open(metrics_path, encoding="utf-8") as handle:
            return json.load(handle).get("tool_versions", {})
    except (OSError, ValueError):
        return {}


def _renames(root: str) -> dict:
    path = os.path.join(root, "docs/quality-baseline/renames.json")
    if not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as handle:
        table = json.load(handle)
    return {entry["from"]: entry["to"] for entry in table.get("renames", [])}


def _identity_key(row: dict) -> tuple:
    return (row["file"], row["qualified"], row.get("signature_hash", ""))


# Protected-path category tiers (docs/REFACTORING_PLAN.md §20.3, package B3-Q1.2b).
# A category in none of the three tuples is treated as mandatory: a category a
# future detector adds must not become unprotected by being unknown to the gate.
MANDATORY_CATEGORIES = ("geometric_tolerance", "certification_gate",
                        "validity_requirement", "atomic_refusal", "kernel_safety")
MIXED_CATEGORIES = ("test_tolerance",)
INFORMATIONAL_CATEGORIES = ("tolerance_prose",)

# Revision of the protected-path detector. The engine records it as
# ``detail.protected_path_detector`` from the tolerance-detector revision (2)
# onwards; a measurement or baseline without the key was produced by revision 1,
# the pre-tolerance pattern set.
PROTECTED_PATH_DETECTOR_DEFAULT = 1


def _protected_path_tiers(category: str) -> tuple:
    """Tier of an addition and of a removal in one protected-path category."""
    if category in INFORMATIONAL_CATEGORIES:
        return "informational", "informational"
    if category in MIXED_CATEGORIES:
        return "informational", "mandatory"
    return "mandatory", "mandatory"


def _protected_path_findings(report: dict, baseline: dict) -> tuple:
    """Compare the protected-path inventory of a measurement with the baseline.

    Identity is ``(file, line, hash)``. A row that changed line but kept its hash
    is a line shift and is not a finding. A removed row is accounted for only
    when the same file carries it with the same hash in the new set, so replacing
    a protected expression with something the detector no longer matches -
    ``0.5``, or a named constant such as ``toleranceCeiling()`` - is a real
    change of a protected line: it removes a row and adds none, and the gate
    used to exit 0 on exactly that (B3-F001).

    Tier by category: an addition in a mandatory category is mandatory as before;
    a removal in a mandatory or mixed category is a mandatory
    ``protected_path_removal``; an addition in ``test_tolerance`` is an
    informational ``new_test_tolerance``, because a new test threshold is a
    reviewable fact rather than a regression, while changing or deleting an
    existing one is mandatory; ``tolerance_prose`` is reported in both
    directions and never blocks, so editing a comment or a refusal message
    cannot be mistaken for relaxing a tolerance.
    """
    mandatory: list[dict] = []
    informational: list[dict] = []
    new_paths = report.get("detail", {}).get("protected_paths", {})
    old_paths = baseline.get("detail", {}).get("protected_paths", {})
    # A category present only in the baseline has lost every row. Iterating the
    # measurement alone would see nothing at all, which is the hole removal
    # detection exists to close.
    for category in sorted(set(new_paths) | set(old_paths)):
        old_rows = {(row["file"], row["line"], row["hash"])
                    for row in old_paths.get(category, [])}
        new_rows = {(row["file"], row["line"], row["hash"])
                    for row in new_paths.get(category, [])}
        added = sorted(new_rows - old_rows)
        removed = sorted(old_rows - new_rows)
        if not (added or removed):
            continue
        moved = len({f for _, f, _ in added} & {f for _, f, _ in removed})
        # An addition or a removal that pairs off with the other side on
        # (file, hash) is a line shift of an unchanged protected line. The
        # pairing is a multiset, not a set: a file can carry two rows with the
        # same hash, and existence-based pairing would account for both of their
        # removals against a single shifted addition, reporting nothing when one
        # of the two was actually deleted (B3-F002).
        shift_pool = Counter((row[0], row[2]) for row in removed)
        substantive_added = []
        for row in added:
            key = (row[0], row[2])
            if shift_pool[key]:
                shift_pool[key] -= 1
            else:
                substantive_added.append(row)
        shift_pool = Counter((row[0], row[2]) for row in added)
        substantive_removed = []
        for row in removed:
            key = (row[0], row[2])
            if shift_pool[key]:
                shift_pool[key] -= 1
            else:
                substantive_removed.append(row)
        addition_tier, removal_tier = _protected_path_tiers(category)
        if substantive_added:
            finding = {
                "kind": "new_test_tolerance" if category in MIXED_CATEGORIES
                        else "protected_path_change",
                "category": category,
                "added": len(substantive_added), "removed": len(removed),
                "line_shift_only": moved,
                "examples": [
                    {"file": file, "line": line, "hash": digest}
                    for file, line, digest in substantive_added[:10]],
            }
            if addition_tier == "informational":
                informational.append(finding)
            else:
                mandatory.append(finding)
        if substantive_removed:
            finding = {
                "kind": "protected_path_removal", "category": category,
                "removed": len(substantive_removed), "added": len(added),
                "line_shift_only": moved,
                "examples": [
                    {"file": file, "line": line, "hash": digest}
                    for file, line, digest in substantive_removed[:10]],
            }
            if removal_tier == "informational":
                informational.append(finding)
            else:
                mandatory.append(finding)
    return mandatory, informational


def _protected_path_detector_mismatch(report: dict, baseline: dict) -> tuple | None:
    """Detector revisions of the measurement and of the baseline, when they differ.

    A baseline written by another detector revision cannot be compared row-for-row:
    every row of a reworked pattern set would look added or removed. The pair is
    returned so the caller can report both sides and treat the run as a
    measurement failure instead of inventing findings.
    """
    report_detector = report.get("detail", {}).get("protected_path_detector",
                                                   PROTECTED_PATH_DETECTOR_DEFAULT)
    baseline_detector = baseline.get("detail", {}).get("protected_path_detector",
                                                       PROTECTED_PATH_DETECTOR_DEFAULT)
    if report_detector == baseline_detector:
        return None
    return baseline_detector, report_detector


def check(report: dict, baseline_path: str, changed_files: set | None = None,
          root: str | None = None) -> int:
    baseline = _load(baseline_path)
    mandatory: list[dict] = []
    informational: list[dict] = []

    if report.get("measurement_failures"):
        return 2

    mismatch = _version_mismatch(baseline.get("tool_versions", {}),
                                 report.get("tool_versions", {}))
    if mismatch:
        print("quality gate: analyzer versions differ from the baseline; complexity "
              "and nesting deltas are version-sensitive and reported as information:")
        for entry in mismatch:
            print(f"  {entry}")

    # Architecture: cycles.
    old_cycles = {tuple(sorted(cycle)) for cycle in baseline["detail"]["cycles"]}
    for cycle in report["detail"]["cycles"]:
        if tuple(sorted(cycle)) not in old_cycles:
            mandatory.append({"kind": "new_include_cycle", "cycle": sorted(cycle)})

    # Architecture: upward include edges (new UI dependency).
    old_edges = {(edge["from"], edge["to"])
                 for edge in baseline["detail"].get("upward_edges", [])}
    for edge in report["detail"].get("upward_edges", []):
        key = (edge["from"], edge["to"])
        if key not in old_edges:
            mandatory.append({"kind": "new_upward_include_edge", **edge})

    # Qt-free kernel boundary.
    old_qt = {row["file"] for row in baseline["detail"].get("boundary_findings", [])}
    for row in report["detail"]["boundary_findings"]:
        if row["file"] not in old_qt:
            mandatory.append({"kind": "qt_include_in_kernel_layer", **row})

    # Protected paths. A detector-revision mismatch makes the row comparison
    # meaningless, because the two inventories were produced by different pattern
    # sets: it is a measurement failure with a regeneration command rather than a
    # wall of phantom findings.
    detector_mismatch = _protected_path_detector_mismatch(report, baseline)
    if detector_mismatch:
        baseline_detector, report_detector = detector_mismatch
        print(f"quality gate: protected-path detector revision mismatch: "
              f"baseline={baseline_detector} measurement={report_detector}")
        print("  the committed protected-path inventory predates the tolerance detector "
              "revision; regenerate with ci/local-ci.sh quality")
    else:
        path_mandatory, path_informational = _protected_path_findings(report, baseline)
        mandatory.extend(path_mandatory)
        informational.extend(path_informational)

    # Complexity: new breaches and growth of existing functions.
    renames = _renames(root or os.getcwd())
    old_breaches = {
        _identity_key(row): row for row in baseline["detail"]["functions_over_threshold"]}
    for row in report["detail"]["functions_over_threshold"]:
        key = _identity_key(row)
        if key in old_breaches:
            continue
        mapped = renames.get(f"{row['file']}/{row['qualified']}", None)
        if mapped:
            informational.append({"kind": "breach_moved", "to": mapped,
                                  "file": row["file"], "qualified": row["qualified"]})
            continue
        informational.append({
                "kind": "new_complexity_breach", "file": row["file"],
                "qualified": row["qualified"], "cyclomatic": row["cyclomatic"],
                "physical_lines": row["physical_lines"], "nesting": row["nesting"],
                "params": row["params"],
                **({"version_sensitive": True} if mismatch else {})})

    for category in ("duplicates",):
        old_blocks = {tuple(block["files"]) for block in baseline["detail"].get("duplicate_blocks", [])}
        new_blocks = [block for block in report["detail"].get("duplicate_blocks", [])
                      if tuple(block["files"]) not in old_blocks]
        if new_blocks:
            informational.append({"kind": "new_duplicate_blocks",
                                  "count": len(new_blocks),
                                  "examples": new_blocks[:3]})

    # Corpus growth.
    for key in ("production", "test", "tooling"):
        old_count = baseline["metrics"]["files"][key]
        new_count = report["metrics"]["files"][key]
        if new_count != old_count:
            informational.append({"kind": "corpus_file_count_change", "class": key,
                                  "old": old_count, "new": new_count})

    # Coverage: a corpus file that produced neither a function nor a class record
    # without an error is a hole in the measurement. A file that was already
    # unmeasured in the baseline is carried; one that became unmeasured now is
    # informational, because it is usually a toolchain or include-path effect
    # rather than a code defect.
    old_unmeasured = set(baseline.get("unmeasured_files", []))
    new_unmeasured = sorted(report.get("unmeasured_files", []))
    for relative in new_unmeasured:
        if relative not in old_unmeasured:
            informational.append({"kind": "unmeasured_corpus_file", "file": relative})

    # Scoping is an annotation, not a filter: a finding in an unchanged file is
    # still reported, because a stale baseline must not hide it.
    if changed_files is not None:
        for finding in mandatory + informational:
            path = finding.get("file") or finding.get("from")
            finding["in_changed_set"] = bool(path in changed_files) if path else None

    print(f"quality gate: {len(mandatory)} mandatory, "
          f"{len(informational)} informational findings")
    for finding in mandatory[:20]:
        print(f"  MANDATORY {finding['kind']}: " + ", ".join(
            f"{k}={v}" for k, v in sorted(finding.items()) if k != "kind"))
    for finding in informational[:20]:
        print(f"  informational {finding['kind']}: " + ", ".join(
            f"{k}={v}" for k, v in sorted(finding.items())
            if k not in ("kind", "examples")))
    if new_unmeasured:
        carried_unmeasured = len([row for row in new_unmeasured if row in old_unmeasured])
        print(f"  unmeasured corpus files: {len(new_unmeasured)} "
              f"(carried from the baseline: {carried_unmeasured})")
    if changed_files is not None:
        print(f"  scoped against {len(changed_files)} changed files")
    # A protected-path detector mismatch is a measurement failure: the inventories
    # are not comparable, so the run can never be read as clean.
    return 2 if detector_mismatch else (1 if mandatory else 0)
