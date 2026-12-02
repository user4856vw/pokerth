# V11.6 fresh river and expensive continuation validation
4096 fresh tournament seeds, not the discovery cases. Public state
capture as in prior research. 32 fresh conditional draws per
case/range/arm. Fixed exact-unbeatable (no compatible hand beats
hero, ties allowed) subset; privately improved strong hand and
baseline check. Test half pot and 3/4 pot, legal and capped at effective
stack; cap arm diagnostic only. Both candidate gates require positive
pooled 3SE lower bounds for every range/response model and no
individual significantly harmful case. No per-case powered claim,
case clustering by tournament not yet modeled. Vulnerable strong
hands and overbets reported separately, no automatic adoption.
Opponent models: default AI4, two source-derived personality extremes
from LocalPlayer (myDude=3/5 and myDude4=-7/+7), plus two conservative
price-aware response stresses, exact HU equity against hero's public
Power/TopTail posterior. The latter calls/folds without priced bluffs
or raises, uses native default for free action; not a calibrated or
equilibrium opponent. Every villain decision receives only its own
hypothetical cards and public board/actions; no actual hero cards.
Separate sample-specific hidden holdings and runouts from tournament
cards; paired across arms and models, native thread-local randomness
can diverge. First-response and payoff audit intended to expose
stack-cap exploitation. Additional outcome-independent subsample of
costly HU continuations (default AI4 only): call vs fold, public
geometry/hand-class exported for future rule discovery. Do not select
an expensive-call veto from realized outcomes alone. No Android
parity or ICM claim; no live strategy change. 32+32+1 jobs.
