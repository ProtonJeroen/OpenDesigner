"""Validate build-generated evidence of intentionally inactive configured targets.

Missing commands, dependencies or baseline-known failures never imply inactivity.
CMake produces the descriptor at configure time and binds it after generation.
"""
import json
from pathlib import Path
import hashlib
import re


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def metadata_path(db_path):
    return Path(db_path).resolve().parent / 'quality-coverage.json'


def inputs(db_path):
    """Fingerprint metadata even when absent; stale/malformed evidence cannot hide."""
    path = metadata_path(db_path)
    files = {path, path.with_name('quality-coverage-config.json'),
             path.with_name('CMakeCache.txt')}
    if path.is_file():
        try:
            data = json.loads(path.read_text())
            hashes = data.get('input_hashes', {}) if isinstance(data, dict) else {}
            if isinstance(hashes, dict):
                files.update(Path(p) for p in hashes)
        except (ValueError, TypeError):
            pass  # The planner reports invalid metadata; hash its actual bytes.
    return files


def read(root, db_path, measured, contexts):
    path = metadata_path(db_path)
    if not path.exists():
        return []
    data = json.loads(path.read_text())
    descriptor = path.with_name('quality-coverage-config.json')
    config = json.loads(descriptor.read_text())
    if not isinstance(data, dict) or not isinstance(config, dict):
        raise ValueError('configuration coverage must contain JSON objects')
    if (data.get('schema') != 1 or config.get('schema') != 1
            or data.get('root') != str(root)
            or data.get('compile_database') != str(Path(db_path).resolve())
            or data.get('compile_database_sha256') != digest(db_path)):
        raise ValueError('stale or invalid configuration coverage; configure/build this tree')
    for key in ('schema', 'root', 'compile_database', 'inputs', 'inactive_units'):
        if data.get(key) != config.get(key):
            raise ValueError('configuration coverage differs from configured descriptor')
    hashes = data.get('input_hashes')
    paths = config.get('inputs')
    if not isinstance(paths, list) or not all(isinstance(p, str) and Path(p).is_absolute() for p in paths):
        raise ValueError('invalid configuration coverage input paths')
    expected = set(paths) | {str(descriptor)}
    cache = path.with_name('CMakeCache.txt')
    toolkit = re.search(r'^Qt6Widgets_DIR:[^=]+=(.+)$', cache.read_text(), re.M)
    if not toolkit:
        raise ValueError('configuration coverage lacks the configured Qt Widgets directory')
    toolkit_dir = Path(toolkit[1])
    required = {str(toolkit_dir / 'Qt6WidgetsConfig.cmake'),
                str(toolkit_dir / 'Qt6WidgetsConfigVersion.cmake'),
                str(root / 'CMakeLists.txt'), str(root / 'cmake/QualityCoverage.cmake'),
                str(root / 'cmake/WriteQualityCoverage.cmake'),
                str(path.with_name('CMakeCache.txt'))}
    if not isinstance(hashes, dict) or set(hashes) != expected or not required <= expected:
        raise ValueError('configuration coverage is missing configure input evidence')
    for name, recorded in hashes.items():
        if not Path(name).is_file() or recorded != digest(name):
            raise ValueError(f'stale configuration coverage input: {name}; configure/build this tree')
    inactive = data.get('inactive_units')
    if not isinstance(inactive, list):
        raise ValueError('invalid inactive-unit inventory')
    seen = set()
    for row in inactive:
        if not isinstance(row, dict):
            raise ValueError('invalid inactive-unit record')
        unit = row.get('path')
        if (unit != 'tests/CommandPanelCrossScreenTest.cpp' or unit not in measured
                or unit in seen
                or str(root / unit) in contexts):
            raise ValueError(f'invalid or active/inactive conflicting unit: {unit}')
        # Only an explicit toolkit minimum is currently supported. Never accept
        # a free-form reason as a waiver for a missing dependency or command.
        def version(value):
            if (not isinstance(value, str) or not value or len(value.split('.')) > 3
                    or not all(p.isdigit() for p in value.split('.'))):
                raise ValueError('invalid inactive-unit toolkit version')
            return tuple(map(int, value.split('.'))) + (0,) * (3-len(value.split('.')))
        if (row.get('condition') != 'qt-widgets-minimum'
                or row.get('minimum') != '6.11'
                or version(row.get('observed')) >= version(row['minimum'])
                or not isinstance(row.get('reason'), str) or not row['reason'].strip()):
            raise ValueError(f'unsupported inactive-unit condition: {unit}')
        seen.add(unit)
    return inactive
