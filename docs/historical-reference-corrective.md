# Historical reference: corrective integration contract

## Incident

The P2-001A/B build was derived from `pokerth-trainer-v3`, not the already
approved Release 12 integration baseline. This omitted AUTO and potentially
other validated work. The previous branch was selected from stale project
context without resolving the current release revision. There was no mandatory
ancestry check, protected-function diff, or device acceptance scenario covering
AUTO. Native numerical parity and APK packaging checks were wrongly treated as
functional acceptance. The old 11-hand/88-decision pilot was retained, and
32 verification fixtures were exposed as a user-facing browser. Neither met
the actual current-holding reference requirement.

## Mandatory gates

- Release 12 baseline: `baa5b453e12b097233aa9fbaa8b6a203ec1fe50c`.
  Preserve AUTO/STOP, autoplay policy, engine and existing statistics.
  All modified files must be allowlisted. Future baseline changes must be
  explicit, reviewed, and pinned before implementation, not inferred from
  branch names.
- Remove old pilot runtime data, retrieval, GUI and progress calculations.
  Preserve existing personal archive contents. Verification fixtures belong
  only in tests and must not enter the APK.
- Capture only hero cards and public board, seat fields and the executed public
  transaction journal. Replay public transactions before matching; reject
  missing/invalid journal, unsupported seat configurations, dead button and
  all-in/side-pot cases rather than reconstruct them from assumptions.
- Query the full 76,187 human decision cohort for this decision, not a fixture
  selection. Require identical hole rank/suitedness class, street, position,
  active positions and detailed feature key; compare pot/call/stack and
  effective commitments with max/min <= 1.25, including exact zero handling.
  Prefer exact action-line shape and disclose any generalization. Show observed
  actions and real source IDs; never rank/select based on observed action.
  At most three distinct-hand examples are displayed, but all qualifying
  observations are counted. No example from an unrelated hole class.
- This is a new descriptive cross-format filter, not validated tournament
  transfer and not the frozen cash policy. The P1 probability policy remains
  cash-only; never return its probabilities for tournament play.
  The tolerance is an explicit engineering choice. Measure coverage without
  the query's source hand and report sparsity; do not silently relax filters.
- Check current decision identity before and after the synchronous lookup.
  Keep existing Release 12 QML invalidation logic. Historical output must not
  drive strategy, grading, or AUTO.
- Host gates: ancestry, diff, all existing applicable trainer regressions,
  independent Python/C++ index parity, source-derived public snapshot replay,
  card/stack mutation, scope and Qt resource verification. A green host gate
  does NOT certify full Android application compilation or actual gameplay.
  Only after host gate review: one pinned APK build, then physical verification.

## Release policy

No automatic merge or unapproved APK launch from the host gate. After explicit
approval of an APK build, a single ARM64 build job may depend on the complete
host gate succeeding, using the identical pinned trainer revision and the
verified index from that run. Recheck ancestry and resource exclusions before
packaging. No production release until real on-device acceptance passes. Never
declare feature acceptance from a successful build alone.
