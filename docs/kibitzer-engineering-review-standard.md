# Kibitzer engineering review standard

## Programme of review (literate-programming inspired)

The algorithm and its explanation are one deliverable. A reader must be able to trace a decision from public state, via defined mathematical quantities and assumptions, to a legal action, and then to an executable regression test. The first review is on the integration boundary; a broad cleanup follows only after equivalence has been demonstrated. Do not rewrite proven logic while trying to establish live parity.

### Decision contracts
- Document inputs, units (additional chips vs target bet, fraction vs percentage points, BB per decision vs tournament vs 100 hands), outputs and preconditions.
- Describe permitted public information, inaccessible private state, stale snapshots, unsupported cases and fallback behavior. No concealed opponent cards, unrevealed runout or bot personality may enter the advisor.
- Distinguish exact enumeration, numerical approximation, statistical estimate, opponent hypothesis, empirical calibration, and heuristic. A model's exact arithmetic is not proof of correct opponent behavior.
- Record the actual policy rule, source, scope, limitations and whether the calculation changes the action. Explain using the same intermediate values, never a post-hoc invented rationale.

### Every meaningful constant has a provenance
Classify by meaning, not by whether it is literally a number:
1. Mathematical or domain identity (52 cards, 13 ranks, split-pot shares, blind relationship, probability normalization): derive or name it where its role is not obvious.
2. Numerical tolerance: identify numerical operation, error scale and tests for boundary behavior. A tolerance is not a strategic edge threshold.
3. Engineering resource limit: name it, document failure behavior, justify by measured latency/memory or a strict safety invariant.
4. Strategic threshold or bet fraction: give derivation or calibrated evidence, applicable population, original experiment, adverse scenarios and uncertainty; retain frozen values until independent evidence justifies changing them.
5. Imported reference chart/table: document exact source/license, generation, units, indexing, version, checksum and limitations. Preserve reproducibility, not just a copy of the output.

Do not mechanically replace 0, 1 or 2 with meaningless named constants. Do not hide a magic number behind an impressive name. No arbitrary strategic tuning during cleanup. Where a legacy threshold cannot yet be justified, mark it as legacy/unvalidated, record its call sites and test its sensitivity before changing or retiring it.

### Documentation pattern
For each substantive policy module, start with a short design narrative: the problem, public inputs, mathematical derivation, worked example, failure cases, and why this particular scope is safe. Link to the exact implementation and evidence; add short inline comments at non-obvious steps. The test should demonstrate the worked example and relevant boundaries. Keep machine-generated tables separate from handwritten reasoning. Do not duplicate long prose across headers.

### Verification
One review changes one dimension at a time (refactor, documentation, diagnostic, or strategy). Freeze reference code and artifacts. Run small deterministic fixtures, exact arithmetic / independent oracle checks, no-op action/amount parity, adversarial public-input tests, malformed data, unequal stacks, tie/odd chip and nonreopening cases before considering more simulations. Report timing and memory only for the measured platform. Use existing archives, bounded CI, no phone stress jobs, no large tournament rerun solely for naming or comment changes.

## Current integration checkpoint
- Validated research freeze: 7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e.
- Live app still executes its V11.5 path. V11.7 first-action preflop candidate now has an isolated public-state projection in shadow mode. It independently reconstructs the preflop ledger from blind markers and journal; it checks turn order, initial and current stacks, payments, pot, high, increment, action state, alive/live counts and legal raise amounts. All-in, missing action, custom chart/range, short blind and ambiguous state are rejected. This restriction is an integration safety guard, not a new strategy.
- The current bot journal omits human GUI actions. First-action-only is deliberate. Do not silently interpret an incomplete journal as a complete one; subsequent hero actions and the exact river path require authoritative public-action capture and continuation equivalence.
- The shadow result is recorded in existing autoplay metadata (v117PreflopShadow). It never alters the executed decision. Promotion requires live Qt/QML replay and emulator coverage, not simply isolated native fixture success.
