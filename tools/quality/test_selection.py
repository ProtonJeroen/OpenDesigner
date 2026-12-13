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
        with patch.object(quality, 'repo_root', return_value=str(self.root)), \
                redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            return quality.main([*args, '--compile-db', str(self.db)])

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
