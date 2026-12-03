# Exact river response-tree research pilot
512 new tournament seeds, separate from both previous experiments.
Compare same public HU strong-check snapshots against original
64/64 MC selection and independent validation. No hidden cards
from tournament passed to either selector. Board-only rank cache
has C(47,2)=1081 pairs; conditional villain support C(45,2)=990.
Native two unknown-VPIP ranges from actual AI4 code. Sorted rank
and per-card indexes give exact wins/ties and denominator by
inclusion-exclusion, checked against brute force for every pair
on one board per shard. Preserve exact native bluff branch
probabilities (uniform integer 1..100), price/raise formulas,
personality extremes and empty-range fallback; replace equity
sampling with exact range equity. Two action-aware stress
models use original empirical posterior conditioned on the
hypothetical villain's own cards; still expensive, deliberately
unoptimized for this pilot. Hero continuation uses V11.5 priced
logic with exact uniform river equity (990 combinations, no fake
sample count). Node actor state, ledger and legal-action semantics
copied from existing headless adapter; settlement uses that
adapter and integer tie allocation. Group public actions,
reuse hero decisions, integrate response branches for every
compatible holding. Assert no opponent cards in hero decision
state, per-holding terminal mass 1, legal chips, rank index oracle.
Compute all five arm EVs for 5 models and dot with 3 prior weights.
Select largest minimum positive exact delta (roundoff tolerance
only); unlike MC rule, no conditional sampling SE exists here.
This may select more cases and is not the frozen production
candidate. Test its decisions with untouched MC split 1 (seven
models); report differences, agreement, coverage, downside and
cluster 3SE intervals. Timing per case and shard on CI; MC time
includes both selection and validation, exact time selection
only; compare transparently, no phone claim. Native equity
sampling variability and copied adapter may cause differences.
Prototype not GTO; no arbitrary new strategic sizing or thresholds,
no production changes. Stress posterior memoization and
shared live-engine parity remain further engineering tasks.
