# Where do Mockingjay's LLC misses come from, and how many demand misses could an offline policy avoid?
# Usage: python3 headroom.py <log.csv[.gz]> [<log.csv[.gz]> ...]   -> miss_sources.png
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

import optimum

MISSES = "demand"  # misses to split by cause: "demand", "prefetch" or "all"
HEADROOM = True    # also replay MIN, Flex-MIN and Demand-MIN on demand misses (slow)

CAUSES = ["evicted", "bypassed prefetch", "bypassed demand", "first touch"]
COLORS = {"evicted": "#1f77b4", "bypassed prefetch": "#ff7f0e", "bypassed demand": "#d62728", "first touch": "#7f7f7f"}


# Count misses by what last happened to the missing line (one of CAUSES).
# Only M rows count: a G row merges into a fetch already in flight, which an offline policy sees as a hit.
def miss_sources(path, which=MISSES):
    log = pd.read_csv(path, dtype={"line_addr": str, "victim_addr": str})
    last_event = {}  # line -> "in cache" or one of CAUSES
    fetch_type = {}  # line -> access type of the miss that started its fetch
    count = dict.fromkeys(CAUSES, 0)

    for kind, line, access, victim in zip(log.kind, log.line_addr, log.type, log.victim_addr):
        if kind in ("M", "G") and access != "W":
            if which == "all":
                wanted = True
            elif which == "prefetch":
                wanted = access == "P"
            else:
                wanted = access != "P"
            if kind == "M" and wanted:
                count[last_event.get(line, "first touch")] += 1
            fetch_type.setdefault(line, access)
        elif kind == "F":
            last_event[line] = "in cache"
            fetch_type.pop(line, None)
            if isinstance(victim, str):
                last_event[victim] = "evicted"
        elif kind == "B":
            if fetch_type.pop(line, None) == "P":
                last_event[line] = "bypassed prefetch"
            else:
                last_event[line] = "bypassed demand"
    return count


# Share of Mockingjay's demand misses that each offline policy avoids
def print_headroom(paths, names):
    print("\noffline policies, demand misses avoided vs Mockingjay:")
    for path, name in zip(paths, names):
        actual = sum(miss_sources(path, "demand").values())
        log = optimum.load(path)
        avoided = {policy: 1 - optimum.label(log, policy) / actual for policy in ["min", "flex", "demand"]}
        print(f"  {name:10s} MJ {actual:6d}  " + "  ".join(f"{p} {v:4.0%}" for p, v in avoided.items()))


# One stacked bar per log; with prefetch_share, "P=NN%" on top of each bar
def plot(pct, prefetch_share=None, out="miss_sources.png"):
    fig, ax = plt.subplots(figsize=(8, 4))
    bottom = np.zeros(len(pct))
    for cause in CAUSES:
        ax.bar(pct.index, pct[cause], 0.7, bottom=bottom, color=COLORS[cause], label=cause)
        bottom += pct[cause].to_numpy()
    if prefetch_share is not None:
        for i, share in enumerate(prefetch_share):
            ax.text(i, 101, f"P={share:.0f}%", ha="center", va="bottom", fontsize=8)
    ax.set_ylim(0, 100 if prefetch_share is None else 110)
    ax.set_yticks([0, 25, 50, 75, 100])
    ax.set_ylabel(f"% of Mockingjay's {MISSES} LLC misses")
    ax.tick_params(axis="x", rotation=30)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=4, frameon=False, fontsize=9)
    fig.tight_layout()
    fig.savefig(out, dpi=200)
    print(f"wrote {out}")


if __name__ == "__main__":
    paths = sys.argv[1:]
    names = [Path(p).name.split(".csv")[0] for p in paths]

    counts = pd.DataFrame([miss_sources(p) for p in paths], index=names)[CAUSES]
    misses = counts.sum(axis=1)
    pct = 100 * counts.div(misses, axis=0)
    print(f"{MISSES} misses by cause (%):")
    print(pd.concat([misses.rename("misses"), pct.round(1)], axis=1).to_string())

    prefetch_share = None
    if MISSES == "all":
        prefetch = [sum(miss_sources(p, "prefetch").values()) for p in paths]
        prefetch_share = 100 * pd.Series(prefetch, index=names) / misses
        print("prefetch misses (% of all):")
        print(prefetch_share.round(1).to_string())

    if HEADROOM:
        print_headroom(paths, names)
    plot(pct, prefetch_share)
