# P3 recovery and research closure

Original immutable experiment: 6fd38ab8b1c18f5d322524ba9d6a555c9f753b6f, [run 47329964305](https://github.com/user4856vw/pokerth/actions/runs/47329964305).
All eight continuation shards completed successfully; aggregation failed on a duplicate Python keyword (historical metadata already had paid and paid_bb). This branch repairs only the reporting code, not the simulation. The historical workflow remains scoped to its original branch. Do not rerun it to recover the report.

## Reproduce from archived artifacts, without simulations
Download p3-plan (15838177551) into the working directory; extract the following eight continuation archives into separate directories under results/:
- shard 0: 15838962572
- shard 1: 15839062420
- shard 2: 15839851608
- shard 3: 15838842866
- shard 4: 15838522804
- shard 5: 15839047760
- shard 6: 15839468092
- shard 7: 15839213067

Run `python3 scripts/kibitzer_v117_pair_p3.py report > p3-report.txt` from the directory containing p3-meta.json and results/. Retain the report's completeness assertions and output JSON. No new simulation or policy fitting is necessary.

The previously recovered original data contain 144 public states, 400 distinct legal state/size comparisons, 6,912 supported public-state completions, 76,800 paired action comparisons and zero unsupported draws. Positive mean in all twelve model/prior cohorts: 31/144 nominal one-third-pot, 31/131 nominal half-pot, 25/125 nominal full-pot candidates; 47 distinct states. Zero candidates have every lower 3SE bound above zero. The pilot is stratified, not population weighted. These are exploratory, conditional results; no P3 strategic change is approved. P1/P2/P3 remain research, not production policies.

The V11.7 validated research freeze is 7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e, run 47221789557. Android integration is a separate release activity.
