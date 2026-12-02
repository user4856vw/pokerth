# Paired V11 vs V11.5 headless tournament QA
4096 fresh seeds, 8192 tournaments, 32 shards. Separate process per arm
for deterministic AI4 thread-local RNG initialization; same deal seed
and initial table, subsequent actions can diverge. Actual V11 and V11.5
strategy headers on the prior V10 headless adapter, default AI4, not
an Android-equivalent game runner. V11.5 eligibility replay is unchanged
from the built APK. Collect public-decision rows and hand settlements.
Report paired rank/win/podium/bottom-three/BB differences, opportunity
and intervention counts and all bottom-three hand stack trajectories.
No-op comparisons must match outcomes when no V11.5 veto was executed.
No opponent cards or future board exposed to hero. The simulation owns
the deal internally for settlement, AI4 gets only its own cards.
Known limitations: adapter rules, position and input mapping, blinds,
AI personalities and response behavior need separate equivalence tests;
no ICM, no phone-performance claims. Full-tournament run is exploratory,
not a replacement for the targeted independent holdout; the narrow
V11.5 condition may yield zero observed interventions. Journal inspection
of strategic decision quality and Android replay equivalence follow.
No production edits; build branch remains at verified 0e93fba.
