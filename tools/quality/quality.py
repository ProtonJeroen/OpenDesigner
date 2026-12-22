#!/usr/bin/env python3
"""OpenDesigner permanent code-quality engine (package B1).

Commands:

  measure   reproducible measurement of the corpus: metrics, duplication,
            include graph, architecture boundaries, protected paths
  check     incremental no-new-regressions gate against docs/quality-baseline/
  warnings  compiler-warning measurement with the recorded warning set
  tidy      clang-tidy measurement with the repository .clang-tidy tiers
  format    advisory clang-format deviation measurement
  sanitize  classify a sanitizer log into unique signatures (B0-F003)
  module    per-module metrics for one path prefix, for local review
  selftest  prove the infrastructure detects what it claims to detect

Exit codes (approved D10 policy):

  0  no new findings, or informational-only findings
  1  a mandatory-class finding was introduced
  2  the measurement itself failed - never reported as a clean result

A missing compile database, compiler, clang-tidy or clang-format is an actionable
error, not an empty report.
"""

from __future__ import annotations

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import boundaries  # noqa: E402
import compiler_warnings as warnings  # noqa: E402
import corpus  # noqa: E402
import duplication  # noqa: E402
import formatting  # noqa: E402
import gate  # noqa: E402
import include_graph  # noqa: E402
import metrics  # noqa: E402
import sanitizer_log  # noqa: E402
import tidy  # noqa: E402
import selection  # noqa: E402

BASELINE_DIR = "docs/quality-baseline"
COMPILE_DB = "build-audit/compile_commands.json"


def repo_root() -> str:
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def write_json(path: str, payload: dict) -> None:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        json.dump(payload, handle, indent=1, sort_keys=True)
        handle.write("\n")


def measure(root: str, compile_db: str, workers: int, worker_timeout: float = 600.0) -> dict:
    corpus_obj = corpus.build_corpus(root)
    db = corpus.read_compile_db(compile_db)
    measured = metrics.measure_corpus(corpus_obj, db, workers=workers,
                                      result_timeout=worker_timeout)
    graph = include_graph.measure(corpus_obj)
    bounds = boundaries.measure(corpus_obj, graph)
    dup = duplication.measure(corpus_obj)
    foot = metrics.header_footprint(corpus_obj)
    return {
        "tool_versions": corpus.tool_versions(),
        "metrics": metrics.summarize(measured["functions"], measured["classes"], corpus_obj),
        "architecture": graph["summary"],
        "boundaries": bounds["summary"],
        "duplicates": dup["summary"],
        "header_footprint": foot["summary"],
        "measurement_failures": measured["failures"],
        "worker_failures": measured["worker_failures"],
        "unmeasured_files": measured["unmeasured_files"],
        "declaration_only_files": measured["declaration_only_files"],
        "parse_diagnostics": measured["parse_diagnostics"],
        "detail": {
            "functions_over_threshold": metrics.over_threshold(measured["functions"]),
            "per_file": metrics.per_file(measured["functions"]),
            "cycles": graph["cycles"],
            "edges": graph["edges"],
            "fan_in": graph["fan_in"],
            "upward_edges": bounds["upward_edges"],
            "boundary_findings": bounds["findings"],
            "protected_paths": bounds["protected_paths"],
            "protected_path_detector": bounds["protected_path_detector"],
            "duplicate_blocks": dup["spans"],
            "headers": foot["headers"],
            "header_contexts": measured["header_contexts"],
        },
    }


def print_summary(report: dict) -> None:
    print("OpenDesigner quality measurement")
    print("  tools: " + ", ".join(
        f"{key}={value}" for key, value in sorted(report["tool_versions"].items())
        if key not in ("python-executable",)))
    for section in ("metrics", "architecture", "boundaries", "duplicates",
                    "header_footprint"):
        print(f"  {section}:")
        for key, value in sorted(report[section].items()):
            if isinstance(value, dict):
                inner = ", ".join(
                    f"{inner_key}={inner_value}"
                    for inner_key, inner_value in sorted(value.items())
                    if not isinstance(inner_value, dict))
                print(f"    {key}: {inner}")
            else:
                print(f"    {key}={value}")
    if report.get("worker_failures"):
        print(f"  WORKER FAILURES: {len(report['worker_failures'])}")
        for failure in report["worker_failures"]:
            print(f"    {failure}")
    if report["measurement_failures"]:
        print(f"  MEASUREMENT FAILURES: {len(report['measurement_failures'])}")
        for failure in report["measurement_failures"][:10]:
            print(f"    {failure}")
    if report.get("unmeasured_files"):
        print(f"  UNMEASURED FILES: {len(report['unmeasured_files'])} corpus files "
              "produced no function or class record")
        for relative in report["unmeasured_files"][:10]:
            print(f"    {relative}")
    if report.get("declaration_only_files"):
        print(f"  DECLARATION-ONLY FILES: {len(report['declaration_only_files'])} headers "
              "parsed through a consuming context with no function or class definition")
        for relative in report["declaration_only_files"][:10]:
            print(f"    {relative}")
    if report.get("parse_diagnostics"):
        print(f"  PARSE DIAGNOSTICS: {len(report['parse_diagnostics'])} files "
              "carry libclang diagnostics located in the file itself")
        for row in report["parse_diagnostics"][:10]:
            print(f"    {row['file']}: {row['errors']} ({row['first']})")


def changed_files(root: str, revision: str) -> set:
    import subprocess

    proc = subprocess.run(
        ["git", "-C", root, "diff", "--name-only", f"{revision}...HEAD"],
        capture_output=True, text=True, check=True)
    return {line for line in proc.stdout.splitlines() if line}


def main(argv: list) -> int:
    parser = argparse.ArgumentParser(prog="quality.py")
    parser.add_argument("command", choices=[
        "measure", "check", "warnings", "tidy", "format", "sanitize", "module", "selftest", "select"])
    parser.add_argument("--compile-db", default=COMPILE_DB)
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--worker-timeout", type=float, default=600.0,
                       help="bounded wait for one worker result, in seconds"
                       " (B1: a dead worker must not hang or loop)")
    parser.add_argument("--path", dest="path")
    parser.add_argument("--out", dest="out")
    parser.add_argument("--changed-from", dest="changed_from")
    parser.add_argument("--log", dest="log")
    parser.add_argument("--only", dest="only", nargs="*")
    parser.add_argument("--selection")
    parser.add_argument("--gate", action="store_true")
    parser.add_argument("--inactive-validated", dest="inactive_validated", nargs="*",
                        default=None, metavar="PATH",
                        help="select only: inactive units attested as validated in a "
                        "supported configuration by a separate CI leg (e.g. a Qt >= "
                        "minimum leg). A path that is not a known inactive unit is an "
                        "error; a validated changed unit keeps the full-corpus fallback.")
    args = parser.parse_args(argv)

    root = repo_root()
    compile_db = os.path.join(root, args.compile_db)

    if args.command == "selftest":
        import selftest
        return selftest.run(args.out or "")

    if args.command == "sanitize":
        if not args.log:
            print("sanitize: pass --log <path to a sanitizer log>", file=sys.stderr)
            return 2
        payload = sanitizer_log.classify(args.log, repo_root())
        summary = payload["summary"]
        print(f"sanitizer log: {summary['reports']} report occurrences, "
              f"{summary['unique_signatures']} unique stacks, "
              f"{summary['unique_clusters']} distinct issues")
        for category, counts in sorted(summary["by_category"].items()):
            print(f"  {category}: {counts}")
        for row in payload["clusters"][:12]:
            print(f"  {row['category']} x{row['occurrences']} stacks={row['signatures']} "
                  f"bytes={row['bytes']} tests={row['test_count']} "
                  f"{row['application_frame'][:100]}")
        if args.out:
            write_json(args.out, payload)
        return 0

    selection_report = None
    scoped_only = tuple(args.only or ())
    if args.selection and (args.only is not None or args.changed_from):
        parser.error("--selection cannot be combined with --only or --changed-from")
    if args.selection and args.command not in ("warnings", "tidy", "format"):
        parser.error("--selection is supported by warnings, tidy and format")
    if args.inactive_validated is not None and args.command != "select":
        parser.error("--inactive-validated is supported by select")
    if args.command == "select" or (args.command in ("warnings", "tidy", "format")
            and (args.selection or args.only is not None or args.changed_from)):
        corpus_obj = corpus.build_corpus(root)
        try:
            if args.selection:
                selection_report = selection.load(args.selection, corpus_obj, compile_db)
            elif args.command == "format":
                if args.changed_from:
                    changes, _, _ = selection.changes_from(root, args.changed_from)
                    files = [r["path"] for r in changes if not r["status"].startswith("D")]
                else:
                    files = args.only
                scoped_only = tuple(p for p in files if p in corpus_obj.measured
                                    and os.path.isfile(os.path.join(root, p)))
            else:
                if args.changed_from and args.only is not None:
                    parser.error("--changed-from cannot be combined with --only")
                if args.command == "select" and not args.out:
                    parser.error("select requires --out")
                if args.command == "select" and not args.changed_from and args.only is None:
                    parser.error("select requires --changed-from or --only")
                changes, base, head = (selection.changes_from(root, args.changed_from)
                    if args.changed_from else (None, None, None))
                selection_report = selection.plan(corpus_obj, compile_db,
                    changes=changes, only=args.only, workers=args.workers,
                    inactive_validated=tuple(args.inactive_validated or ()))
                selection_report.update(base=base, head=head)
            if selection_report is not None:
                print("selection: " + selection_report["status"] +
                      f", units={len(selection_report['units'])}")
                for inactive in selection_report.get("inactive_units", []):
                    print(f"  INACTIVE {inactive['path']}: {inactive['reason']}")
                for validated in selection_report.get("inactive_validated", []):
                    print(f"  INACTIVE-VALIDATED {validated}: attested by a supported-configuration leg")
                for error in selection_report["errors"]:
                    print("  COVERAGE ERROR " + error, file=sys.stderr)
                if args.command == "select":
                    write_json(args.out, selection_report)
                    return 2 if selection_report["errors"] else 0
                scoped_only = tuple(selection_report["format_files"] if args.command == "format"
                                    else selection_report["units"])
            if not scoped_only:
                payload = {"selection": selection_report, "not_applicable": True}
                if args.out:
                    write_json(args.out, payload)
                print(args.command + ": no applicable files")
                return 2 if selection_report and selection_report["errors"] and args.command != "format" else 0
        except (OSError, ValueError, RuntimeError, selection.subprocess.SubprocessError) as exc:
            if args.out:
                write_json(args.out, {"selection_error": str(exc)})
            print("selection failed: " + str(exc), file=sys.stderr)
            return 2

    def analyzer_db():
        if selection_report is None:
            return corpus.read_compile_db(compile_db)
        return {os.path.join(root, p): entry for p, entry in selection_report["contexts"].items()}

    def save_payload(payload):
        if selection_report is not None:
            payload["selection"] = selection_report
        if args.out:
            write_json(args.out, payload)

    if args.command == "warnings":
        corpus_obj = corpus.build_corpus(root)
        db = analyzer_db()
        payload = warnings.measure(corpus_obj, db, workers=args.workers,
                                   only=scoped_only)
        print("compiler warnings: " + ", ".join(
            f"{key}={value}" for key, value in sorted(payload["summary"].items())))
        for failure in payload["failures"][:10]:
            print(f"  FAILED {failure}")
        if payload["summary"]["files_analysed"] == 0:
            print("warnings: no files analysed", file=sys.stderr)
            return 2
        save_payload(payload)
        if args.gate:
            status = gate.check_list(payload["warnings"],
                                   os.path.join(root, BASELINE_DIR, "warnings.json"),
                                   current_versions=corpus.tool_versions(),
                                   failures=payload["failures"])
            return 2 if selection_report and selection_report["errors"] else status
        return 2 if selection_report and selection_report["errors"] else 0

    if args.command == "tidy":
        corpus_obj = corpus.build_corpus(root)
        db = analyzer_db()
        payload = tidy.measure(corpus_obj, db, only=scoped_only,
                               jobs=args.workers)
        print("clang-tidy: " + ", ".join(
            f"{key}={value}" for key, value in sorted(payload["summary"].items())
            if key != "by_tier"))
        print(f"  by_tier: {payload['summary']['by_tier']}")
        if payload["summary"]["files_analysed"] == 0:
            print("tidy: no files analysed", file=sys.stderr)
            return 2
        save_payload(payload)
        if args.gate:
            status = gate.check_list(payload["findings"],
                                   os.path.join(root, BASELINE_DIR, "tidy.json"),
                                   class_key="tier",
                                   current_versions=corpus.tool_versions(),
                                   failures=payload["failures"])
            return 2 if selection_report and selection_report["errors"] else status
        return 2 if selection_report and selection_report["errors"] else 0

    if args.command == "format":
        corpus_obj = corpus.build_corpus(root)
        payload = formatting.measure(corpus_obj, only=scoped_only)
        print("formatting: " + ", ".join(
            f"{key}={value}" for key, value in sorted(payload["summary"].items())))
        save_payload(payload)
        return 0

    if args.command == "module":
        prefix = args.path or ""
        view = corpus.select(corpus.build_corpus(root), prefix)
        if not view.measured:
            print(f"module: no corpus file starts with {prefix!r}", file=sys.stderr)
            return 2
        db = corpus.read_compile_db(compile_db)
        measured = metrics.measure_corpus(view, db, workers=args.workers,
                                        result_timeout=args.worker_timeout)
        print(f"module {prefix}: {len(view.measured)} files, "
              f"{len(measured['functions'])} functions, {len(measured['classes'])} classes")
        for row in metrics.per_file(measured["functions"]):
            print(f"  {row['file']}: functions={row['functions']} max_lines={row['max_lines']} "
                  f"max_ccn={row['max_cyclomatic']} max_nesting={row['max_nesting']} "
                  f"mean_ccn={row['mean_cyclomatic']}")
        breaches = metrics.over_threshold(measured["functions"])
        print(f"  over threshold: {len(breaches)}")
        for row in breaches[:20]:
            print(f"    {row['file']}:{row['start_line']} {row['qualified'][:64]} "
                  f"lines={row['physical_lines']} ccn={row['cyclomatic']} "
                  f"nesting={row['nesting']} params={row['params']}")
        if measured["unmeasured_files"]:
            print(f"  UNMEASURED: {len(measured['unmeasured_files'])} files produced no records")
            for relative in measured["unmeasured_files"][:10]:
                print(f"    {relative}")
        if measured["declaration_only_files"]:
            print(f"  DECLARATION-ONLY: {len(measured['declaration_only_files'])} headers "
                  "measured through a consuming context, no function or class defined")
            for relative in measured["declaration_only_files"][:10]:
                print(f"    {relative}")
        if measured["failures"]:
            print(f"  MEASUREMENT FAILURES: {len(measured['failures'])}", file=sys.stderr)
            return 2
        return 0

    report = measure(root, compile_db, args.workers, args.worker_timeout)
    out = args.out or os.path.join(root, BASELINE_DIR, "metrics.json")
    if args.command == "measure":
        print_summary(report)
        write_json(out, report)
        print(f"  written: {out}")
        return 2 if report["measurement_failures"] else 0

    # check: the metrics gate. It measures once, writes the report when --out is
    # given and prints the same summary `measure` prints, so a CI job gets the
    # numbers and the verdict from a single run. Compiler-warning and clang-tidy
    # gates run through their own subcommands with --gate, so a PR can pay for
    # them separately.
    baseline = os.path.join(root, BASELINE_DIR, "metrics.json")
    files = changed_files(root, args.changed_from) if args.changed_from else None
    if args.out:
        write_json(args.out, report)
    print_summary(report)
    return gate.check(report, baseline, changed_files=files, root=root)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
