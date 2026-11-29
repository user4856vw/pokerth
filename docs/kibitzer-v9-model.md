# V9: response-aware preflop/terminal river experiments

Base V8 date-range export commit cef53a356f31227458eff5f15d8b42e7a0859b41.
No special-case prohibition of T9, A9, JJ, KJ, or low aces. Previous AA
invariant remains. V8 decisions and all scenario outputs are logged.

## Observed evidence (not simulated results)

The attached V8 export covers UTC 2026-11-28 18:00 to 2026-11-29 06:40,
1123 hand records. scripts/kibitzer_v9_response_counts.py reproduces
counts from complete opponent journals. Restrict to first responses to
a hero first-in full-stack raise, stop when target price changes.
Effective incremental price min(remaining opponent stack, price).
Observed continuation: <=2 BB 11/20; >2..5 BB 11/43;
>5..10 BB 12/58; >10 BB 0/2 (unsupported, no extrapolation).
These stricter counts differ from earlier exploratory counts. Observations
are correlated, policy-selected, sparse and not a population survey.
River heads-up first priced action, no prior commitment, price covered:
<=1/3 pot 1/2 continued, zero raises; >1/3..1/2 pot 26/37 continued,
zero raises; >1/2 pot 39/47 continued, 3 raises (not used).
The complete journal is public opponent actions; hero actions are
reconstructed only from decision snapshots, not claimed to be in the journal.

## Shove model

Sample compatible opponent cards and board from a deck excluding hero.
Use the V8 169-class HU equity ranking as an ordering proxy; unlike the
old short-stack score, this incorporates ace-low straight and suitedness.
Full-deck percentile intervals (1326 combos) are calculated before hero
blockers: top-tail and power selection integrate to the stipulated
continuation frequency, with tied classes integrated by mass.
Use Wilson lower, point, upper response frequencies in each price bucket.
Six observed-frequency scenarios plus three independent top-tail
reference scenarios using the earlier simulation's 258/1326 five-BB
calling width and ten-BB sensitivity widths 10%, 164/1326, 15.2%.
For the <=2BB bucket use the observed Wilson endpoints/point in all
families. These benchmarks reproduce the reported range widths, not
unrecorded exact hand lists. None constitutes a simultaneous confidence
bound or all possible opponent strategies. Calling frequencies not conditioned on
position, prior folds or other callers; folded unknown cards are not
explicitly inferred. No opponent can re-raise into a separate side game
in the simplified model. For each deal, cap hero risk by largest calling
opponent, allocate eligible tiers, credit folded contributions, ties and
uncalled return. Restrict to ordinary first-in no-limp no-raise contexts,
reconciled pot, positive stacks, max incremental call <=10 BB, no dead
folded commitments or sub-blind unsupported side pot. Other cases retain
V8. Existing candidate shoves only: compare maximum regret of shove
(max(0,-lo)) and fold (max(0,hi)) across nine scenarios; veto if shove
regret exceeds fold regret. This extends V8's declared decision criterion
rather than inventing a new threshold; ties retain the existing action. No claim
of optimality vs minraise, ICM or blind-out urgency. The 1.96 factor is
sampling uncertainty only; model risk dominates. Runtime configured MC
count, same seed across scenarios; CI uses 20k per case.

## Simulation-derived evidence (separate from observed journal)

Controlled moderate-tight opponents and stacks in earlier studies
motivate the following executable regression families. Explicit
QQ+,AK; TT+,AQ+; QQ+,AK,A5s,A4s are independent stress hypotheses,
not identified actual opponent ranges. Compare closed HU four-bet
call EV across 20,40,80,120 BB with 8 BB sunk. Only change a live
closed HU call/fold when both this stress family AND V8 empirical
model agree on the sign across their sampling envelopes. No promotion
from raw equity for a non-all-in decision. Test JJ, TT, KJ suited/
offsuit, AQ, A2 suited/offsuit, A5s. Opening shove study tests 2,5,9
opponents, 5 and 10 BB, using both the new data-constrained ranges and
the earlier width-based reference scenarios. Separate opening/threebet
equity benchmarks use 258 and 94 combinations' probability mass with
one to three opponents; include all suited wheel ranks A2s--A5s.
Do not claim numerical equivalence to earlier unrecorded exact ranges.
V9's fourbet detection includes previously executed hero raises when
the engine journal lacks the hero, without changing V7's historical
audit field.
Five exact T9/A9 journal snapshots are included with effective stacks.
Wheel evaluator regression checks ace-low straight vs higher straight,
and confirms suited rank exceeds offsuit. No arbitrary wheel bonus.
Deep-stack optimal open/3bet size and selective wheel bluffing still
require an action tree; no change to legacy opening chart here.

## Terminal river

Compare 1/3 and 1/2 pot bets against a free terminal check only HU after
opponent checked; both stacks cover the proposed size and engine permits
it. 1/3 and 1/2 are the controlled research bet sizes, not magic strength
thresholds. Exact river equity versus uniform and two V8 posterior
priors, continuation via both value-selection shapes and rate endpoints.
Subtract conservative re-raise sensitivity rr_upper*(P+2B), the maximum
lost payout relative to an assumed called branch. Select only positive
worst tested incremental EV; otherwise keep V8 check. No claim that
these sparse response frequencies are calibrated for the particular
board. Existing modeled raises and manual ranges remain untouched.
Multiway river and nonterminal betting, draw-aware response, ICM,
alternative shove/raise EV, and genuine policy-vs-policy tournament
validation are outstanding.

## Verification

Run the new C++ regression executable plus all existing V7/V8 and
date-range tests in CI; APK gate also executes V9 regression. Printed
EV envelopes are model-conditional, not realized results. No claim of
statistical improvement in tournament win rate. Do not copy previous
conversation numerical tables as golden test values: replay the stated
hypotheses and report actual output.
