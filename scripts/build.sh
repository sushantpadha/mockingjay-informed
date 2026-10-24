#!/usr/bin/env bash
# usage: scripts/build.sh <config.json>
set -euo pipefail

usage() {
  echo "usage: $0 [-h] <config.json>"
  echo "  runs ./config.sh <config.json>, then make -j\$(nproc)"
  echo "  -h   show this help"
}

case "${1:-}" in -h|--help) usage; exit 0 ;; esac
[ $# -eq 1 ] || { usage; exit 1; }
./config.sh "$1"
make -j"$(nproc)"

name=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("executable_name","champsim"))' "$1")
printf '\033[32mbinary: %s\033[0m\n' "$(realpath bin/"$name")"
