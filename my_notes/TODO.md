# TODO

New things:
- [X] settle on an MJ + SPPAM version please
  - my MJ change made no real effect (exp: changes)
  - my SPPAM change made no small effect, geomean 1% speedup but upto .5% slowdown on lbm,cc,sssp (exp: changes_sppam)

- [ ] ensure we are tracking hits, misses, accesses, fills etc. properly
  - [ ] ensure each fill is properly logged
  - [ ] ensure pf_snap matches lines correctly
  - [ ] ensure retries are not logged
  - [ ] clarify your mental model of what is to be counted where (see the table in mj_pred_plan.md)

- [ ] rerun all MJ / SPPAM baselines

- [ ] formulate the problem as a multiclass prediction
  - [ ] analyze mj_sppam/mj_spp to understand where it mispredicts, at a high-level
  - [ ] analyze special cases (see notes)
- [ ] remove clamp in MJ and observe variation esp. with sppam; log bypassed prefetches and MPKI --- did i mess it up the first time
  - [ ] see MJ ideas in porting.md

Recall progress:
- [X] wrote mj and sppam
- [X] fixed sppam
- [-] verify mj is reasonable
- [ ] compare sppam with sppam_og and explain drops
- [ ] understand sppam code
- [X] get baseline data
- [ ] make plots and do sanity checks
- [ ] form hypothesis about where MJ can be improved; how is SPPAM interacting with it on graphs, irregular
- [ ] investigate ipt drop in mcf

- [ ] think about what should be logged
- [ ] think about handling late prefetches, misses, etc.
- [ ] add code for it
- [ ] verify we are logging good data

- [ ] write code for computing demand min
- [ ] think about how to analyze
- [ ] write code for analyzing

---
