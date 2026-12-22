"""Conservative changed-file TU selection. No architecture/baseline policy lives here.

Compiler dependency output proves active inclusion; literal traversal also selects
inactive includers. Uncertain discovery broadens scope and never certifies missing
coverage. Manifests are bound to the current checkout, build inputs and toolchain.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

import corpus
import configuration

SCHEMA = 2
SCAN_TIMEOUT = 60.0
DISCOVERY_TIMEOUT = 600.0
INCLUDE_SUFFIXES = {'.h', '.hpp', '.hh', '.hxx', '.inc', '.inl', '.tpp'}
OTHER_CPP = {'.cc', '.cxx', '.c', '.C', '.H', '.cppm', '.ixx'}
ENV_KEYS = ('CPATH', 'CPLUS_INCLUDE_PATH', 'C_INCLUDE_PATH', 'SDKROOT',
            'GCC_EXEC_PREFIX', 'COMPILER_PATH', 'PATH')


def digest(path):
    p = Path(path)
    return hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else 'missing'


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], timeout=30)


def changes_from(root, revision):
    base = git(root, 'merge-base', revision, 'HEAD').decode().strip()
    head = git(root, 'rev-parse', 'HEAD').decode().strip()
    fields = git(root, 'diff', '--name-status', '-z', '--find-renames', base, head).decode().split('\0')
    changes = []
    i = 0
    while i < len(fields) and fields[i]:
        status = fields[i]
        i += 1
        count = 2 if status[0] in 'RC' else 1
        paths = fields[i:i + count]
        if len(paths) != count or not all(paths):
            raise ValueError('invalid NUL-delimited Git change list')
        i += count
        changes.append({'status': status, 'old': paths[0], 'path': paths[-1]})
    return changes, base, head


def _absolute(path, directory):
    return str((Path(directory) / path).resolve())


def read_contexts(db_path):
    """Strict planner reader, independent of the legacy full-corpus DB contract."""
    entries = json.loads(Path(db_path).read_text())
    if not isinstance(entries, list) or not entries:
        raise ValueError('missing or empty compile database; configure/build the reference tree')
    result = {}
    for row in entries:
        if not isinstance(row, dict) or not row.get('file') or not row.get('directory'):
            raise ValueError('compile database entry needs file and directory')
        directory = _absolute(row['directory'], Path(db_path).resolve().parent)
        args = row.get('arguments') if 'arguments' in row else corpus._split_command(row.get('command', ''))
        if not isinstance(args, list) or not args or not all(isinstance(a, str) for a in args):
            raise ValueError('compile database entry needs a nonempty argument vector')
        path = _absolute(row['file'], directory)
        entry = {'directory': directory, 'args': args}
        if entry not in result.setdefault(path, []):
            result[path].append(entry)
    return result


def safe_args(entry, source):
    """Dependency/analyzer arguments with output side effects removed.

    Unsupported indirection is refused, not expanded or interpreted by a shell.
    """
    args = entry['args']
    binary = shutil.which(args[0]) if '/' not in args[0] else _absolute(args[0], entry['directory'])
    if not binary or not re.fullmatch(r'(?:[\w.+-]*-)?(?:g\+\+|gcc|clang\+\+|clang|c\+\+)(?:-[\d.]+)?', Path(binary).name):
        raise ValueError(f'unsupported compiler/wrapper {args[0]!r}')
    out = []
    skip = False
    pairs = {'-o', '-MF', '-MT', '-MQ', '-MJ', '--serialize-diagnostics'}
    for arg in args[1:]:
        if skip:
            skip = False
            continue
        if arg in pairs:
            skip = True
            continue
        if arg in {'-c', '-S', '-E', '-M', '-MM', '-MD', '-MMD', '-MP', '-MG'}:
            continue
        if any(arg.startswith(p) and arg != p for p in ('-o', '-MF', '-MT', '-MQ', '-MJ')):
            continue
        if arg.startswith(('@', '-Wp,', '-X', '-fplugin', '-save-temps', '-ftime-trace', '-fmodules', '-fmodule-', '-include-pch', '-fprofile', '-fdump', '--sysroot', '-isysroot')):
            raise ValueError(f'unsupported dependency argument {arg!r}')
        if not arg.startswith('-') and _absolute(arg, entry['directory']) == source:
            continue
        out.append(arg)
    if skip:
        raise ValueError('missing argument after compiler output option')
    return str(Path(binary).resolve()), out


def dependency_words(text):
    """Read GCC/Clang Make escaping, including spaces, #, backslashes and dollars."""
    text = text.replace('\\\n', '')
    if not text.startswith('quality:'):
        raise ValueError('invalid compiler dependency output')
    words, word, escaped = [], '', False
    for char in text[len('quality:'):]:
        if escaped:
            word += char
            escaped = False
        elif char == '\\':
            escaped = True
        elif char.isspace():
            if word:
                words.append(word.replace('$$', '$'))
                word = ''
        else:
            word += char
    if escaped:
        raise ValueError('incomplete dependency escape')
    if word:
        words.append(word.replace('$$', '$'))
    if not words:
        raise ValueError('empty compiler dependency output')
    return words


def scan(entry, source, timeout):
    binary, args = safe_args(entry, source)
    with tempfile.TemporaryDirectory(prefix='od-header-deps-') as scratch:
        output = Path(scratch) / 'deps.d'
        command = [binary, *args, '-M', '-MT', 'quality', '-MF', str(output), source]
        proc = subprocess.run(command, cwd=entry['directory'], capture_output=True,
                              text=True, timeout=timeout, check=False)
        if proc.returncode:
            raise ValueError(f'dependency compiler exit {proc.returncode}: {proc.stderr.strip()[:500]}')
        return {_absolute(p, entry['directory']) for p in dependency_words(output.read_text())}


def lexical(root, source, entry, active):
    """Conservative per-context reachability, never basename-guess project edges."""
    _, args = safe_args(entry, source)
    normal, quoted, forced = [], [], []
    i = 0
    while i < len(args):
        a = args[i]
        target = None
        for flag, bucket in (('-iquote', quoted), ('-isystem', normal), ('-idirafter', normal), ('-I', normal), ('-include', forced), ('-imacros', forced)):
            if a == flag:
                i += 1
                if i == len(args):
                    raise ValueError(f'missing value for {flag}')
                target = args[i]
            elif a.startswith(flag):
                target = a[len(flag):]
            if target is not None:
                bucket.append(_absolute(target, entry['directory']))
                break
        i += 1
    # Include environment search paths too. Empty components denote cwd.
    for key in ('CPATH', 'CPLUS_INCLUDE_PATH'):
        if key in os.environ:
            normal.extend(_absolute(p or '.', entry['directory']) for p in os.environ[key].split(os.pathsep))
    visited, uncertain = set(), set()
    active_names = {}
    for dependency in active:
        active_names.setdefault(Path(dependency).name, []).append(dependency)
    build_root = Path(entry['directory']).resolve()
    def project_input(path):
        candidate = Path(path).resolve()
        return candidate.is_relative_to(root) or candidate.is_relative_to(build_root)
    pending = [source, *sorted(p for p in active if project_input(p))]
    for f in forced:
        if Path(f).is_file():
            pending.append(f)
        else:
            uncertain.add(f'forced include resolved only by compiler: {f}')
    while pending:
        path = pending.pop()
        if path in visited:
            continue
        visited.add(path)
        try:
            text = Path(path).read_text()
        except OSError as exc:
            if Path(path).is_relative_to(root):
                uncertain.add(f'{path}: cannot read dependency: {exc}')
            continue
        text = re.sub(r'/\*.*?\*/|//[^\n]*', '', text.replace('\\\n', ''), flags=re.S)
        for directive, operand in re.findall(r'^\s*#\s*(include_next|include|import)\s+([^\n]+)', text, re.M):
            literal = re.fullmatch(r'\s*(["<])([^">]+)[">]\s*', operand)
            if directive != 'include' or not literal:
                uncertain.add(f'{path}: {directive} {operand.strip()}')
                continue
            delimiter, name = literal.groups()
            dirs = ([str(Path(path).parent), *quoted] if delimiter == '"' else []) + normal
            candidates = [str((Path(d) / name).resolve()) for d in dirs if (Path(d) / name).is_file()]
            active_matches = sorted(active_names.get(Path(name).name, ()))
            project_candidates = [p for p in candidates if project_input(p)]
            project_matches = [p for p in active_matches if project_input(p)]
            if project_candidates:
                pending.append(project_candidates[0])
            elif len(project_matches) == 1:
                pending.append(project_matches[0])
            elif len(project_matches) > 1:
                uncertain.add(f'{path}: ambiguous dependency resolution for {name}')
            elif candidates or active_matches:
                continue
            else:
                # Compiler-confirmed external includes need no project traversal.
                matches = [p for p in active if p.endswith('/' + name)]
                if matches and all(not Path(p).is_relative_to(root) for p in matches):
                    continue
                uncertain.add(f'{path}: unresolved include {name}')
    return visited, uncertain


def fingerprint(root, db_path, dependencies=()):
    root = Path(root).resolve()
    files = corpus.corpus_paths(str(root))[0]
    paths = {str(root / p) for p in files}
    # Hash project/generated inputs, not every transitive system header reported
    # by -M. Compiler identity, compile flags/database and environment bind those
    # external headers to the current toolchain without rereading gigabytes of SDK.
    paths.update(str(Path(p).resolve()) for p in dependencies
                  if Path(p).resolve().is_relative_to(root))
    paths.add(str(Path(db_path).resolve()))
    paths.update(str(p) for p in configuration.inputs(db_path))
    # Directory inventories catch new untracked/generated headers shadowing includes.
    inventories = {}
    for base in (root / 'src', root / 'tests', Path(db_path).resolve().parent):
        if base.is_dir():
            inventories[str(base)] = sorted(str(p.relative_to(base)) for p in base.rglob('*')
                                            if p.is_file() and p.suffix in INCLUDE_SUFFIXES)
    try:
        revision = git(root, 'rev-parse', 'HEAD').decode().strip()
    except subprocess.SubprocessError:
        revision = None  # Explicit --only also supports the staged corpus manifest.
    return {'revision': revision, 'files': {p: digest(p) for p in sorted(paths)}, 'inventories': inventories,
            'environment': {k: os.environ.get(k) for k in ENV_KEYS}}


def plan(corpus_obj, db_path, *, changes=None, only=None, workers=2,
         scan_timeout=SCAN_TIMEOUT, overall_timeout=DISCOVERY_TIMEOUT,
         inactive_validated=()):
    started = time.monotonic()
    root = Path(corpus_obj.repo_root).resolve()
    changes = changes if changes is not None else [dict(status='M', old=p, path=p) for p in (only or [])]
    units = sorted(p for p in corpus_obj.measured if p.endswith('.cpp') and (root / p).is_file())
    changed = {r['path'] for r in changes if not r['status'].startswith('D')}
    all_names = {r[k] for r in changes for k in ('old', 'path')}
    for p in all_names:
        if Path(p).is_absolute() or '..' in Path(p).parts or not (root / p).resolve().is_relative_to(root):
            raise ValueError(f'change path escapes corpus: {p!r}')
    relevant = {p for p in all_names if Path(p).suffix in INCLUDE_SUFFIXES or
                p.startswith(('src/', 'tests/')) and Path(p).suffix in OTHER_CPP | {'.cpp'}}
    config = {p for p in all_names if p == 'CMakeLists.txt' or p.endswith('.cmake') or p.startswith(('ci/', 'tools/quality/', '.github/')) or p in {'.clang-tidy', 'CMakePresets.json'}}
    report = {'schema': SCHEMA, 'root': str(root), 'changes': changes, 'units': [], 'contexts': {},
              'coverage': {}, 'inactive_units': [], 'corpus_units': units,
              'fallback': [], 'errors': [], 'excluded': sorted(all_names - relevant - config),
              'format_files': sorted(p for p in changed if p in corpus_obj.measured and (root / p).is_file()),
              'dependencies': [], 'status': 'not-applicable'}
    if not relevant and not config:
        report['fingerprint'] = fingerprint(root, db_path)
        report['timings'] = {'discovery_seconds': 0, 'total_seconds': time.monotonic() - started}
        report['integrity'] = integrity(report)
        return report
    errors, fallback = report['errors'], report['fallback']
    headers = sorted(p for p in changed & relevant if Path(p).suffix in INCLUDE_SUFFIXES)
    missing_headers = [p for p in headers if not (root / p).is_file()]
    if missing_headers:
        errors.extend(f'{p}: added/modified header does not exist' for p in missing_headers)
        report['status'] = 'error'
        report['fingerprint'] = fingerprint(root, db_path)
        report['timings'] = {'discovery_seconds': 0, 'total_seconds': time.monotonic() - started}
        report['integrity'] = integrity(report)
        return report
    unsupported = sorted(p for p in relevant if Path(p).suffix in OTHER_CPP or (root / p).is_file() and p not in corpus_obj.measured and Path(p).suffix not in INCLUDE_SUFFIXES)
    if unsupported:
        errors.append(f'unsupported source scope: {unsupported}')
    if config:
        fallback.append('changed build/analyzer inputs: ' + ', '.join(sorted(config)))
    if any(r['status'][0] in 'DRC' and (r['old'] in relevant or r['path'] in relevant) for r in changes):
        fallback.append('removed/renamed source or header')
    if any(Path(p).suffix != '.h' for p in headers):
        fallback.append('include-like extension outside measured header corpus')
    need_scan = bool(headers or fallback)
    selected = set(units) if fallback else set(units) & changed
    contexts = {}
    try:
        contexts = read_contexts(db_path)
        report['inactive_units'] = configuration.read(root, db_path, corpus_obj.measured, contexts)
    except (OSError, ValueError, TypeError, KeyError) as exc:
        errors.append('configuration/compile coverage: ' + str(exc))
    inactive = {row['path'] for row in report['inactive_units']}
    validated = set(inactive_validated)
    # An externally validated unit must be a known inactive unit: a typo or a
    # stale waiver must surface as an error, never silently waive nothing.
    errors.extend(f'inactive-validated path is not a known inactive unit: {p}'
                  for p in sorted(validated - inactive))
    report['inactive_validated'] = sorted(validated & inactive)
    units = [p for p in units if p not in inactive]
    selected.difference_update(inactive)
    for p in sorted(changed & inactive):
        if p in validated:
            # The caller attests the unit was validated in a supported
            # configuration (e.g. a Qt >= minimum CI leg). Stay conservative:
            # the changed set is not provably scoped here, so keep the
            # full-corpus fallback instead of dropping the unit silently.
            fallback.append(f'{p}: changed inactive unit validated in its supported configuration')
        else:
            errors.append(f'{p}: changed translation unit is inactive; validate its supported configuration')
    dependencies, active_by_unit, lexical_by_unit = set(), {}, {}
    deadline = started + overall_timeout
    scan_start = time.monotonic()

    def one(unit):
        absolute = str(root / unit)
        entries = contexts.get(absolute, [])
        active, possible, uncertain, failures = set(), set(), set(), []
        if not entries:
            return unit, active, possible, uncertain, [f'{unit}: missing compile-database context; configure/build the reference tree']
        for entry in entries:
            try:
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise ValueError('overall dependency discovery timeout')
                found = scan(entry, absolute, min(scan_timeout, remaining))
                if absolute not in found:
                    raise ValueError('dependency output omitted translation unit')
                active.update(found)
                graph, unknown = lexical(root, absolute, entry, found)
                possible.update(graph)
                uncertain.update(unknown)
            except (OSError, ValueError, subprocess.SubprocessError) as exc:
                failures.append(f'{unit}: {exc}')
        return unit, active, possible, uncertain, failures

    if need_scan and contexts:
        with ThreadPoolExecutor(max_workers=max(1, min(workers, 4))) as pool:
            for unit, active, possible, uncertain, failures in pool.map(one, units):
                active_by_unit[unit], lexical_by_unit[unit] = active, possible
                dependencies.update(active | possible)
                errors.extend(failures)
                fallback.extend(sorted(uncertain))
                removed = {r['old'] for r in changes if r['status'][0] in 'DR'}
                for reason in uncertain:
                    if ': unresolved include ' in reason:
                        name = reason.split(': unresolved include ', 1)[1]
                        if any(p == name or p.endswith('/' + name) for p in removed):
                            errors.append(f'{unit}: removed header still referenced: {name}')
                if failures:
                    fallback.append(f'{unit}: incomplete dependency discovery')
        for header in headers:
            path = str((root / header).resolve())
            active = sorted(u for u, ds in active_by_unit.items() if path in ds)
            possible = sorted(u for u, ds in lexical_by_unit.items() if path in ds)
            report['coverage'][header] = {'active': active, 'conservative': possible}
            selected.update(active + possible)
            if not active:
                errors.append(f'{header}: unvalidated header (no active includer); add a real consuming TU or supported configuration')
                fallback.append(f'{header}: unvalidated coverage')
    if fallback or errors:
        selected = set(units)
    if not selected:
        errors.append('relevant changes have no translation units')
    for unit in sorted(selected):
        entries = contexts.get(str(root / unit), [])
        if not entries:
            errors.append(f'{unit}: missing compile-database context; configure/build the reference tree')
            continue
        report['contexts'][unit] = []
        for entry in entries:
            try:
                binary, args = safe_args(entry, str(root / unit))
                dependencies.add(binary)
                report['contexts'][unit].append({'directory': entry['directory'],
                                                 'args': [binary, *args, str(root / unit)]})
            except (OSError, ValueError) as exc:
                errors.append(f'{unit}: {exc}')
    report['units'] = sorted(selected)
    report['dependencies'] = sorted(dependencies)
    report['fallback'] = sorted(set(fallback))
    report['errors'] = sorted(set(errors))
    report['status'] = 'error' if errors else ('full-fallback' if fallback else 'selected')
    report['fingerprint'] = fingerprint(root, db_path, dependencies)
    report['timings'] = {'discovery_seconds': time.monotonic() - scan_start,
                         'total_seconds': time.monotonic() - started}
    report['integrity'] = integrity(report)
    return report


def integrity(report):
    return hashlib.sha256(json.dumps({k: v for k, v in report.items()
                                     if k not in {'integrity', 'base', 'head'}},
                                    sort_keys=True).encode()).hexdigest()


def load(path, corpus_obj, db_path):
    report = json.loads(Path(path).read_text())
    root = Path(corpus_obj.repo_root).resolve()
    if report.get('integrity') != integrity(report):
        raise ValueError('selection manifest content mismatch; regenerate selection')
    if report.get('schema') != SCHEMA or report.get('root') != str(root):
        raise ValueError('selection manifest schema/root mismatch')
    if report.get('fingerprint') != fingerprint(root, db_path, report['dependencies']):
        raise ValueError('stale selection manifest; regenerate after configure/build or input change')
    current = ([] if not report['units'] else
               configuration.read(root, db_path, corpus_obj.measured, read_contexts(db_path)))
    if report.get('inactive_units') != current:
        raise ValueError('selection configuration scope mismatch; regenerate selection')
    units = report['units']
    if units != sorted(set(units)) or any(p not in corpus_obj.measured or not p.endswith('.cpp') for p in units):
        raise ValueError('invalid selected translation units')
    if set(units) & {r['path'] for r in current}:
        raise ValueError('inactive translation unit selected')
    if report['status'] not in {'selected', 'full-fallback', 'error', 'not-applicable'}:
        raise ValueError('invalid selection status')
    if not units and report['status'] != 'not-applicable' and not report['errors']:
        raise ValueError('empty relevant selection')
    return report
