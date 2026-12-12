"""B3-Q2 integration regressions: actual run_quality shell sequence, fixture analyzers.

Run with python3 tools/quality/test_local_runner.py. No CAD build or Podman needed.
Only container transport and measurements are substituted; tidy/format CLI dispatch,
JSON writing, baseline comparison and shell short-circuit/status handling are real.
OPENDESIGNER_TEST_LOCAL_RUNNER can select a temporary mutated runner for a negative
control without modifying the checked-out script.
"""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

REPO = Path(__file__).resolve().parents[2]
RUNNER = Path(os.environ.get("OPENDESIGNER_TEST_LOCAL_RUNNER", REPO / "ci/local-ci.sh"))
VERSIONS = {"clang-tidy": "fixture-1"}


def finding(tier="M", digests=("known",), line=10):
    return {"identity": "src/Fixture.cpp:fixture-check", "file": "src/Fixture.cpp",
            "check": "fixture-check", "tier": tier, "lines": [line],
            "message_digests": list(digests), "sample_message": "fixture diagnostic"}


def fixture_cli(argv):
    """Substitute analyzer inputs while retaining quality.main and gate.check_list."""
    import quality

    root = Path(os.environ["OD_RUNNER_FIXTURE"])
    assert argv.pop(0) == "tools/quality/quality.py"
    command = argv[0]
    with (root / "calls.jsonl").open("a") as out:
        out.write(json.dumps({"argv": argv, "manifest": os.environ.get(
            "OPENDESIGNER_QUALITY_CORPUS_MANIFEST")}) + "\n")
    fixture = json.loads((root / "fixture.json").read_text())
    # Emulate only the /logs bind mount; log original arguments above so scope,
    # compilation database, workers and report paths are checked without rewriting
    # the shell command being tested.
    argv = [str(root / "logs" / arg.removeprefix("/logs/"))
            if arg.startswith("/logs/") else arg for arg in argv]
    if command in ("selftest", "check", "warnings"):
        quality.write_json(argv[argv.index("--out") + 1], {"fixture_stage": command})
        return 0
    payload = {"findings": fixture["findings"], "failures": fixture["failures"],
               "summary": {"files_analysed": 1, "failed_files": len(fixture["failures"]),
                           "by_tier": {"M": 0, "I": 0}}}
    formatting = {"summary": {"deviating_files": fixture["deviating_files"]}}
    with patch.object(quality, "repo_root", return_value=str(root)), \
            patch.object(quality.corpus, "build_corpus"), \
            patch.object(quality.corpus, "read_compile_db"), \
            patch.object(quality.corpus, "tool_versions", return_value=fixture["versions"]), \
            patch.object(quality.tidy, "measure", return_value=payload), \
            patch.object(quality.formatting, "measure", return_value=formatting):
        return quality.main(argv)


class LocalRunnerTests(unittest.TestCase):
    def run_case(self, *, findings=(), baseline=(), failures=(), known_failures=(),
                 versions=None, status=0, message="", deviating_files=0):
        with tempfile.TemporaryDirectory(prefix="od-local-runner-") as scratch:
            root = Path(scratch)
            baseline_dir = root / "docs/quality-baseline"
            baseline_dir.mkdir(parents=True)
            (baseline_dir / "metrics.json").write_text(json.dumps({"tool_versions": VERSIONS}))
            (baseline_dir / "tidy.json").write_text(json.dumps({
                "findings": baseline, "failures": known_failures}))
            fixture = {"findings": findings, "failures": failures,
                       "versions": VERSIONS if versions is None else versions,
                       "deviating_files": deviating_files}
            (root / "fixture.json").write_text(json.dumps(fixture))
            source = root / "src/Fixture.cpp"
            source.parent.mkdir()
            source.write_text("int   fixture( ) {return 1;}\n")
            before = {p.relative_to(root): p.read_bytes() for p in (source,
                      baseline_dir / "metrics.json", baseline_dir / "tidy.json")}
            functions = re.findall(r"^run_quality\(\) \{\n.*?^\}",
                                   RUNNER.read_text(), re.M | re.S)
            self.assertEqual(len(functions), 1, "cannot locate actual run_quality function")
            # Execute the checked-out function verbatim. The transport adapter
            # runs its bash command locally; the exported CLI adapter supplies
            # synthetic measurements to real tidy/format dispatch in a subprocess.
            script = "\n".join((
                "set -euo pipefail", "build_jobs=2", "extra_mounts=()",
                f"san_log_dir={shlex.quote(str(root / 'logs'))}",
                'container() { "$@"; }',
                f'python3() {{ command {shlex.quote(sys.executable)} '
                f'{shlex.quote(str(Path(__file__).resolve()))} --fixture-cli "$@"; }}',
                "export -f python3", functions[0], "run_quality", "echo runner-finished"))
            env = dict(os.environ, OD_RUNNER_FIXTURE=str(root))
            proc = subprocess.run(["bash", "-c", script], env=env, text=True,
                                  capture_output=True, timeout=30)
            output = proc.stdout + proc.stderr
            self.assertEqual(proc.returncode, status, output)
            self.assertIn(f"quality exit status: {status}", output)
            self.assertEqual("runner-finished" in output, status == 0, output)
            self.assertIn("new findings against tidy.json", output)
            if message:
                self.assertIn(message, output)
            calls = [json.loads(line) for line in (root / "calls.jsonl").read_text().splitlines()]
            expected = ["selftest", "check", "warnings", "tidy"] + (["format"] if status == 0 else [])
            self.assertEqual([call["argv"][0] for call in calls], expected)
            for call in calls:
                self.assertEqual(call["manifest"], "/work/quality-corpus-manifest.txt")
                self.assertNotIn("--only", call["argv"])
            args = calls[3]["argv"]
            for flag, value in (("--compile-db", "/build/compile_commands.json"),
                                ("--workers", "2"), ("--out", "/logs/tidy.json")):
                self.assertEqual(args[args.index(flag) + 1], value)
            report = json.loads((root / "logs/tidy.json").read_text())
            self.assertEqual(report["findings"], list(findings))
            self.assertEqual(report["failures"], list(failures))
            self.assertEqual((root / "logs/formatting.json").exists(), status == 0)
            if status == 0:
                self.assertNotIn("--gate", calls[-1]["argv"])
                self.assertEqual(json.loads((root / "logs/formatting.json").read_text())
                                 ["summary"]["deviating_files"], deviating_files)
            for path, content in before.items():
                self.assertEqual((root / path).read_bytes(), content, str(path))

    def test_r1_new_mandatory(self):
        self.run_case(findings=[finding()], status=1, message="MANDATORY fixture-check")

    def test_r2_new_informational(self):
        self.run_case(findings=[finding("I")], message="informational fixture-check")

    def test_r3_historical_shift_and_digest_subset(self):
        self.run_case(findings=[finding(line=99)], baseline=[finding(digests=("known", "other"))],
                      message="0 mandatory, 0 new findings")

    def test_r4_new_digest_at_known_signature(self):
        self.run_case(findings=[finding(digests=("known", "new"))], baseline=[finding()],
                      status=1, message="MANDATORY fixture-check")

    def test_r5_version_mismatch(self):
        self.run_case(findings=[finding()], versions={"clang-tidy": "fixture-2"},
                      message="new correctness-class findings are reported as version-sensitive")

    def test_r6_new_failure_takes_precedence(self):
        for findings in ([], [finding()]):
            with self.subTest(alongside_mandatory=bool(findings)):
                self.run_case(findings=findings, failures=["src/Fixture.cpp: analysis failed"],
                              status=2, message="ANALYSIS FAILURES not recorded in the baseline")

    def test_r7_known_failure_visible(self):
        failure = "src/Fixture.cpp: analysis failed"
        self.run_case(failures=[failure], known_failures=[failure],
                      message="pre-existing analysis failures: 1")

    def test_r8_formatting_advisory(self):
        self.run_case(deviating_files=1, message="formatting: deviating_files=1")


if __name__ == "__main__":
    if sys.argv[1:2] == ["--fixture-cli"]:
        raise SystemExit(fixture_cli(sys.argv[2:]))
    unittest.main(verbosity=2)
