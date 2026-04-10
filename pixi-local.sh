#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
mkdir -p "${script_dir}/.tmp"

export TMPDIR="${script_dir}/.tmp"

exec pixi "$@"
