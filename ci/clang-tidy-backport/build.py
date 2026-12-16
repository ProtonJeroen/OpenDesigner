#!/usr/bin/env python3
"""Relink pinned Ubuntu clang-tidy with only the PR92019 null-TypeLoc guard.

No checker is removed. All module archive members are linked; the resulting check
inventories must equal stock, including checks outside the project configuration.
Network inputs and generated checker source are verified before compilation.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import time

HERE = Path(__file__).resolve().parent
LLVM = Path('/usr/lib/llvm-18')
PACKAGES = ('clang-18', 'clang-tidy-18', 'libclang-18-dev', 'libclang-cpp18',
            'libclang-cpp18-dev', 'libllvm18', 'llvm-18-dev')


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def run(command, **kwargs):
    print('+', shlex.join(map(str, command)), flush=True)
    return subprocess.run(list(map(str, command)), check=True, **kwargs)


def output(command):
    return subprocess.check_output(list(map(str, command)), text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix', type=Path, required=True)
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--source-cache', type=Path)
    args = parser.parse_args()
    started = time.monotonic()
    lock = json.loads((HERE / 'lock.json').read_text())
    if platform.machine() != 'x86_64':
        raise SystemExit('reference analyzer is pinned to Ubuntu 24.04 amd64')
    for package in PACKAGES:
        version = output(['dpkg-query', '-W', '-f=${Version}', package])
        if version != lock['ubuntu_package_version']:
            raise SystemExit(f'{package}: expected {lock["ubuntu_package_version"]}, got {version}')
    if digest(HERE / 'null-typeloc.patch') != lock['patch_sha256']:
        raise SystemExit('backport patch checksum mismatch')
    header = LLVM / 'include/clang-tidy/modernize/UseConstraintsCheck.h'
    if digest(header) != lock['header_sha256']:
        raise SystemExit('installed checker header differs from pinned upstream header')

    work = args.build_dir.resolve()
    work.mkdir(parents=True, exist_ok=True)
    source = work / 'UseConstraintsCheck.cpp'
    pristine = work / 'UseConstraintsCheck.cpp.pristine'
    cached = args.source_cache / 'UseConstraintsCheck.cpp' if args.source_cache else None
    if cached and cached.is_file():
        shutil.copyfile(cached, pristine)
    elif not pristine.is_file():
        url = ('https://raw.githubusercontent.com/llvm/llvm-project/'
               + lock['llvm_commit'] + '/clang-tools-extra/clang-tidy/modernize/UseConstraintsCheck.cpp')
        run(['curl', '--fail', '--location', '--retry', '3', '--connect-timeout', '20',
             '--max-time', '180', '--output', pristine, url])
    if digest(pristine) != lock['source_sha256']:
        raise SystemExit('upstream source checksum mismatch')
    original = pristine.read_text()
    needle = '    TheType = Dep.getQualifierLoc().getTypeLoc();\n'
    assert original.count(needle) == 1
    corrected = original.replace(needle, needle + '    if (TheType.isNull())\n      return std::nullopt;\n')
    # The patch must describe exactly this two-line insertion, with zero other edits.
    import difflib
    delta = ''.join(difflib.unified_diff(original.splitlines(True), corrected.splitlines(True),
                                        fromfile='a/UseConstraintsCheck.cpp', tofile='b/UseConstraintsCheck.cpp'))
    if delta != (HERE / 'null-typeloc.patch').read_text():
        raise SystemExit('patch does not equal the exact null-guard-only source delta')
    source.write_text(corrected)
    if digest(source) != lock['patched_source_sha256']:
        raise SystemExit('patched source checksum mismatch')

    modules = sorted((LLVM / 'lib').glob('libclangTidy*Module.a'))
    modernize = LLVM / 'lib/libclangTidyModernizeModule.a'
    assert modernize in modules
    libraries = modules + [LLVM / ('lib/libclangTidy' + name + '.a') for name in ('', 'Main', 'Utils')]
    libraries += [LLVM / 'lib/libclangIncludeCleaner.a', LLVM / 'lib/libclang-cpp.so.18.1', LLVM / 'lib/libLLVM.so']
    inputs = {
        'identity': lock['identity'], 'lock': lock,
        'builder_sha256': digest(__file__), 'main_sha256': digest(HERE / 'main.cpp'),
        'patched_source_sha256': digest(source),
        'library_sha256': {x.name: digest(x) for x in libraries},
        'compiler_sha256': digest('/usr/bin/clang++-18'),
        'package_versions': {x: lock['ubuntu_package_version'] for x in PACKAGES},
    }
    prefix = args.prefix.resolve()
    manifest_path = prefix / 'provenance.json'
    binary = prefix / 'bin/clang-tidy'
    if manifest_path.exists() and binary.exists():
        existing = json.loads(manifest_path.read_text())
        if (existing['inputs'] != inputs or existing['binary_sha256'] != digest(binary)
                or digest(binary) != lock['binary_sha256']):
            raise SystemExit('cached analyzer provenance/checksum mismatch; use a distinct prefix')
        print('verified cached analyzer:', binary, digest(binary))
        return

    # Hosted runners also install newer GCC versions. Use the same libstdc++
    # headers and link inputs as the Ubuntu 24.04 reference container.
    driver = ['clang++-18', '--gcc-install-dir=/usr/lib/gcc/x86_64-linux-gnu/13']
    flags = shlex.split(output(['llvm-config-18', '--cxxflags']))
    flags += ['-O2', '-DNDEBUG', '-ffile-prefix-map=' + str(work) + '=/usr/src/opendesigner-clang-tidy']
    obj = work / 'UseConstraintsCheck.cpp.o'
    run([*driver, *flags, '-I' + str(header.parent), '-c', source, '-o', obj])
    local_archive = work / modernize.name
    shutil.copyfile(modernize, local_archive)
    members = output(['ar', 't', modernize]).splitlines()
    if members.count(obj.name) != 1:
        raise SystemExit('expected exactly one original UseConstraintsCheck archive member')
    run(['ar', 'rD', local_archive, obj])
    # Verify archive replacement changes exactly the intended member's contents.
    assert output(['ar', 't', local_archive]).splitlines() == members
    for member in members:
        if member == obj.name:
            continue
        assert subprocess.check_output(['ar', 'p', modernize, member]) == subprocess.check_output(['ar', 'p', local_archive, member]), member
    main_obj = work / 'main.o'
    run([*driver, *flags, '-c', HERE / 'main.cpp', '-o', main_obj])
    linked = work / 'clang-tidy'
    replaced = [local_archive if x == modernize else x for x in modules]
    run([*driver, main_obj, '-o', linked, '-Wl,--start-group',
         '-Wl,--whole-archive', *replaced, '-Wl,--no-whole-archive',
         *[x for x in libraries if x not in modules], '-Wl,--end-group'])
    stock = output(['/usr/bin/clang-tidy-18', '-checks=*', '-list-checks'])
    patched = output([linked, '-checks=*', '-list-checks'])
    if stock != patched:
        raise SystemExit('available checker inventory differs from stock clang-tidy')
    expected = lock.get('binary_sha256')
    if expected and digest(linked) != expected:
        raise SystemExit('built binary differs from pinned reference SHA256')
    binary.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(linked, binary)
    binary.chmod(0o755)
    manifest = {'inputs': inputs, 'binary_sha256': digest(binary),
                'build_seconds': time.monotonic() - started,
                'all_checks_sha256': hashlib.sha256(stock.encode()).hexdigest(),
                'version': output([binary, '--version'])}
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + '\n')
    print(json.dumps(manifest, indent=2, sort_keys=True), flush=True)


if __name__ == '__main__':
    main()
