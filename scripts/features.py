# AUC gain of every prefetcher feature over the PC signature, for KEEP, near reuse and far reuse
# Usage: python3 features.py <log.csv[.gz]>   -> <trace>_features.csv and <trace>_features.png
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

import auc

# Snapshot strings in the log are ';'-separated (see spp_dev.cc and sppam.cc for where they are written):
#   SPP   pf_snap        0 tracked  1 last_offset  2 sig  3 delta  4 c_delta  5 c_sig  6 filter_valid  7 filter_useful
#   SPP   pf_issue_snap  0 conf  1 depth  2 delta  3 sig  4 c_delta  5 c_sig  6 fill (L2/LLC)  7 from_ghr
#   SPPAM pf_snap        0 tracked  1 access_map (hex)  2 prefetch_map (hex)  3 last_block  4 since_last_scrape
#                        5 momentum  6 idle cycles  7 has_prev  8 has_next      (just "0" if the region is not tracked)
#   SPPAM pf_issue_snap  0 dir  1 trigger (binary)  2 predicted (binary)  3 conf (-1 = no table entry)  4 lookaheads
#                        5 curr_useful  6 pattern_useful  7 fill (L2/LLC)  8 scan  9 default


# numbers into a few bins (-1 = missing), so groups don't get tiny
def bucket(col, edges):
    return pd.cut(pd.to_numeric(col, errors="coerce"), edges, labels=False).fillna(-1).astype(int)


# number of 1 bits in a hex map (-1 = no map)
def bits_set(col):
    return col.map(lambda x: bin(int(x, 16)).count("1") if isinstance(x, str) else -1)


# 1 if this line's block is set in the 64-bit region map (-1 = no map)
def own_bit(col, line):
    out = []
    for m, a in zip(col, line):
        if isinstance(m, str):
            out.append((int(m, 16) >> (a % 64)) & 1)
        else:
            out.append(-1)
    return pd.Series(out, index=col.index)


def split(col, n):
    s = col.where(col.fillna("none") != "none").str.split(";", expand=True)
    return s.reindex(columns=range(n))


# * = prefetch accesses only; demand accesses get "none" / -1 (or llconly 0)
def spp_features(d):
    snap = split(d.pf_snap, 8)
    issue = split(d.pf_issue_snap, 8)
    f = {
        # "fill level (L2 / LLC-only) *": issue[6].fillna("none"),
        "confidence *": bucket(issue[0], [-1, 30, 60, 75, 90, 101]),
        # "lookahead depth *": bucket(issue[1], [-1, 0, 1, 3, 1e9]),
        "page in signature table": snap[0].fillna("none"),
        "signature confidence": bucket(snap[5], [-1, 2, 5, 10, 1e9]),
        "filter: useful": snap[7].fillna("none"),
        "llconly *": d.llconly,
    }
    f["llconly + page in ST *"] = d.llconly.astype(str) + "|" + f["page in signature table"].astype(str)
    return f


def sppam_features(d):
    snap = split(d.pf_snap, 9)
    issue = split(d.pf_issue_snap, 10)
    line = d.line_addr.map(lambda a: int(a, 16))
    return {
        # "fill level (L2 / LLC-only) *": issue[7].fillna("none"),
        "confidence *": bucket(issue[3], [-2, 30, 60, 90, 101]),  # from -2 so conf -1 (no table entry) is in the lowest bin
        "direction *": issue[0].fillna("none"),
        "trigger pattern (bits set) *": issue[1].map(lambda x: x.count("1") if isinstance(x, str) else -1),
        "region tracked": snap[0].fillna("none"),
        "access-map density": bucket(bits_set(snap[1]), [-1, 16, 32, 48, 64]),
        # "own block accessed": own_bit(snap[1], line),
        # "own block prefetched": own_bit(snap[2], line),
        "region idle time": bucket(snap[6], [-1, 64, 256, 1024, 1e15]),
        # "has next page link": snap[8].fillna("none"),
    }


path = sys.argv[1]
name = os.path.basename(path).split(".")[0]
d = auc.prepare(path)  # all LLC lookups except writebacks

# SPP and SPPAM logs differ in the number of issue fields (8 vs 10)
issues = d.pf_issue_snap.dropna()
fields = issues[issues != "none"].iloc[0].count(";") + 1
if fields == 8:
    prefetcher, feats = "SPP", spp_features(d)
elif fields == 10:
    prefetcher, feats = "SPPAM", sppam_features(d)
else:
    sys.exit(f"{path}: unknown snapshot format ({fields} issue fields)")
print(f"{name}: {prefetcher} log, {len(d)} accesses ({(~d.demand).sum()} prefetch)")

for f, v in feats.items():
    d[f] = v.astype(str)
d["page bits"] = d.page.astype(str)
d["random bits"] = np.random.default_rng(0).integers(0, 4, len(d)).astype(str)
names = list(feats) + ["page bits", "random bits"]

# far reuse is scored only on accesses that are not near reuse
rest = d[d.near == 0].reset_index(drop=True)
rows = []
for f in names:
    rows.append({"feature": f, "keep": auc.gain(d, f)[0], "near": auc.gain(d, f, "near")[0], "far": auc.gain(rest, f, "far")[0]})
t = pd.DataFrame(rows)
t.round(3).to_csv(f"{name}_features.csv", index=False)

# three bars per feature: keep on top, then near, then far
fig, ax = plt.subplots(figsize=(9, 0.45 * len(t) + 1.2))
y = np.arange(len(t))[::-1]
ax.barh(y + 0.27, t.keep.fillna(0), height=0.25, color="tab:green", label="keep")
ax.barh(y, t.near.fillna(0), height=0.25, color="tab:blue", label="near")
ax.barh(y - 0.27, t.far.fillna(0), height=0.25, color="tab:orange", label="far")
ax.axvline(0, color="black", lw=1)
ax.set_yticks(y, t.feature)
ax.set_xlabel("AUC gain over the PC signature (all accesses; * = prefetch-only feature)")
ax.set_title(name, loc="left")
ax.legend(loc="lower right", frameon=False)
fig.tight_layout()
fig.savefig(f"{name}_features.png", dpi=150)
print(f"wrote {name}_features.csv, {name}_features.png")


# print(d[["line_addr", "pf_snap", "pf_issue_snap"]].head(10).to_string())   # raw snapshot strings
# print(split(d.pf_issue_snap, fields).head(10).to_string())                 # split issue fields
# for f in names: print(f, dict(d[f].value_counts(normalize=True).round(2)))  # how often each feature value occurs
# print(t.round(3).to_string(index=False))                                    # gain table
