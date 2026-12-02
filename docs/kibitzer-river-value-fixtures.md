# P0 strong-hand value extraction: first river fixtures
Source: session 28 export, 2026-12-02T01:17:56Z (3d3s set, board Jh
8d Ts 3h 5c, pot 580, stacks 4720/432), and 01:35:36Z (JsQh trips,
board 5c Qs 7s Qc 3d, pot 800, stacks 4560/4590). River action is
before the recorded opponent check: exclude it from the prior.
Preserve relevant villain action history, exact public cards and
contributions. Folded players' stacks are synthetic; their cards are
irrelevant to the HU river. Full legal 990 opponent combinations per
case, three weighting hypotheses (uniform and V8 Power/TopTail).
Check vs 1/3, 1/2, 3/4 pot and effective-stack cap, legal sizing.
8 fresh RNG replicates per arm; 79,200 arm outcomes (15,840 paired
holding/replicate states). Separate processes for arms to avoid inherited
AI4 thread-local RNG; same holding and starting seed across alternatives.
Use actual native AI4 reply and V10 subsequent action policy, including
opponent bets after check and possible raises after lead. Check is not
automatically a showdown. Do not select an action with knowledge of
the sampled holding. Means weighted across exact holdings, sampling
SE across 8 replicate means only; descriptive and not model confidence.
Default AI4 personality and headless adapter, selected historical
fixtures, not generalizable evidence. No live policy or APK edits.
Explicit check-raise alternative, additional personalities, board
textures, IP controls, multiway and earlier streets follow separately.
