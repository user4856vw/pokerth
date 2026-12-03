# Exact-tree optimization and prospective tournament experiment
Parent 47046958500: 88 snapshots, 20 exact interventions vs one MC,
17/21 positive 3SE bounds, ~771ms exact selection per case on Linux.
No Android performance claim or production promotion.
 
Optimization: precompute board-compatible ranks on every street,
stable sort once; preserve all empirical posterior likelihoods,
normalization and tied-rank integration. Cache posterior equity by
shape, sufficient sequence of (street, training context, aggression)
and hypothetical opponent holding. This is equivalent to the original
model's information use, not a new likelihood fit; the original
empirical posterior did not condition on exact bet size beyond the
price context. The native AI4 odds and response tree are unchanged.
No actual hero cards in hypothetical villain range computations.
 
Preflight: recover the 16 immutable exact-tree pilot snapshot artifacts.
Rebuild both original and optimized programs on the same runner;
verify rank-index brute-force oracle, every action EV, chosen arm and
worst-model margin against original and persisted outputs. Gate:
all pilot cases present, no decision mismatches, absolute EV differences
<=1e-9 BB (floating-point roundoff tolerance), optimized cumulative
per-case solve time not greater than original. Report per-case and
process timings and peak RSS. No arbitrary strategic threshold.
 
Only after preflight passes: 32768 matched fresh tournament pairs
(65536 executions, seed args 0..32767 in new 2600000000 domain).
128 shards, 256 pairs/shard. Baseline V11.5 computes exact selector
in shadow only; candidate applies exact leads or conditional check
plans, then uses exact river continuation for that hand as modeled.
Clear all pending plans and exact continuation at hand boundaries.
No BB correction or unrelated strategy changes. Record actual leads,
forced calls/raises and unavailable raises separately from intent.
Only public state crosses solver boundary. Use same headless adapter,
matched deals, separate native processes, default AI4. Native RNG
may diverge after changed actions; paired outcomes not exact common
random numbers. All changed bottom-three finishes and baseline bottom
three journals retained. Independent case-level validation: on all
baseline captured river cases (including no-op zeros), replay selected
arms vs original check on split 1, 3 priors/7 response models, 64 draws.
The exact selector sees none of these draws. Cluster by tournament,
report unchanged gate (21 positive 3SE lower bounds, no significant
harm); report tournament win/top3/bottom3/rank/BB paired intervals.
Statistical replication of exact selector and tournament evidence are
separate. No automatic APK or claim of improved win rate if CI
interval overlaps zero. Headless/Android parity, ICM, responsiveness
on device, and additional opponent families remain release blockers.

## Verified feasibility and orchestration recovery
Run 47058404765, job 144087897778: all 88 cases, 6600 records,
zero EV or action differences; 9.264x same-runner speedup,
median 78.970 ms, maximum 184.230 ms, peak RSS 4940 vs 4780 kB.
Before scaling, correct journal reducer: historical G rows lack a
version field and must not enter the versioned D/H/X/Y parser.
Reuse the successfully completed immutable feasibility summary and
cancel the obsolete tournament attempt by explicit run ID. No solver,
tournament parameter, or statistical change; corrected workflow adds
concurrency to avoid duplicate workloads. G lines are not required for
river or bottom-three review; preserve D/H/X/Y and S records.
