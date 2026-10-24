#!/usr/bin/env bash
# usage: scripts/screentest.sh binary
# Screens every trace in ../traces/{SPEC17,Graph/GAP,ai-ml} in parallel
# and prints LLC MPKI per trace. Result saved to results/screen_mpki.txt

set -euo pipefail

bin="${1}"
tag="$(basename "$bin")"
out="results/screen_mpki.txt"
mkdir -p results

ls ../traces/SPEC17/* ../traces/Graph/GAP/* ../traces/ai-ml/* 2>/dev/null | xargs -P"$(nproc)" -I{} scripts/run.sh "$bin" {} screen

{
  printf "%-40s %10s %10s\n" trace demand_mpki total_mpki
  for log in results/logs/"$tag"__*__screen.txt; do
    awk -v name="$(basename "$log" .txt | sed "s/^${tag}__//; s/__screen$//")" '
      /cumulative IPC/          { for (i=1;i<=NF;i++) if ($i=="instructions:") ins=$(i+1) }
      /cpu0->LLC LOAD/          { for (i=1;i<=NF;i++) if ($i=="MISS:") ld=$(i+1) }
      /cpu0->LLC RFO/           { for (i=1;i<=NF;i++) if ($i=="MISS:") rfo=$(i+1) }
      /cpu0->LLC TOTAL/         { for (i=1;i<=NF;i++) if ($i=="MISS:") tot=$(i+1) }
      END {
        if (ins > 0) printf "%-40s %10.2f %10.2f\n", name, (ld+rfo)*1000/ins, tot*1000/ins
        else         printf "%-40s %10s %10s\n", name, "FAILED", "-"
      }' "$log"
  done | sort -k2 -g -r
} | tee "$out"