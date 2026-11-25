# Prefetcher-Informed Reuse Prediction for Mockingjay

CS683 course project by Sushant Padha. It is a fork of the DPC-4 version of ChampSim. The question is whether state kept by an L2 prefetcher (SPP or SPPAM) can help the Mockingjay LLC replacement policy predict reuse better than the PC alone.

The final policy adds one bit to Mockingjay's PC signature. The bit says whether a prefetch is LLC-only: SPP fills into L2 at path confidence >= 90% and only into the LLC below that. On 10 traces at 50M warmup + 200M instructions with Berti + SPP, this gave a 4.1% geomean speedup over plain Mockingjay and 20.7% lower geomean LLC demand MPKI.

## Setup

We use 1 core, a 3 MB 12-way LLC and one 4800 MT/s DRAM channel (`dpc4/1C.fullBW.baseline.json`). The prefetchers are Berti at L1D and SPP (`spp_dev`) or SPPAM at L2C. For SPPAM we use `berti_plus_minus` and `no_plus_minus`, which behave like plain Berti and no LLC prefetcher but pass SPPAM the same signals as its DPC-4 submission. The LLC policies are LRU, DRRIP and Mockingjay (`replacement/mockingjay`, ported from the authors' code).

## Build and run

Copy `dpc4/1C.fullBW.baseline.json`, set `L2C.prefetcher` to `spp_dev` and `LLC.replacement` to `mockingjay`, then build and run:

```
scripts/build.sh my_config.json
scripts/run.sh bin/<executable_name> <trace> f    # f = 50M warmup + 200M sim, t = 10M + 50M
```

Mockingjay reads these environment variables at startup. All are off by default, so a plain run is the original Mockingjay.

| variable | effect |
|---|---|
| `MJ_LLCONLY=1` | hash the LLC-only bit into the signature of prefetches (the final policy) |
| `MJ_IP0=1` | use a constant instead of the triggering PC in the signature of prefetches (IP-0 vs triggering IP) |
| `MJ_CLEAN=1` | among lines tied for the largest predicted reuse distance, evict a clean one first |

The cache sets `CACHE::llc_only` before each replacement call (`src/cache.cc`). It is true when no upper-level cache waits for the data. Mockingjay reads it through `intern_->llc_only`.

## Logging and analysis

Setting `MJ_LOG=<file>` makes the LLC write one CSV row per lookup and fill on Mockingjay's 64 sampled sets. A row holds the PC, line, Mockingjay's signature and predictions, prefetcher snapshots and the LLC-only bit. `MJ_LOG_ALL=1` logs every set. `MJ_LOG_MODE=pfrd` writes only the reuse distance of each LLC prefetch fill, split by the LLC-only bit. The log code is in `inc/pf_snap.h`.

The scripts in `scripts/` read these logs:

- `optimum.py` replays the logged stream under MIN, Flex-MIN and Demand-MIN and labels each access keep or drop.
- `headroom.py` splits Mockingjay's misses by cause and counts how many demand misses MIN, Flex-MIN and Demand-MIN would avoid.
- `auc.py` scores a feature by the AUC gain over the PC signature for predicting Flex-MIN's keep label (trained on the first half of the log, tested on the second).
- `features.py` runs that test for every SPP and SPPAM feature and plots the gains.

`llclogs/mj_spp/` and `llclogs/mj_sppam/` hold gzipped logs for the 10 traces at 50M + 200M. `llclogs/mj_sppam_short/` holds older 10M + 50M SPPAM logs for 4 traces, and `mj_spp_llconly/` holds 10M + 50M logs with the LLC-only bit in the signature.

## Limits

All results are single-core on 10 traces. The offline analysis covers only the 64 sampled sets. The oracle policies assume prefetches are free and instant, so they ignore latency and DRAM bandwidth.

---

# ChampSim

![GitHub](https://img.shields.io/github/license/ChampSim/ChampSim)
![GitHub Workflow Status](https://img.shields.io/github/actions/workflow/status/ChampSim/ChampSim/test.yml)
![GitHub forks](https://img.shields.io/github/forks/ChampSim/ChampSim)
[![Coverage Status](https://coveralls.io/repos/github/ChampSim/ChampSim/badge.svg?branch=develop)](https://coveralls.io/github/ChampSim/ChampSim?branch=develop)

ChampSim is a trace-based simulator for a microarchitecture study. If you have questions about how to use ChampSim, we encourage you to search the threads in the Discussions tab or start your own thread. If you are aware of a bug or have a feature request, open a new Issue.

# Using ChampSim

ChampSim is the result of academic research. If you use this software in your work, please cite it using the following reference:

    Gober, N., Chacon, G., Wang, L., Gratz, P. V., Jimenez, D. A., Teran, E., Pugsley, S., & Kim, J. (2022). The Championship Simulator: Architectural Simulation for Education and Competition. https://doi.org/10.48550/arXiv.2210.14324

If you use ChampSim in your work, you may submit a pull request modifying `PUBLICATIONS_USING_CHAMPSIM.bib` to have it featured in [the documentation](https://champsim.github.io/ChampSim/master/Publications-using-champsim.html).

# Download dependencies

ChampSim uses [vcpkg](https://vcpkg.io) to manage its dependencies. In this repository, vcpkg is included as a submodule. You can download the dependencies with
```
git submodule update --init
vcpkg/bootstrap-vcpkg.sh
vcpkg/vcpkg install
```

# Compile

ChampSim takes a JSON configuration script. Examine `champsim_config.json` for a fully-specified example. All options described in this file are optional and will be replaced with defaults if not specified. The configuration scrip can also be run without input, in which case an empty file is assumed.
```
$ ./config.sh <configuration file>
$ make
```

# Download DPC-3 trace

Traces used for the 3rd Data Prefetching Championship (DPC-3) can be found here. (https://dpc3.compas.cs.stonybrook.edu/champsim-traces/speccpu/) A set of traces used for the 2nd Cache Replacement Championship (CRC-2) can be found from this link. (http://bit.ly/2t2nkUj)

Storage for these traces is kindly provided by Daniel Jimenez (Texas A&M University) and Mike Ferdman (Stony Brook University). If you find yourself frequently using ChampSim, it is highly encouraged that you maintain your own repository of traces, in case the links ever break.

# Run simulation

Execute the binary directly.
```
$ bin/champsim --warmup-instructions 200000000 --simulation-instructions 500000000 ~/path/to/traces/600.perlbench_s-210B.champsimtrace.xz
```

The number of warmup and simulation instructions given will be the number of instructions retired. Note that the statistics printed at the end of the simulation include only the simulation phase.

# Add your own branch predictor, data prefetchers, and replacement policy
**Copy an empty template**
```
$ mkdir prefetcher/mypref
$ cp prefetcher/no_l2c/no.cc prefetcher/mypref/mypref.cc
```

**Work on your algorithms with your favorite text editor**
```
$ vim prefetcher/mypref/mypref.cc
```

**Compile and test**
Add your prefetcher to the configuration file.
```
{
    "L2C": {
        "prefetcher": "mypref"
    }
}
```
Note that the example prefetcher is an L2 prefetcher. You might design a prefetcher for a different level.

```
$ ./config.sh <configuration file>
$ make
$ bin/champsim --warmup-instructions 200000000 --simulation-instructions 500000000 600.perlbench_s-210B.champsimtrace.xz
```

# How to create traces

Program traces are available in a variety of locations, however, many ChampSim users wish to trace their own programs for research purposes.
Example tracing utilities are provided in the `tracer/` directory.

# Evaluate Simulation

ChampSim measures the IPC (Instruction Per Cycle) value as a performance metric. <br>
There are some other useful metrics printed out at the end of simulation. <br>

Good luck and be a champion! <br>
