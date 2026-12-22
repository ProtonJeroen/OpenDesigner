"""B3-Q3 permanent regressions. Requires g++, clang-tidy and clang-format.

Uses temporary Git repositories and real compiler dependency output. No CAD build.
Run from the checkout or the pinned reference container with the quality tools.
"""
from contextlib import redirect_stdout, redirect_stderr
import copy
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import corpus
import compiler_warnings
import gate
import quality
import selection
import tidy

REPO = Path(__file__).resolve().parents[2]


class SelectionTests(unittest.TestCase):
    def setUp(self):
        for tool in ('g++', 'clang-tidy', 'clang-format'):
            self.assertIsNotNone(shutil.which(tool), f'required integration tool missing: {tool}')
        self.scratch = tempfile.TemporaryDirectory(prefix='od-header-test-')
        self.addCleanup(self.scratch.cleanup)
        self.root = Path(self.scratch.name)
        self.db = self.root / 'build/compile_commands.json'
        self.files({'src/A.h': '#pragma once\ninline int f() { int value; return value; }\n',
                    'src/A.cpp': '#include "A.h"\nint main() { return f(); }\n',
                    'src/B.cpp': 'int other() { return 0; }\n',
                    '.clang-tidy': (REPO / '.clang-tidy').read_text(),
                    'tools/quality/config/clang-format.yaml': (REPO / 'tools/quality/config/clang-format.yaml').read_text()})
        self.git('init', '-q')
        self.git('config', 'user.email', 'fixture@example.invalid')
        self.git('config', 'user.name', 'Fixture')
        self.git('add', '.')
        self.git('commit', '-qm', 'fixture')
        self.base = self.git('rev-parse', 'HEAD').strip()
        self.database()
        self.files({'docs/quality-baseline/warnings.json': '{"warnings": [], "failures": []}',
                    'docs/quality-baseline/tidy.json': '{"findings": [], "failures": []}',
                    'docs/quality-baseline/metrics.json': json.dumps({'tool_versions': corpus.tool_versions()})})

    def git(self, *args):
        return subprocess.check_output(['git', '-C', str(self.root), *args], text=True)

    def files(self, files):
        for name, text in files.items():
            p = self.root / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)

    def track(self):
        self.git('add', 'src')

    def database(self, units=None, extra=()):
        units = units or ['src/A.cpp', 'src/B.cpp']
        self.db.parent.mkdir(exist_ok=True)
        rows = [{'directory': str(self.root), 'file': p,
                 'arguments': ['g++', '-std=c++20', '-I', 'src', *extra, '-c', p, '-o', 'build/a.o']}
                for p in units]
        self.db.write_text(json.dumps(rows))
        return rows

    def plan(self, only=None, changes=None, **kw):
        return selection.plan(corpus.build_corpus(str(self.root)), str(self.db),
                              only=['src/A.h'] if only is None and changes is None else only,
                              changes=changes, **kw)

    def cli(self, *args):
        output = io.StringIO()
        with patch.object(quality, 'repo_root', return_value=str(self.root)), \
                redirect_stdout(output), redirect_stderr(io.StringIO()):
            status = quality.main([*args, '--compile-db', str(self.db)])
        self.last_stdout = output.getvalue()
        return status

    def manifest(self, report):
        p = self.root / 'build/selection.json'
        p.write_text(json.dumps(report))
        return str(p)

    def test_r01_header_real_analyzers(self):
        report = self.plan()
        self.assertEqual(report['units'], ['src/A.cpp'])
        self.assertEqual(report['errors'], [])
        path = self.manifest(report)
        for command, key in [('warnings', 'warnings'), ('tidy', 'findings')]:
            out = self.root / ('build/' + command + '.json')
            self.assertEqual(self.cli(command, '--selection', path, '--gate', '--out', str(out)), 1)
            payload = json.loads(out.read_text())
            self.assertTrue(any(r['file'] == 'src/A.h' for r in payload[key]))
            full = (compiler_warnings.measure(corpus.build_corpus(str(self.root)),
                    corpus.read_compile_db(self.absolute_db()), workers=1) if command == 'warnings'
                    else tidy.measure(corpus.build_corpus(str(self.root)),
                         corpus.read_compile_db(self.absolute_db()), jobs=1))
            self.assertEqual({r['identity'] for r in payload[key] if r['file'] == 'src/A.h'},
                             {r['identity'] for r in full[key] if r['file'] == 'src/A.h'})

    def absolute_db(self):
        # Legacy unscoped analyzer contract uses absolute DB keys.
        rows = json.loads(self.db.read_text())
        for r in rows:
            r['file'] = str(self.root / r['file'])
        p = self.root / 'build/absolute.json'
        p.write_text(json.dumps(rows))
        return str(p)

    def test_r02_transitive_cycle_deduplicated(self):
        self.files({'src/A.h': '#pragma once\n#include "Chain.h"\n',
                    'src/Chain.h': '#pragma once\n#include "A.h"\ninline int f(){return 0;}\n',
                    'src/B.cpp': '#include "Chain.h"\n#include "A.h"\n'})
        self.track()
        p = self.plan(['src/Chain.h'])
        self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(p['errors'], [])
        self.assertEqual(p['coverage']['src/Chain.h']['active'], p['units'])

    def test_r03_mixed_union(self):
        p = self.plan(['src/A.h', 'src/B.cpp', 'src/A.h'])
        self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(p['errors'], [])

    def test_r04_added_and_orphan(self):
        p = self.plan(changes=[dict(status='A', old='src/A.h', path='src/A.h')])
        self.assertEqual(p['status'], 'selected')
        self.files({'src/Unused.h': '#pragma once\n'})
        self.track()
        p = self.plan(['src/Unused.h'])
        self.assertTrue(p['errors'])
        self.assertEqual(p['coverage']['src/Unused.h']['active'], [])
        self.assertEqual(self.cli('warnings', '--selection', self.manifest(p)), 2)

    def test_r05_rename_git_and_delete_add(self):
        (self.root / 'src/A.h').rename(self.root / 'src/Renamed.h')
        self.files({'src/A.cpp': '#include "Renamed.h"\n'})
        self.track()
        self.git('commit', '-qm', 'rename')
        changes, base, head = selection.changes_from(self.root, self.base)
        self.assertEqual(base, self.base)
        self.assertNotEqual(base, head)
        self.assertTrue(any(c['status'].startswith('R') for c in changes))
        for cs in [changes, [dict(status='D', old='src/A.h', path='src/A.h'),
                            dict(status='A', old='src/Renamed.h', path='src/Renamed.h')]]:
            p = self.plan(changes=cs)
            self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
            self.assertEqual(p['errors'], [])
            self.assertNotIn('src/A.h', p['format_files'])

    def test_r06_deleted_and_broken_include(self):
        (self.root / 'src/A.h').unlink()
        self.git('rm', '-q', 'src/A.h')
        cs = [dict(status='D', old='src/A.h', path='src/A.h')]
        broken = self.plan(changes=cs)
        self.assertTrue(broken['errors'])
        self.files({'src/A.cpp': 'int main(){return 0;}\n'})
        p = self.plan(changes=cs)
        self.assertEqual(p['status'], 'full-fallback')
        self.assertEqual(p['errors'], [])
        self.assertEqual(p['format_files'], [])

    def test_r07_removed_and_renamed_unit(self):
        self.git('rm', '-q', 'src/B.cpp')
        p = self.plan(changes=[dict(status='D', old='src/B.cpp', path='src/B.cpp')])
        self.assertEqual(p['units'], ['src/A.cpp'])
        self.assertEqual(p['errors'], [])
        (self.root / 'src/A.cpp').rename(self.root / 'src/C.cpp')
        self.track()
        self.database(['src/C.cpp'])
        p = self.plan(changes=[dict(status='R100', old='src/A.cpp', path='src/C.cpp')])
        self.assertEqual(p['units'], ['src/C.cpp'])
        self.assertEqual(p['errors'], [])

    def test_r08_missing_empty_malformed_db(self):
        for content in ['[]', '{', '[{}]', '{}']:
            self.db.write_text(content)
            p = self.plan()
            self.assertTrue(p['errors'])
            self.assertEqual(self.cli('select', '--only', 'src/A.h', '--out', str(self.root/'report.json')), 2)
        self.database(['src/B.cpp'])
        p = self.plan(['src/A.cpp'])
        self.assertTrue(p['errors'])
        self.db.unlink()
        self.assertTrue(self.plan()['errors'])

    def test_r09_paths_spaces_contexts(self):
        self.files({'src/with space.h': '#pragma once\ninline int s(){return 0;}\n',
                    'src/with space.cpp': '#include "with space.h"\nint space(){return s();}\n'})
        self.track()
        rows = self.database(['src/with space.cpp'])
        # Direct .cpp analysis must not require unrelated missing entries.
        p = self.plan(['src/with space.cpp'])
        self.assertEqual(p['errors'], [])
        self.assertEqual(self.cli('warnings', '--only', 'src/with space.cpp'), 0)
        self.database(['src/A.cpp', 'src/B.cpp', 'src/with space.cpp'])
        p = self.plan(['src/with space.h'])
        self.assertEqual(p['units'], ['src/with space.cpp'])
        self.assertEqual(p['errors'], [])
        self.git('commit', '-qam', 'space files')
        cs, _, _ = selection.changes_from(self.root, self.base)
        self.assertIn('src/with space.h', [c['path'] for c in cs])
        rows = json.loads(self.db.read_text())
        self.db.write_text(json.dumps(rows + rows))
        self.assertEqual(self.plan()['errors'], [])
        duplicate = copy.deepcopy(rows[0]); duplicate['arguments'].insert(1, '-DOTHER=1')
        self.db.write_text(json.dumps(rows + [duplicate]))
        multi = self.plan()
        self.assertEqual(multi['errors'], [])
        self.assertEqual(len(multi['contexts']['src/A.cpp']), 2)
        self.assertEqual(multi['units'], ['src/A.cpp'])

    def test_r10_duplicate_basename_search_order(self):
        self.files({'src/left/Dup.h': '#pragma once\n', 'src/right/Dup.h': '#pragma once\n',
                    'src/A.cpp': '#include <Dup.h>\n'})
        self.track()
        self.database(extra=['-Isrc/left', '-Isrc/right'])
        self.assertEqual(self.plan(['src/left/Dup.h'])['units'], ['src/A.cpp'])
        self.assertTrue(self.plan(['src/right/Dup.h'])['errors'])

    def test_r11_angle_forced_macro_generated(self):
        self.files({'src/A.cpp': '#define HEADER "A.h"\n#include HEADER\n#include <Generated.h>\n',
                    'build/Generated.h': '#include "A.h"\n',
                    'src/Forced.h': '#pragma once\n'})
        self.track()
        self.database(extra=['-Ibuild', '-include', 'src/Forced.h'])
        for header in ['src/A.h', 'src/Forced.h']:
            p = self.plan([header])
            self.assertEqual(p['errors'], [])
            self.assertEqual(p['status'], 'full-fallback')
            self.assertTrue(p['coverage'][header]['active'])
        self.assertFalse((self.root/'build/a.o').exists())

    def test_r12_inactive_conservative(self):
        self.files({'src/B.cpp': '#if 0\n#include "A.h"\n#endif\n'})
        p = self.plan()
        self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(p['coverage']['src/A.h']['active'], ['src/A.cpp'])
        self.files({'src/A.cpp': '#if 0\n#include "A.h"\n#endif\n'})
        self.assertTrue(self.plan()['errors'])

    def test_r13_empty_and_full_and_direct(self):
        p = self.plan([])
        self.assertEqual(p['status'], 'not-applicable')
        self.assertEqual(p['units'], [])
        with patch.object(quality.warnings, 'measure') as measure:
            self.assertEqual(self.cli('warnings', '--only'), 0)
            measure.assert_not_called()
        self.assertEqual(self.plan(['src/B.cpp'])['units'], ['src/B.cpp'])
        with patch.object(quality.warnings, 'measure', return_value={
                'summary': {'files_analysed': 2}, 'warnings': [], 'failures': []}) as measure:
            self.assertEqual(self.cli('warnings'), 0)
            self.assertEqual(measure.call_args.kwargs['only'], ())
        self.assertEqual(self.plan(changes=[dict(status='M', old='docs/a.md', path='docs/a.md')])['status'], 'not-applicable')
        with self.assertRaises(subprocess.CalledProcessError):
            selection.changes_from(self.root, 'does-not-exist')

    def test_r14_timeout_read_error_stale_manifest(self):
        for error in [subprocess.TimeoutExpired('compiler', 0.1), OSError('unreadable')]:
            with patch.object(selection, 'scan', side_effect=error):
                p = self.plan()
                self.assertEqual(p['status'], 'error')
                self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
                self.assertEqual(self.cli('tidy', '--selection', self.manifest(p)), 2)
        p = self.plan(); path = self.manifest(p)
        self.files({'src/A.h': '#pragma once\n'})
        self.assertEqual(self.cli('tidy', '--selection', path), 2)
        self.assertTrue(self.plan(overall_timeout=0)['errors'])

    def test_r15_gate_contract(self):
        row = dict(identity='src/A.h:fixture', file='src/A.h', check='fixture',
                   tier='M', lines=[2], message_digests=['old', 'second'])
        path = self.root/'baseline.json'
        path.write_text(json.dumps({'findings': [row], 'failures': ['known']}))
        def status(rows, failures=(), versions=None):
            with redirect_stdout(io.StringIO()):
                return gate.check_list(rows, str(path), class_key='tier', failures=failures,
                                       current_versions=versions)
        subset = dict(row, lines=[100], message_digests=['old'])
        self.assertEqual(status([subset]), 0)
        new = dict(row, message_digests=['new'])
        self.assertEqual(status([new]), 1)
        self.assertEqual(status([dict(new, tier='I')]), 0)
        self.assertEqual(status([subset], ['known']), 0)
        self.assertEqual(status([new], ['new failure']), 2)
        # Versions are loaded from the adjacent metrics baseline.
        (self.root/'metrics.json').write_text(json.dumps({'tool_versions': {'clang-tidy': 'old'}}))
        self.assertEqual(status([new], versions={'clang-tidy': 'new'}), 0)

    def test_r16_format_uses_changes_not_units(self):
        p = self.plan()
        with patch.object(quality.formatting, 'measure', return_value={'summary': {}}) as measure:
            self.assertEqual(self.cli('format', '--selection', self.manifest(p)), 0)
            self.assertEqual(measure.call_args.kwargs['only'], ('src/A.h',))
        with patch.object(quality.formatting, 'measure') as measure:
            self.assertEqual(self.cli('format', '--only', 'src/deleted.h'), 0)
            measure.assert_not_called()
        local = REPO/'ci/local-ci.sh'
        if local.is_file():  # ci/ is intentionally excluded from the reference stage.
            route = local.read_text()
            self.assertIn('tidy', route)
            self.assertNotIn('--selection', route)
            self.assertNotIn('--only', route)

    def test_r17_cli_workflow_and_negative_control(self):
        path = str(self.root/'build/selection.json')
        self.assertEqual(self.cli('select', '--only', 'src/A.h', '--out', path), 0)
        for command in ('warnings', 'tidy'):
            self.assertEqual(self.cli(command, '--selection', path, '--gate'), 1)
        # Remove expansion only in a temporary manifest. The real analyzer then
        # misses the header finding, demonstrating the test's load-bearing scope.
        broken = json.loads(Path(path).read_text())
        broken['units'] = ['src/B.cpp']
        entry = selection.read_contexts(self.db)[str(self.root/'src/B.cpp')][0]
        binary, args = selection.safe_args(entry, str(self.root/'src/B.cpp'))
        broken['contexts'] = {'src/B.cpp': dict(directory=str(self.root), args=[binary, *args, str(self.root/'src/B.cpp')])}
        # A valid planner manifest is integrity checked by the consumer. Use the
        # planner substitution to exercise the negative selection through the CLI.
        with patch.object(selection, 'load', return_value=broken):
            for command in ('warnings', 'tidy'):
                self.assertEqual(self.cli(command, '--selection', path, '--gate'), 0)
        workflow = (REPO/'.github/workflows/quality.yml').read_text()
        self.assertIn('python3 tools/quality/test_selection.py', workflow)
        self.assertEqual(workflow.count('--selection /tmp/quality-selection.json'), 3)
        self.assertEqual(workflow.count('--out /tmp/quality-warnings.json --gate'), 1)
        self.assertEqual(workflow.count('--out /tmp/quality-tidy.json --gate'), 1)
        self.assertIn('!cancelled()', workflow)
        self.assertNotIn('continue-on-error', workflow)

    def test_r18_config_extensions(self):
        p = self.plan(changes=[dict(status='M', old='CMakeLists.txt', path='CMakeLists.txt')])
        self.assertEqual(p['status'], 'full-fallback')
        self.files({'src/Extra.inc': '#define VALUE 0\n', 'src/B.cpp': '#include "Extra.inc"\nint b(){return VALUE;}\n'})
        self.track()
        p = self.plan(['src/Extra.inc'])
        self.assertEqual(p['status'], 'full-fallback')
        self.assertEqual(p['errors'], [])
        self.files({'src/Unknown.cc': 'int x;\n'});self.track()
        self.assertTrue(self.plan(['src/Unknown.cc'])['errors'])

    def configured_scope(self):
        """Use the real CMake metadata producer on a tiny synthetic project."""
        self.assertIsNotNone(shutil.which('cmake'))
        self.files({'tests/CommandPanelCrossScreenTest.cpp': '#include "OnlyInactive.h"\n',
                    'tests/OnlyInactive.h': '#pragma once\n',
                    'build/qt/Qt6WidgetsConfig.cmake': '# fixture toolkit metadata\n',
                    'build/qt/Qt6WidgetsConfigVersion.cmake': '# fixture version metadata\n'})
        for name in ('QualityCoverage.cmake', 'WriteQualityCoverage.cmake'):
            self.files({'cmake/' + name: (REPO / 'cmake' / name).read_text()})
        self.files({'CMakeLists.txt': r'''cmake_minimum_required(VERSION 3.21)
project(CoverageFixture LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(Qt6Widgets_VERSION 6.4.2)
set(Qt6Widgets_DIR "${CMAKE_BINARY_DIR}/qt" CACHE PATH "Fixture toolkit")
set(OPENDESIGNER_QUALITY_CROSS_SCREEN_INACTIVE TRUE)
add_library(fixture OBJECT src/A.cpp src/B.cpp)
include(cmake/QualityCoverage.cmake)
opendesigner_quality_coverage()
'''})
        self.git('add', 'src', 'tests', 'cmake', 'CMakeLists.txt')
        subprocess.run(['cmake', '-S', str(self.root), '-B', str(self.db.parent),
                        '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'], check=True,
                       capture_output=True, text=True, timeout=30)
        self.produce_scope()

    def produce_scope(self):
        proc = subprocess.run(['cmake', '--build', str(self.db.parent), '--target',
                               'OpenDesignerQualityCoverage', '-j2'],
                              capture_output=True, text=True, timeout=30)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)

    def test_r19_configured_inactive_clean_real_gates(self):
        self.files({'src/A.h': '#pragma once\ninline int f(){return 7;}\n'})
        self.configured_scope()
        p = self.plan()
        self.assertEqual(p['status'], 'selected')
        self.assertEqual(p['errors'], [])
        self.assertEqual(p['units'], ['src/A.cpp'])
        self.assertEqual(len(p['corpus_units']), 3)
        self.assertEqual([r['path'] for r in p['inactive_units']],
                         ['tests/CommandPanelCrossScreenTest.cpp'])
        self.assertIn('6.4.2', p['inactive_units'][0]['reason'])
        empty = self.manifest(self.plan([]))
        self.assertEqual(self.cli('warnings', '--selection', empty, '--gate'), 0)
        path = self.manifest(p)
        for command in ('warnings', 'tidy'):
            self.assertEqual(self.cli(command, '--selection', path, '--gate'), 0)
            self.assertIn('INACTIVE tests/CommandPanelCrossScreenTest.cpp', self.last_stdout)
            self.assertIn('6.4.2', self.last_stdout)
        p = self.plan(changes=[dict(status='M', old='CMakeLists.txt', path='CMakeLists.txt')])
        self.assertEqual(p['status'], 'full-fallback')
        self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(p['errors'], [])

    def test_r20_absence_and_known_failure_never_attest(self):
        self.configured_scope()
        (self.db.parent / 'quality-coverage.json').unlink()
        p = self.plan()
        self.assertEqual(p['status'], 'error')
        self.assertEqual(p['inactive_units'], [])
        # Even a baseline-known analyzer failure cannot waive planner coverage.
        self.files({'docs/quality-baseline/warnings.json': json.dumps({
            'warnings': [], 'failures': [
                'tests/CommandPanelCrossScreenTest.cpp: no compile-database entry']})})
        self.assertEqual(self.cli('warnings', '--selection', self.manifest(p), '--gate'), 2)

    def test_r21_stale_configuration_and_database(self):
        self.configured_scope()
        paths = ['CMakeLists.txt', 'cmake/QualityCoverage.cmake',
                 'build/CMakeCache.txt', 'build/qt/Qt6WidgetsConfig.cmake',
                 'build/quality-coverage-config.json', 'build/compile_commands.json']
        for name in paths:
            with self.subTest(input=name):
                path = self.root / name
                before = path.read_bytes()
                manifest = self.manifest(self.plan())
                path.write_bytes(before + b'\n ')
                self.assertEqual(self.cli('tidy', '--selection', manifest), 2)
                self.assertTrue(self.plan()['errors'])
                path.write_bytes(before)
        # Creation/removal of metadata also invalidates a saved manifest.
        manifest = self.manifest(self.plan())
        (self.db.parent / 'quality-coverage.json').unlink()
        self.assertEqual(self.cli('warnings', '--selection', manifest), 2)

    def test_r22_active_inactive_conflict(self):
        self.configured_scope()
        rows = json.loads(self.db.read_text())
        duplicate = copy.deepcopy(rows[0])
        duplicate['file'] = str(self.root / 'tests/CommandPanelCrossScreenTest.cpp')
        rows.append(duplicate)
        self.db.write_text(json.dumps(rows))
        self.produce_scope()
        self.assertTrue(any('conflicting' in e for e in self.plan()['errors']))

    def test_r23_invalid_inactive_evidence(self):
        self.configured_scope()
        descriptor = self.db.parent / 'quality-coverage-config.json'
        original = json.loads(descriptor.read_text())
        valid = original['inactive_units'][0]
        variants = [None, ['bad'], [dict(valid, condition='baseline-known')],
                    [dict(valid, observed='6.11.0')], [dict(valid, reason='')],
                    [dict(valid, path='src/B.cpp')], [valid, valid]]
        for inactive in variants:
            with self.subTest(inactive=inactive):
                config = dict(original, inactive_units=inactive)
                descriptor.write_text(json.dumps(config))
                self.produce_scope()
                self.assertTrue(self.plan()['errors'])
        descriptor.write_text(json.dumps(original))
        self.produce_scope()
        for invalid in ('[]', '{', '{}'):
            (self.db.parent / 'quality-coverage.json').write_text(invalid)
            self.assertTrue(self.plan()['errors'])

    def test_r24_inactive_changes_and_genuine_missing_context(self):
        self.configured_scope()
        for source in ('tests/CommandPanelCrossScreenTest.cpp', 'tests/OnlyInactive.h'):
            p = self.plan([source])
            self.assertEqual(p['status'], 'error')
            self.assertTrue(p['inactive_units'])
            for command in ('warnings', 'tidy'):
                self.assertEqual(self.cli(command, '--selection', self.manifest(p), '--gate'), 2)
        self.files({'src/Missing.cpp': 'int missing(){return 0;}\n'})
        self.track()
        p = self.plan()
        self.assertEqual(p['status'], 'error')
        missing = [e for e in p['errors'] if 'src/Missing.cpp' in e]
        self.assertEqual(len(missing), 1)
        self.assertTrue(p['inactive_units'])
        self.assertEqual(self.cli('tidy', '--selection', self.manifest(p), '--gate'), 2)

    def test_r25_nonexistent_header_preflight(self):
        with patch.object(selection, 'scan') as scan:
            p = self.plan(['tests/FaceSelectionTest.h'])
            self.assertEqual(p['status'], 'error')
            self.assertEqual(p['timings']['discovery_seconds'], 0)
            self.assertTrue(any('does not exist' in e for e in p['errors']))
            scan.assert_not_called()
            self.assertEqual(self.cli('warnings', '--selection', self.manifest(p), '--gate'), 2)

    def test_r26_supported_configuration_activates_target(self):
        self.configured_scope()
        original = self.root / 'CMakeLists.txt'
        original.write_text(original.read_text().replace('6.4.2', '6.11.0').replace(
            'set(OPENDESIGNER_QUALITY_CROSS_SCREEN_INACTIVE TRUE)',
            'set(OPENDESIGNER_QUALITY_CROSS_SCREEN_INACTIVE FALSE)\n'
            'add_library(platform_fixture OBJECT tests/CommandPanelCrossScreenTest.cpp)'))
        subprocess.run(['cmake', '-S', str(self.root), '-B', str(self.db.parent)],
                       check=True, capture_output=True, timeout=30)
        self.produce_scope()
        p = self.plan(['tests/OnlyInactive.h'])
        self.assertEqual(p['status'], 'selected')
        self.assertEqual(p['inactive_units'], [])
        self.assertEqual(p['units'], ['tests/CommandPanelCrossScreenTest.cpp'])
        for command in ('warnings', 'tidy'):
            self.assertEqual(self.cli(command, '--selection', self.manifest(p), '--gate'), 0)

    def test_r27_quality_context_prerequisites(self):
        self.configured_scope()
        for extra, message in [([], 'Boost.Multiprecision'),
                (['-DOPENDESIGNER_EXPERIMENT_BOOST_INCLUDE_DIR=/nonexistent'], 'Boost.Multiprecision'),
                (['-DOPENDESIGNER_ENABLE_BOX_SHADOW=OFF'], 'Box Shadow'),
                (['-DCMAKE_EXPORT_COMPILE_COMMANDS=OFF'], 'compile-command')]:
            with self.subTest(extra=extra):
                proc = subprocess.run(['cmake', '-S', str(self.root), '-B', str(self.db.parent),
                    '-DOPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON',
                    '-DOPENDESIGNER_BUILD_TESTS=ON', '-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON',
                    '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON', *extra],
                    text=True, capture_output=True, timeout=30)
                self.assertNotEqual(proc.returncode, 0)
                self.assertIn(message, proc.stdout + proc.stderr)

    def test_r28_inactive_validated_attestation(self):
        self.files({'src/A.h': '#pragma once\ninline int f(){return 7;}\n'})
        self.configured_scope()
        changed = [dict(status='M', old='tests/CommandPanelCrossScreenTest.cpp',
                        path='tests/CommandPanelCrossScreenTest.cpp')]
        # Without the attestation a changed inactive unit is a hard error.
        p = self.plan(changes=changed)
        self.assertEqual(p['status'], 'error')
        self.assertTrue(any('validate its supported configuration' in e for e in p['errors']))
        # With the attestation the unit is accepted, but the plan stays
        # conservative: full-corpus fallback, no errors, unit recorded.
        p = self.plan(changes=changed,
                      inactive_validated=('tests/CommandPanelCrossScreenTest.cpp',))
        self.assertEqual(p['status'], 'full-fallback')
        self.assertEqual(p['errors'], [])
        self.assertEqual(p['units'], ['src/A.cpp', 'src/B.cpp'])
        self.assertEqual(p['inactive_validated'], ['tests/CommandPanelCrossScreenTest.cpp'])
        self.assertTrue(any('validated in its supported configuration' in f
                            for f in p['fallback']))
        # The manifest round-trips through the consumer gates.
        path = self.manifest(p)
        for command in ('warnings', 'tidy'):
            self.assertEqual(self.cli(command, '--selection', path, '--gate'), 0)
        # CLI: select accepts the attestation and reports it.
        out = str(self.root / 'build/validated-selection.json')
        self.assertEqual(self.cli('select', '--only', 'tests/CommandPanelCrossScreenTest.cpp',
                                  '--inactive-validated', 'tests/CommandPanelCrossScreenTest.cpp',
                                  '--out', out), 0)
        self.assertIn('INACTIVE-VALIDATED tests/CommandPanelCrossScreenTest.cpp', self.last_stdout)
        # A validated unit that is not changed is recorded without changing scope.
        p = self.plan(inactive_validated=('tests/CommandPanelCrossScreenTest.cpp',))
        self.assertEqual(p['status'], 'selected')
        self.assertEqual(p['errors'], [])
        self.assertEqual(p['units'], ['src/A.cpp'])
        self.assertEqual(p['inactive_validated'], ['tests/CommandPanelCrossScreenTest.cpp'])

    def test_r29_inactive_validated_unknown_and_misuse(self):
        self.configured_scope()
        # A path that is not a known inactive unit is an error, never a silent
        # no-op waiver: typos and stale attestations must surface.
        for path in ('src/B.cpp', 'tests/Nope.cpp', 'tests/OnlyInactive.h'):
            with self.subTest(path=path):
                p = self.plan(inactive_validated=(path,))
                self.assertEqual(p['status'], 'error')
                self.assertTrue(any('not a known inactive unit' in e for e in p['errors']))
                self.assertEqual(p['inactive_validated'], [])
        # The CLI rejects the flag outside select and surfaces planner errors.
        with self.assertRaises(SystemExit):
            self.cli('warnings', '--inactive-validated', 'tests/CommandPanelCrossScreenTest.cpp')
        self.assertEqual(self.cli('select', '--only', 'src/A.h',
                                  '--inactive-validated', 'src/B.cpp',
                                  '--out', str(self.root / 'build/bad.json')), 2)

    def test_additional_indirection_escaping_stale_generated(self):
        for extra in [ ['@response.rsp'], ['-Xclang', '-load'], ['-Wp,-MD,bad.d'] ]:
            self.database(extra=extra)
            self.assertTrue(self.plan()['errors'])
        self.database()
        with self.assertRaises(ValueError):
            self.plan(['../outside.h'])
        self.files({'src/A.cpp': '#include "Generated.h"\n', 'build/Generated.h': '#include "A.h"\n'})
        self.database(extra=['-Ibuild'])
        p = self.plan();path = self.manifest(p)
        self.files({'build/Generated.h': '// changed\n'})
        self.assertEqual(self.cli('tidy', '--selection', path), 2)


if __name__ == '__main__':
    unittest.main(verbosity=2)
