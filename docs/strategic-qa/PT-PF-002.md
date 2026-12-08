# PT-PF-002 — A2o in the cutoff against a loose-passive UTG limper

Source: user-supplied photograph, Pre-Flop Play, Quiz No. 2, 2026-12-07.

Bibliographic identification (cover supplied 2026-12-08): Nick “Stoxtrader” Grudzien and Geoff “Zobags” Herzog, *Winning in Tough Hold ’em Games: Short-Handed and High-Stakes Concepts and Theory for Limit Hold ’em*, Two Plus Two Publishing, 2007, ISBN 978-1-880685-38-9 (catalogued English edition; exact printing of user's copy unverified). Bibliographic record: https://search.worldcat.org/title/126889243?tab=details .

**Reference domain: fixed-limit Hold'em. Tested domain: no-limit tournament PokerTH, equal stacks, chip decisions.** Preserve original blind execution and historical action comparison, but classify as cross-format strategic reference, not a normative no-limit regression or correctness verdict. Fixed-limit betting geometry, capped raises and later-street bet sizes differ; stack-depth grid and sizing in the headless fixture were test assumptions, not book parameters. Validate any candidate in the no-limit domain independently; no production changes authorized.

## Original question

In a 5-handed game, a loose-passive player open-limps under the gun. You are next to act in the cutoff with A♠2♣. Should you:

A. Call
B. Raise
C. Fold

## Frozen blind execution

Policy base: baa5b453e12b097233aa9fbaa8b6a203ec1fe50c, headless V11.7, both A1/B4a enabled, no strategy changes. Seeds 101, 202, 303 at each equal starting stack depth. No antes assumed; 100 chips per BB; pot 250 chips; BTN/SB/BB still to act. The qualitative loose-passive profile is not represented in this decision rule.

Verified job output: https://github.com/user4856vw/pokerth/actions/runs/47938717753/job/147046199160

| Stack (BB) | All three seeds | Reason |
|---:|---|---|
| 5 | Raise all-in | preflop-short-stack-shove-ranked-range |
| 10 | Fold | preflop-short-stack-range-fold |
| 20 | Fold | preflop-limp-no-random-multiway-equity |
| 50 | Fold | preflop-limp-no-random-multiway-equity |
| 100 | Fold | preflop-limp-no-random-multiway-equity |

A1/B4a interventions: zero. Deep-stack answer: C. Fold. All 15 decisions executed. No claim that these are optimal decisions.

## Reference answer (verbatim transcription, pp. 317–318)

Answer: C. You should fold. Even though your hand might have a slight equity edge against the limper’s range, it is not strong enough to play. There is too great a chance that one of the three players left holds a hand that has you dominated, such as a better ace or a pocket pair. Even if you raise to isolate (which may force one of the players left to act to fold a better hand), they may realize what you are doing and relax their calling and/or three-betting standards. You should wait for a better hand before you take a shot at the limper.

Answer initially disclosed by the user on 2026-12-07; full explanation supplied in two photographs on 2026-12-08. Page boundary: after “it is not” on p. 317.

## Independent combinatorial analysis (2026-12-08)

Define a threat holding as any pocket pair or an unpaired ace with a strictly higher kicker than hero. This is the author's illustrative category, not a claim that every pair strictly dominates hero or that all such hands continue. With only hero cards known, enumerate qualifying two-card subsets from 50 unseen cards (1,225 possible holdings). A7o has 144 qualifying subsets; A2o has 204. For n labeled players, exact inclusion–exclusion counts ordered disjoint qualifying hands for each intersection, with denominator C(50,2)*C(48,2)*... . Do not assume independent hands.

| Hero | Players yet to act | Probability of at least one threat |
|---|---:|---:|
| A7o | 2 | 22.2223% |
| A2o | 2 | 30.8545% |
| A7o | 3 | 31.5347% |
| A2o | 3 | 42.9245% |

These are unconditional-with-respect-to-actions benchmarks, conditional only on hero cards; no UTG limp range or preceding fold ranges are imposed. These are not probabilities of a call or three-bet, and not EV estimates.

## Research implications

Model the players yet to act separately by position, stack, holding distribution, and response to hero's isolation raise. Include adaptive opponents who widen cold-call/three-bet ranges when they recognize an isolation attempt, alongside static opponents. Account for the button retaining postflop position when hero is CO. Compare fold, call, and raise using matched public-state counterfactuals, and keep private cards inaccessible to the decision policy. Use PT-PF-001 and PT-PF-002 jointly as reference cases, not as hard-coded action rules. The author's conditional statement about A2o's possible equity edge is not numerically verified here.

## Disposition

Agreement with reference at ordinary stack depths (20, 50, 100 BB). This is an action match, not evidence that the engine incorporates the loose-passive profile or models the author's reasoning. Retain as a negative control for future opponent-sensitive isolation-raising research, alongside PT-PF-001. No production strategy changes.
