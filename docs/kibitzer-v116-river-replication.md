# Frozen response-aware river policy replication
Parent experiment 47042981469: 22 selections among 796 snapshots,
13/21 positive 3SE lower bounds, all positive mean estimates.
No change to benchmark C++ or original Python selection/reduction.
Fresh seed arguments 100000..132767, independent of previous 0..4095.
32768 tournaments; 128 collection and 128 replay shards plus aggregate.
Original 64 selection/64 validation draws, same five candidate strategies,
3 priors, 5 selection/7 validation response models and unchanged gate.
Original selection reducer runs locally per shard. Merge its case CSVs
with identical tournament cluster formula, verify complete unique
tournament seeds, case/model rows. This avoids uploading tens of
millions of raw draws; retain public snapshots and per-case validation
statistics, reproducible from code and seeds. Native RNG ordering within
a shard differs with partitioning; no claim of common response RNG.
Report selected cases and distinct tournaments, not just check-raise
intent as an executed raise. A failed gate does not authorize relaxing it.
No release changes. Timing is CI only.

## Infrastructure recovery
Original run 47046389577: all 128 collection jobs succeeded and all
128 unexpired snapshot artifacts verified via paginated REST listing.
Replay requested the old response-snapshots-* name, not the uploaded
response-replication-snapshots-* name. No replay executed.
Resume workflow downloads original immutable collection artifacts by
explicit run ID using actions:read and github.token. Verify 256 expected
unique seeds and public snapshot identity per shard before replay.
No collection rerun, no solver/selector/report threshold change.
