#!/usr/bin/env python3
"""Real analyzer controls and the eleven affected compile-database entries."""
from __future__ import annotations

import argparse
import concurrent.futures
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time

NAMES = ('SectionCapCorrespondence.cpp', 'SectionCapCorrespondenceTest.cpp',
         'SectionEvidenceConsumer.cpp', 'SectionFaceDomain.cpp', 'SectionMetamorphicTest.cpp',
         'SectionPrismDomains.cpp', 'SectionPrismDomainsTest.cpp', 'SectionPrismVerifier.cpp',
         'SectionPrismVerifierTest.cpp', 'SectionVerifier.cpp', 'SectionVerifierTest.cpp')
HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--analyzer', required=True, type=Path)
    parser.add_argument('--repo', required=True, type=Path)
    parser.add_argument('--compile-db', type=Path)
    parser.add_argument('--controls-only', action='store_true')
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    started = time.monotonic()
    args.out.mkdir(parents=True, exist_ok=True)
    sys.path.insert(0, str(args.repo / 'tools/quality'))
    import corpus
    if not args.controls_only and args.compile_db is None:
        parser.error('--compile-db is required unless --controls-only is set')
    db = corpus.read_compile_db(str(args.compile_db)) if args.compile_db else {}
    config = str(args.repo / '.clang-tidy')
    receipts = []

    def run(name, command, expected=0, contains=None, cwd=None):
        begin = time.monotonic()
        p = subprocess.run(list(map(str, command)), cwd=cwd, capture_output=True,
                           text=True, timeout=600)
        raw = p.stdout + p.stderr
        (args.out / (name + '.stdout')).write_text(p.stdout)
        (args.out / (name + '.stderr')).write_text(p.stderr)
        passed = p.returncode == expected and (contains is None or contains in raw)
        row = dict(name=name, command=list(map(str, command)), cwd=cwd, exit=p.returncode,
                   expected=expected, contains=contains, passed=passed, seconds=time.monotonic()-begin)
        print(json.dumps(row), flush=True)
        return row

    def tidy(binary, source, flags=()):
        return [binary, '-quiet', '-config-file', config, source, '--', '-std=c++20', *flags]

    stock = '/usr/bin/clang-tidy-18'
    for scope, flags in [('all', ['-checks=*']), ('configured', ['-config-file', config])]:
        before = subprocess.check_output([stock, *flags, '-list-checks'], text=True)
        after = subprocess.check_output([str(args.analyzer), *flags, '-list-checks'], text=True)
        assert before == after, scope + ' checker inventory changed'
        if scope == 'configured':
            assert sum(x.startswith('    ') for x in after.splitlines()) == 243
    minimal = HERE / 'fixtures/null-typeloc.cpp'
    positive = HERE / 'fixtures/positive.cpp'
    receipts.append(run('minimal-compiler', ['clang++-18', '-std=c++20', '-fsyntax-only', minimal]))
    receipts.append(run('minimal-stock', tidy(stock, minimal), expected=-11,
                        contains="ASTMatcher: Processing 'modernize-use-constraints'"))
    receipts.append(run('minimal-patched', tidy(args.analyzer, minimal)))
    for label, binary in [('stock', stock), ('patched', args.analyzer)]:
        receipts.append(run('positive-' + label, tidy(binary, positive),
                            contains='[modernize-use-constraints]'))
    # Detect accidental inclusion of upstream's system-header skip hunk. The
    # visibility flag is only for this synthetic control, never project gates.
    with tempfile.TemporaryDirectory(prefix='opendesigner-nullguard-') as tmp:
        system = Path(tmp) / 'tests'
        system.mkdir()
        (system / 'control.h').write_text(positive.read_text())
        source = Path(tmp) / 'main.cpp'
        source.write_text('#include <control.h>\n')
        command = [args.analyzer, '-quiet', '-system-headers', '-config-file', config,
                   source, '--', '-std=c++20', '-isystem', system]
        receipts.append(run('positive-system-header', command, contains='[modernize-use-constraints]'))

    def translation_unit(name):
        source = str(args.repo / 'tests/experimental' / name)
        entry = db[source]
        flags = corpus.parse_args_for(entry, source)
        compiler = run(name + '-compiler', ['clang++-18', '-fsyntax-only', source, *flags],
                       cwd=entry['directory'])
        analyzer = run(name + '-tidy', [args.analyzer, '-quiet', '-config-file', config,
                       source, '--', *flags], cwd=entry['directory'])
        return compiler, analyzer

    if not args.controls_only:
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            for pair in pool.map(translation_unit, NAMES):
                receipts.extend(pair)
    result = dict(receipts=receipts, passed=sum(x['passed'] for x in receipts),
                  failed=sum(not x['passed'] for x in receipts), seconds=time.monotonic()-started,
                  configured_checks=243, available_checks_equal=True)
    (args.out / 'validation.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: v for k, v in result.items() if k != 'receipts'}))
    return 0 if result['failed'] == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
