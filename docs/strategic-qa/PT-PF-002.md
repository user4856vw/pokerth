# PT-PF-002 — A2o in the cutoff against a loose-passive UTG limper

Source: user-supplied photograph, Pre-Flop Play, Quiz No. 2, 2026-12-07. Book metadata and betting structure not established.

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

## Reference answer

C. Fold — confirmed by the user after the blind execution on 2026-12-07. The user also confirmed that the author reverses the Quiz 1 recommendation in view of the weaker holding and inferior position; the full printed explanation has not been supplied, so no verbatim rationale is claimed.

## Disposition

Agreement with reference at ordinary stack depths (20, 50, 100 BB). This is an action match, not evidence that the engine incorporates the loose-passive profile or models the author's reasoning. Retain as a negative control for future opponent-sensitive isolation-raising research, alongside PT-PF-001. No production strategy changes.
