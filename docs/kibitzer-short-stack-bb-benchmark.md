# High-resolution short-stack big-blind defence validation
This branch is research only; no APK or live strategy changes. Based on
45eef76103bfb04269446eceae387b34549db604. Reuse its headless V10/native AI4
adapter and conditional ten-seat BTN opening, SB folded, hero BB closes
action. Equal hero/villain starting stacks; no antes. A6s through ATs,
5–15BB inclusive (one-BB grid), raises to 2, 2.5 and 3BB. Price is
incremental 1, 1.5 or 2BB. First two range hypotheses are identical to the
prior study; third predeclared narrower range 77+,AJs+,KQs,AQo+ is
validation-only. It is an adversarial sensitivity hypothesis, not a
claim about observed BTN opening. No actual HU tournament positions,
multiway, limpers, short all-ins, ICM, adaptive telemetry or Android
integration equivalence asserted.

5*11*3*3=495 distinct configurations. For profiles 0/1 each has 1000
discovery and 1000 fresh validation deals, 2000 per cell (16.7 times the
previous 120). Third profile 1000 fresh validation per cell. Total
825000 deals. 32 independent shards. Seeds disjoint from prior study;
one process per cell and split. Full deal sample with hidden opponent
cards used only for opponent policy and settlement. Check deck
permutation, call closes action, chip conservation and payoff bounds.

Primary predeclared candidate: replace a V10 fold with call for A8s/A9s
at 5–10BB facing 2–2.5BB first BTN open, otherwise retain V10. This is
a TEST policy, NOT a production proposal or a fitted cutoff. Include
zero change when the baseline already calls or raises. Main metric is
incremental BB per eligible grid state, equal weights over fixed
strata. Report conditional EV per extra call as secondary; aggregate
variance uses within-cell variances for the fixed-grid policy metric.
Report separately per profile and split. Require positive lower
three-standard-error bound on both original profiles' discovery and
validation and validation-only third profile before even considering
the aggregate candidate for prospective testing. Do not select or tune
depth/hand/size thresholds using validation. Smaller aces, larger
open, above-10 depths and ATs are prespecified exploratory comparisons.
Inspect depth-level holes/negative cells even if aggregate succeeds;
no guarantee positive EV for each cell. Candidate rule need not survive
all stress hypotheses to be interesting, but failing stress prevents
automatic promotion. A new narrower candidate requires new heldout seeds.
Report actual baseline calls as controls; raises not compared.
Sampling intervals address deal variability only. No tournament rank,
ICM, real-world mixture weights or proof of policy smoothness.