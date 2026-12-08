# PT-PF-003 — 87s on the button against a loose-passive UTG limper

Source: user-supplied photograph, Pre-Flop Play, Quiz No. 3, p. 318, 2026-12-08. Book metadata and betting structure not established.

## Original question

In a 6-handed game, you are dealt 8♦7♦ on the button. A loose passive player limps under the gun, and the next two players fold. Should you:

A. Call
B. Raise
C. Fold

## Frozen blind execution

Policy base: baa5b453e12b097233aa9fbaa8b6a203ec1fe50c, headless V11.7, both A1/B4a enabled, no strategy changes. Seeds 101, 202, 303 at each equal starting stack depth. No antes assumed; 100 chips per BB; pot 250 chips; SB/BB still to act. Identical fixture to PT-PF-001 except hero cards (PokerTH codes 6, 5). The qualitative loose-passive profile is not represented in this decision rule.

Verified job output: https://github.com/user4856vw/pokerth/actions/runs/47998962175/job/147249120386

| Stack (BB) | All three seeds | Reason |
|---:|---|---|
| 5 | Raise all-in | preflop-short-stack-shove-ranked-range |
| 10 | Fold | preflop-short-stack-range-fold |
| 20 | Call 1 BB | preflop-limp-no-random-multiway-equity |
| 50 | Call 1 BB | preflop-limp-no-random-multiway-equity |
| 100 | Call 1 BB | preflop-limp-no-random-multiway-equity |

A1/B4a interventions: zero. Deep-stack answer: A. Call. All 15 decisions executed. The baseline overlimping rule admits suited connectors of the requisite rank; this does not establish that implied odds or opponent-specific response EV were explicitly evaluated. No claim that these are optimal decisions.

## Reference answer

Not yet disclosed at the time of this record. Preserve the blind results unchanged upon disclosure.
