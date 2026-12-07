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

## Physical-device follow-up: progressive disclosure and tournament coverage

Build 3001 failed functional acceptance: a six-dealt-seat restriction makes
the reference unavailable at ordinary larger or smaller tournament tables,
and the first popup repeats a long warning. Existing draw analysis is present
but buried behind the equity explanation. A green native/packaging gate did not
test these user paths.

The user retains agency. No automatic navigation, explanation, source opening
or historical recommendation. Main panel remains collapsed by default; the
existing toolbar exposes HISTORY and, on flop/turn only, OUTS directly without
adding another row. The first historical view shows current holding/street,
one short result, counts if available, one short cash-vs-tournament qualifier,
and explicit Examples / Why? controls. Only user navigation opens the evidence
list, individual source transcript or technical rationale. Back and Close are
available; opening a new decision resets the disclosure level. Preserve the
existing stale-context guard and draw calculation semantics.

Device acceptance includes portrait and landscape, matched and no-match
decisions, short-table and larger-table diagnostics, opening/closing all
levels, changed hand/street/context, direct OUTS on flop and turn, absence of
preflop/river next-card outs, no hidden stale examples, no clipped controls.

### Multi-table-size research remains open

Do not silently re-label an arbitrary early position as UTG in a six-max
dataset. Preserve actual dealt count, blind/button anchors, action order,
number of players yet to act, live/folded/all-in states, betting line, stack
geometry and exact hole class. Investigate explicitly labelled relative-
position comparisons with six-handed observations where the same remaining
decision opportunities exist. Early folds in a larger table and absent
players in a smaller table are not automatically equivalent information.
Measure coverage, abstraction loss and selection effects by table size and
street; hold out source hands/session groups where applicable. A six-max
corpus cannot validate prediction at ten-handed or heads-up tables by itself.
No unsupported cross-format action probabilities or EV. Expand the corpus
with suitable real observations where the six-max source cannot support
useful comparisons. The currently committed GUI changes improve disclosure,
not statistical coverage; the six-seat guard remains until the matching
contract is justified. No APK launch for these UI changes alone.

### Explicit user consent and on-demand lookup

- The first deliberate HISTORY tap presents a concise limitations notice with
  Retain / Disable. Closing without choosing leaves the preference undecided.
- The choice is persisted locally in QSettings (separate from training-history
  archives). Disable hides the HISTORY control; the MC / preferences panel
  allows either choice to be changed. The warning is not automatically repeated
  when a retained reference is opened.
- Even when retained, historical evidence is queried only after a deliberate
  request, never inside ordinary advice, AUTO or background refresh. The
  invokable uses the actual hero and board state, checks consent at the C++
  boundary and validates decision identity before and after retrieval.
- If the decision changes while the consent dialog is open, persist the
  choice but do not query or open a reference for a different decision.
- Acceptance: cold start undecided, dismiss, retain, restart, disable, restart,
  re-enable through preferences; verify no database lookup when disabled or
  during AUTO, no repeated notice and no stale examples on context changes.
  The static gate permits only the explicitly enumerated preference API
  additions to the otherwise protected header; AUTO and context guards stay
  protected. UI runtime and persistence acceptance remain to be executed.
