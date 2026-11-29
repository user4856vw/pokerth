# V10 first consistency pass (not complete V10)
Base V9 31047f58c0f4b5f1475a56c55e2ba3967e039a59.

Session 24 hand 16, 2026-11-29 18:45:54 UTC: A-diamond Q-spade,
board J-spade Q-diamond 7-diamond 6-heart 7-spade. At turn pot
3064, proposed half-pot 1532, recorded probe high -18.3456, low -2073.15.
V9 ignored this diagnostic. V10 vetoes an unmodeled provisional
heads-up turn bet only if its existing probe upper endpoint is negative.
This is a checkdown stress veto, NOT proof check dominates in a full
action tree. No change to modeled bets, manual ranges or multiway.

At river pot 7749 including 1621 opponent first all-in bet, call 1621,
required 17.30%. Original exact V8 power EV -183.748, tail -1621.
Opponent AQ reported by human, not in journal; deliberately excluded
from fixtures. V10 tests whether a capped all-in at ordinary bet size
(up to half pot, the upper V9 test size) adds any information about hand
strength. Prior-only power and top-tail ranges are two independent
selection-shape stress variants, not independent data. Reconsider
a V8 veto of a V7 call only if both prior-only EVs are positive and
minimax regret over expanded envelope favors call. No automatic call
merely because price is small. If the earlier actions already exclude
too many hands, this test may retain the fold. A calibrated thin-value,
draw and bluff likelihood still requires representative showdown labels.

All old V9 tests remain. New exact fixture and boundary tests cover
these mechanisms. Earlier simulations of cheap ace calls used a
different trained postflop policy, equal effective stacks, no reraises,
coarse state and approximate action order. Do not copy their EV table
into live calls before validating actual continuation policy. That
preflop optionality work remains open; this is a targeted first pass,
not the full promised V10 architecture.

scripts/kibitzer_proactive_audit.py flags model contradictions and
legacy preflop folds for review, with coverage counts and low finish
counts. No claim a flag establishes a mistake. Do not aggregate
overlapping exports. Completed tournament rank data may span hands
outside the export time window.
