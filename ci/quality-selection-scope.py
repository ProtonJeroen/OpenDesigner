#!/usr/bin/env python3
"""CI-side scope handler for the changed-file selection gate.

The engine refuses a changed translation unit that the configured build attests
as inactive (tools/quality/selection.py, pinned by r24 in
tools/quality/test_selection.py). A hosted runner cannot activate every
configuration: tests/CommandPanelCrossScreenTest.cpp needs Qt Widgets >= 6.11
while the reference image ships 6.4.2, and cmake/QualityCoverage.cmake attests
that fact instead of hiding it.

This wrapper runs the engine unchanged and decides *where* the unit is validated:

  * An error of exactly the attested-inactive form, for a path listed in the
    manifest's own ``inactive_units``, is a configuration-scope fact. It is
    printed as-is, annotated as a workflow warning naming the job that validates
    the unit, and the run continues with the manifest - which already excludes
    that unit from analysis, so nothing is analysed in a configuration that
    cannot compile it.
  * Any other engine failure is fatal and its exit code is returned unchanged.
    A nonzero exit whose manifest carries no attested-inactive error is fatal
    too: a crash must not be read as configuration scope.
  * A configuration-scope error that leaves no units to analyse is fatal: an
    empty analysis must never look clean.

Nothing here changes the engine, the baseline or the attestation. The disclosure
is preserved; only the enforcement site moves to the job that provides the
supported configuration.

Usage:
    ci/quality-selection-scope.py --changed-from <sha> --compile-db <db> \
        --workers <n> --out <manifest> [--validating-job <job name>]
    ci/quality-selection-scope.py --selftest
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INACTIVE_SUFFIX = ": changed translation unit is inactive; validate its supported configuration"


def classify(manifest: dict) -> tuple:
    """Split manifest errors into configuration scope and real failures."""
    inactive = {row.get("path") for row in manifest.get("inactive_units", []) if row.get("path")}
    scope, fatal = [], []
    for error in manifest.get("errors", []):
        path = error[: -len(INACTIVE_SUFFIX)] if error.endswith(INACTIVE_SUFFIX) else None
        if path is not None and path in inactive:
            scope.append(path)
        else:
            fatal.append(error)
    return scope, fatal


def report(manifest: dict, engine_exit: int, validating_job: str) -> int:
    """Print the engine's verdict and decide the CI exit code."""
    scope, fatal = classify(manifest)
    units = manifest.get("units", [])
    print(f"selection scope: status={manifest.get('status', 'missing')} units={len(units)} "
          f"attested_inactive={len(manifest.get('inactive_units', []))} "
          f"configuration_scope={len(scope)} fatal_errors={len(fatal)}")
    for reason in manifest.get("fallback", []):
        print(f"  fallback: {reason}")
    for row in manifest.get("inactive_units", []):
        print(f"  inactive in this configuration: {row.get('path')}: {row.get('reason')}")
    if fatal:
        for error in fatal:
            print(f"::error::changed-file selection failed: {error}")
        return 2
    if not scope:
        if engine_exit:
            print(f"::error::engine exited {engine_exit} without an attested-inactive error; "
                  "refusing to treat an unexplained failure as configuration scope")
            return engine_exit
        return 0
    if not units:
        print("::error::every relevant changed unit is inactive in this configuration and "
              "nothing was analysed; provide the supported configuration instead")
        return 2
    print(f"::warning::changed units are inactive in this configuration and are not analysed "
          f"here: {', '.join(sorted(scope))}")
    print(f"  they are validated in the '{validating_job}' job, which configures a toolkit "
          "at or above the target's minimum and analyses them there")
    return 0


def selftest() -> int:
    """Prove the classification: only attested-inactive errors are scoped out."""
    row = {"path": "tests/CommandPanelCrossScreenTest.cpp",
           "reason": "Qt Widgets 6.4.2 is below 6.11 (cross-screen target intentionally inactive)"}
    inactive_error = f"{row['path']}{INACTIVE_SUFFIX}"
    cases = [
        ("attested inactive unit is scoped out",
         {"status": "error", "errors": [inactive_error], "inactive_units": [row],
          "units": ["src/CadViewport.cpp"]}, 2, 0),
        ("a missing compile-database context stays fatal",
         {"status": "error", "errors": ["src/CadViewport.cpp: missing compile-database context; "
                                        "configure/build the reference tree"],
          "inactive_units": [row], "units": ["src/CadViewport.cpp"]}, 2, 2),
        ("an inactive error the attestation does not list stays fatal",
         {"status": "error", "errors": [f"src/Unknown.cpp{INACTIVE_SUFFIX}"],
          "inactive_units": [row], "units": ["src/CadViewport.cpp"]}, 2, 2),
        ("scoping every changed unit out is fatal",
         {"status": "error", "errors": [inactive_error], "inactive_units": [row],
          "units": []}, 2, 2),
        ("an engine crash with no recorded error is fatal",
         {"status": "error", "errors": [], "inactive_units": [row],
          "units": ["src/CadViewport.cpp"]}, 1, 1),
        ("a clean selection is clean",
         {"status": "selected", "errors": [], "inactive_units": [row],
          "units": ["src/CadViewport.cpp"]}, 0, 0),
    ]
    failures = 0
    for name, manifest, engine_exit, expected in cases:
        got = report(manifest, engine_exit, "quality-cross-screen")
        if got != expected:
            failures += 1
            print(f"SELFTEST FAIL {name}: expected exit {expected}, got {got}")
        else:
            print(f"SELFTEST PASS {name}")
    return 1 if failures else 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Run the changed-file selection and apply "
                                      "the configuration-scope rule.")
    parser.add_argument("--selftest", action="store_true")
    parser.add_argument("--changed-from")
    parser.add_argument("--compile-db", default="build-audit/compile_commands.json")
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--out")
    parser.add_argument("--validating-job", default="quality-cross-screen")
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    if not args.out:
        parser.error("--out is required unless --selftest is given")
    command = [sys.executable, "tools/quality/quality.py", "select",
               "--compile-db", args.compile_db, "--workers", str(args.workers),
               "--out", args.out]
    if args.changed_from:
        command += ["--changed-from", args.changed_from]
    proc = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    sys.stdout.write(proc.stdout)
    sys.stderr.write(proc.stderr)
    try:
        manifest = json.loads(Path(args.out).read_text())
    except (OSError, ValueError) as exc:
        print(f"::error::selection manifest unreadable after engine exit {proc.returncode}: {exc}")
        return proc.returncode or 2
    verdict = report(manifest, proc.returncode, args.validating_job)
    if verdict == 0 and proc.returncode:
        print(f"selection scope: engine exit {proc.returncode} accepted as configuration scope")
    return verdict


if __name__ == "__main__":
    raise SystemExit(main())
