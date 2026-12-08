# PT-PF-001 — A7o on the button against a loose-passive UTG limper

Source: user-supplied photographs, “Pre-Flop Play”, Quiz No. 1, provided 2026-12-07.

Bibliographic identification (cover supplied 2026-12-08): Nick “Stoxtrader” Grudzien and Geoff “Zobags” Herzog, *Winning in Tough Hold ’em Games: Short-Handed and High-Stakes Concepts and Theory for Limit Hold ’em*, Two Plus Two Publishing, 2007, ISBN 978-1-880685-38-9 (catalogued English edition; exact printing of user's copy unverified). Bibliographic record: https://search.worldcat.org/title/126889243?tab=details .

**Reference domain: fixed-limit Hold'em. Tested domain: no-limit tournament PokerTH, equal stacks, chip decisions.** Preserve original blind execution and historical action comparison, but classify as cross-format strategic reference, not a normative no-limit regression or correctness verdict. Fixed-limit betting geometry, capped raises and later-street bet sizes differ; stack-depth grid and sizing in the headless fixture were test assumptions, not book parameters. Validate any candidate in the no-limit domain independently; no production changes authorized.

## Original question (transcription)

In a 6-handed game, you are dealt the A♥7♣ on the button. A loose passive player limps under the gun, and the next two players fold to you. Should you:

A. Call
B. Raise
C. Fold

## Original reference answer (transcription)

Answer: B. You should raise. Ace-seven offsuit has a good equity edge against a loose limper’s range and by raising you have a good chance to get heads-up post-flop against the loose-passive player. Isolating the loose player has a lot of value since he will “chase” post-flop, paying to draw to 3 to 6 outs when the pot odds do not justify it. Also, since he is passive, you will have a very good idea of the strength of his hand if he plays back at you post-flop, allowing you to make easy decisions.

## Frozen blind engine answer

Reference policy revision: baa5b453e12b097233aa9fbaa8b6a203ec1fe50c.
Headless V11.7 with A1 and B4a enabled, no strategy changes; seeds 101, 202, 303.
Verified run: https://github.com/user4856vw/pokerth/actions/runs/47934277370
Fixture: .github/workflows/qa-blind-preflop-001.yml

| Effective stack (BB) | All three seeds |
|---:|---|
| 5 | Raise all-in |
| 10 | Raise all-in |
| 20 | Fold |
| 50 | Fold |
| 100 | Fold |

Deep-stack diagnostic: preflop-limp-no-random-multiway-equity.
A1/B4a interventions: zero.
Opponent's loose-passive characterization is not represented in this decision rule; therefore this is a partial reproduction of the reference scenario, not an unconditional demonstration of incorrect play.

## Follow-up research (reported in conversation, independent standalone simulator)

A7o heads-up showdown equity: random 58.84%; 24.89% capped range 49.29%; 40.27% capped 53.40%; weighted premium-trap variant 52.75%; 55.05% capped 56.59%. Central synthetic limp-call model: 52.85% equity when called. These are model-dependent estimates, not measured population statistics. Full-game raise versus call versus fold EV and blind response sensitivity remain unresolved. The separate research package was delivered in the conversation; it is not included in this commit.

## Disposition

Retain the original question, reference answer and blind engine result as independent strategic QA evidence. Do not hard-code A7o into a raising chart or rewrite the original result. Treat this case as a discovered research target; neighboring hands, opponent profiles and independent holdouts are needed before any production change. No production integration authorized.
