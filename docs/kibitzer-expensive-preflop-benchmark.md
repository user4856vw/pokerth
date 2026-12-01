# Expensive preflop continuation study
P0 exploratory research; no new live policy. 14 hand classes (including
observed A3s, ATo, AJs, AQs, AQo, AKo, KJs, KQo, plus AKs and TT-AA
controls), 40/75/125/250BB equal starting stacks, heads-up contested pot
after a 3bet or 4bet, in/out of position, two observed size geometries,
three explicit conditional opponent range hypotheses per bet level.
14*4*2*2*2*3=1344 cells, 500 deals/cell, 672000 total, 32 shards.
Sizes derive from session 27 journal (rounded smaller 4bet to 21BB;
other 4bet 31.5BB, first open 3BB and hero 3bet 9BB; 3bet scenario
hero opens 2.5BB, villain raises to 8.75 or 11.25BB). Three-bet profiles
wide, native AI4 value-threebet range, tight. Four-bet profiles broad,
tight, polarized from V9. These are imposed hypotheses, not observed
posterior frequencies. Ten-player table, one opponent left, real action
order, exact pot ledger, no all-in at snapshot, no hidden info to hero.
The primary comparison is call vs fold **at the current decision**,
already committed chips sunk; evaluate actual V10 continuation with
native AI4 (V11 minraise correction is inapplicable). Measure fold on
flop and later abandonment, but do not infer a bad call just from a
realized loss or later fold. Report existing calls separately from
existing folds. Baseline raises abstain: no relative EV claim versus
raise or shove. 500 samples/cell exploratory, 3-SE intervals
descriptive; multiple comparisons and opponent-model uncertainty,
not an independent validation of a policy. Follow with fresh holdout
for any candidate. Multiway, initial raise vs flat, unequal stacks,
ICM and Android integration are explicitly not tested here.
No intervention-coverage expansion.