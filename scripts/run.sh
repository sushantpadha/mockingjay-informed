#!/usr/bin/env bash
# usage: scripts/run.sh [-l] <binary> <trace> [t|f]
#   -l   also print output to the terminal (still saved to the log)
# t = 10M+50M, f = 50M+200M

usage() {
  echo "usage: $0 [-l] [-h] <binary> <trace> [t|f]"
  echo "  -l       also print output to the terminal (still saved to the log)"
  echo "  -h       show this help"
  echo "  binary   ChampSim binary to run"
  echo "  trace    trace file"
  echo "  mode     t = 10M warmup + 50M sim, f = 50M + 200M (default: f)"
  echo "log: results/logs/<binary>__<trace>__<mode>.txt"
}

show=0
while getopts "lh" opt; do
  case "$opt" in
    l) show=1; echo "print as well" ;;
    h) usage; exit 0 ;;
    *) usage; exit 1 ;;
  esac
done
shift $((OPTIND - 1))
[ $# -ge 2 ] || { usage; exit 1; }

bin="$1"; trace="$2"; mode="${3:-f}"
if [ "$mode" = t ]; then w=10000000; i=50000000; else w=50000000; i=200000000; fi
name="$(basename "$bin")__$(basename "$trace" | sed 's/\.\(champsimtrace\|trace\)\..*//')__$mode"
mkdir -p results/logs
log="results/logs/$name.txt"

if [ "$show" -eq 1 ]; then
  "$bin" -w "$w" -i "$i" "$trace" 2>&1 | tee "$log"
else
  "$bin" -w "$w" -i "$i" "$trace" > "$log" 2>&1
fi

