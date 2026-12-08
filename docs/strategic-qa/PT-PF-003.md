# PT-PF-003 — 87s on the button against a loose-passive UTG limper

Source: user-supplied photograph, Pre-Flop Play, Quiz No. 3, p. 318, 2026-12-08.

Bibliographic identification (cover supplied 2026-12-08): Nick “Stoxtrader” Grudzien and Geoff “Zobags” Herzog, *Winning in Tough Hold ’em Games: Short-Handed and High-Stakes Concepts and Theory for Limit Hold ’em*, Two Plus Two Publishing, 2007, ISBN 978-1-880685-38-9 (catalogued English edition; exact printing of user's copy unverified). Bibliographic record: https://search.worldcat.org/title/126889243?tab=details .

**Reference domain: fixed-limit Hold'em. Tested domain: no-limit tournament PokerTH, equal stacks, chip decisions.** Preserve original blind execution and historical action comparison, but classify as cross-format strategic reference, not a normative no-limit regression or correctness verdict. Fixed-limit betting geometry, capped raises and later-street bet sizes differ; stack-depth grid and sizing in the headless fixture were test assumptions, not book parameters. Validate any candidate in the no-limit domain independently; no production changes authorized.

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

### Verbatim transcription (p. 318; user photograph supplied 2026-12-08)

Answer: A. You should call. Even though you have a significant equity disadvantage against the limper’s range, the favorable implied odds and the fact that you have position make eight-seven suited playable here. Also, against a passive player, you will have a good idea of where you stand if you flop a marginal hand, like a pair of eights or sevens. Since your hand has no showdown value, you do not want to raise to isolate the loose-passive player. By raising, you also seriously diminish your favorable implied odds, since you will have to pay at least two bets to see the flop. Furthermore, raising to take the initiative does not have much value against a player who makes loose calls and most likely goes to the showdown too often.

## Disposition and research implications

Action match at 20, 50 and 100 BB, with the original blinded results retained. This is not a demonstration that the engine prices implied odds, equity realization, initiative or opponent-specific response probabilities: the baseline permits suited connectors to overlimp under a categorical rule.

PT-PF-001 and PT-PF-003 form a controlled contrast: identical public action and position, different hero holdings. Future research must compare fold, call and raise for both hands; account for stack depth, implied and reverse implied odds, postflop position, weak-pair realization, opponent calling tendencies and the cost of obtaining initiative. Retain PT-PF-002 as the complementary fold case. The author's assertion of an equity disadvantage for 87s has not yet been independently quantified. “No showdown value” is interpreted as low unimproved showdown value, not literally zero equity. The supplied book cover confirms fixed-limit context; do not silently transfer fixed-limit sizing assumptions into no-limit experiments.

Corpus action-match score after three quizzes: 2/3 at ordinary tested stack depths, not a population performance estimate. No production strategy changes.
