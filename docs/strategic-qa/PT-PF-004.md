# PT-PF-004 — 65s on the button against a loose-passive UTG limper

Source: user-supplied photograph, Nick Grudzien and Geoff Herzog, *Winning in Tough Hold ’em Games: Short-Handed and High-Stakes Concepts and Theory for Limit Hold ’em*, Pre-Flop Play, Quiz No. 4, p. 319, supplied 2026-12-08.

Reference domain: fixed-limit Hold'em. Tested domain: no-limit tournament PokerTH, equal stacks, chip decisions. Treat action agreement as cross-format comparison, not a normative correctness verdict.

## Original question

In a 6-handed game, you are dealt 6♠5♠ on the button. A loose, passive player limps under the gun, and the next two players fold to you. Should you:

A. Call
B. Raise
C. Fold

## Frozen blind execution

Policy base: baa5b453e12b097233aa9fbaa8b6a203ec1fe50c, headless V11.7, both A1/B4a enabled, no strategy changes. Seeds 101, 202, 303 at each equal starting stack depth. No antes assumed; 100 chips per BB; pot 250 chips; SB/BB still to act. Identical public fixture to PT-PF-003 except hero cards (PokerTH codes 30, 29). The qualitative loose-passive profile is not represented in this decision rule.

Verified job output: https://github.com/user4856vw/pokerth/actions/runs/48000475632/job/147254089014

| Stack (BB) | All three seeds | Reason |
|---:|---|---|
| 5 | Fold | preflop-short-stack-range-fold |
| 10 | Fold | preflop-short-stack-range-fold |
| 20 | Call 1 BB | preflop-limp-no-random-multiway-equity |
| 50 | Call 1 BB | preflop-limp-no-random-multiway-equity |
| 100 | Call 1 BB | preflop-limp-no-random-multiway-equity |

A1/B4a interventions: zero. Deep-stack answer: A. Call. All 15 decisions executed. Compare PT-PF-003: 87s shoves at 5 BB but both suited connectors call at 20, 50 and 100 BB. This is a categorical overlimp rule, not evidence that implied odds, reverse implied odds or opponent-specific response EV were explicitly evaluated.

## Reference answer

Not yet disclosed at the time of this record. Preserve the blind results unchanged upon disclosure.
