# First paired V11/V11.5 headless release evaluation
4096 fresh seeds, 8192 tournament executions, 32 shards. Actual V11 and
V11.5 headers from release 0e93fba, on the older headless adapter from
holdout branch 2256e5d. Both arms include V11; only candidate applies
V11.5. Candidate eligibility evaluated in both arms. One process per
seed and arm to isolate native AI4 thread-local RNG. Each hand has a
deterministic deck seed, but actions can diverge and RNG consumption
can change. No hidden cards to policy: hero snapshot uses own cards,
visible board, public action journal and ledger. Opponent AI4 sees its
own cards. Record all decisions and hand stack transitions, flag
expensive calls, strong-hand free checks, AA/free-check folds and
in-model adverse calls/probes. Export all bottom-three histories and
flagged decisions; diagnostic flags are not conclusive strategic errors.
No Android parity claim: inherited adapter approximates gamehandler
and engine legality/settlement, AI4 default personality, blind schedule,
no full GUI response machinery; tie finish handling approximate.
This is the first throughput/coverage measurement, not a 3SE power
guarantee. V11.5 is intentionally very narrow, so zero interventions
is possible; do not infer superiority or safety beyond tested scope.
Next step: exact journal replay parity and shared decision interface.
No production policy change in this branch.
