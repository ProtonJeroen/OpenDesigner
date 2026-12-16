#!/usr/bin/env bash
# Run as root on Ubuntu 24.04; identical inputs for Containerfile and Actions.
set -euo pipefail
recipe_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
mapfile -t analyzer_packages < <(python3 - "${recipe_dir}/lock.json" <<'PY'
import json, sys
version = json.load(open(sys.argv[1]))['ubuntu_package_version']
for name in ('clang-18', 'clang-tidy-18', 'libclang-18-dev', 'libclang-cpp18',
             'libclang-cpp18-dev', 'libllvm18', 'llvm-18-dev'):
    print(name + '=' + version)
PY
)
[[ "${#analyzer_packages[@]}" == 7 ]]
# Hosted runners may preinstall a newer LLVM18; select the reviewed version explicitly.
apt-get install -y --allow-downgrades --no-install-recommends "${analyzer_packages[@]}"
