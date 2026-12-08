# Lesnoy–Natanson (2001): LN-P0 and LN-P3
Source: user-supplied 99-page PDF of Д. С. Лесной, Л. Г. Натансон, Покер (2001). PDF page numbers, not printed folios. Research branch based on baa5b453e12b097233aa9fbaa8b6a203ec1fe50c. No production strategy changes.

## LN-P0
Table 5.1, pp. 93–99: 845 source values, all 169 hand classes per N=2..6, archived in tests/kibitzer/lesnoy_natanson/historical.csv. Source reports 1.05 billion trials across the five table sizes; actual simulation implementation and metric unavailable.
Native PokerTH HandEvaluator, uniform disjoint random deals and board, 20,000 draws per cell (16.9M), seed 20261209, verified run https://github.com/user4856vw/pokerth/actions/runs/48019141151 and full comparison https://github.com/user4856vw/pokerth/actions/runs/48019141151/artifacts/16148978582 (30-day retention).
Independent standalone evaluator, seed 20261208, 10,000 draws per cell (8.45M), results and code delivered separately in chat. Both are Monte Carlo pilots, not precision-grade or exact gold references. No action conditioning. No complete paired evaluator agreement test on identical deals in this run.

| N | published weighted avg % | native equity % | standalone equity % | native outright wins % | native wins or ties % | native RMSE vs published (pp) |
|---:|---:|---:|---:|---:|---:|---:|
|2|49.8595|49.9598|50.0389|47.9209|51.9987|0.5065|
|3|34.5678|33.3275|33.2793|31.7830|35.1604|1.3078|
|4|26.2816|25.0349|24.9900|23.6718|26.6972|1.3304|
|5|21.2660|19.9667|20.0207|18.7087|21.5127|1.3561|
|6|17.9200|16.6383|16.6580|15.4309|18.1179|1.3159|

Exact equity mean 100/N under uniform deals, weights pair 6/suited 4/offsuit 12. Historic multiway figures nearer to win-or-tie than fractional equity but not fully reconciled. Heads-up behaves differently. Preserve source, do not import as truth. Higher precision and per-cell equivalence/invariant tests remain open.

## LN-P3
All historical facts below are the book's accounts, not independently authenticated tournament records. Source facts and invented fixture parameters separated. All decisions use unchanged V11.7 headless with A1/B4a enabled, only hero cards and visible board and reconstructed public action state. Other deck entries and future board set to -1. No opponent hole cards enter policy; no historical outcome enters policy. No retrospective claim of optimality from a realized outcome. Seeds 101/202/303.

| ID | Source and public decision | Assumptions / reconstruction | Native decision |
|---|---|---|---|
| H01 | p65 J♥T♥; Q♥8♣7♥ A♦; check-call flop, lead turn | HU; BB100, each contributes 500 preflop, flop bet/call 250/500/1000; 10k starting stacks | check 9/9; source lead |
| H02 | pp80–81 Ungar 4♠5♠, flop A27, pot 30k before 17k bet, facing 17k | suits Ac2d7h / As2d7h; BB1000; assume split 15k each preflop; starting 497500/232500 as printed. Source later 215500 remaining calculation does not subtract preflop contribution; reconstructed villain cash 200500. | fold 6/6; source call |
| H03 | pp81–82 Baldwin T♥9♥, Q♦4♦3♣ A♦, 92k turn pot; historical 95k bluff | 145k/275k approximate stacks; assume split 32k preflop pot; BB1000; both 30k flop | check 3/3 |
| H04 | pp83–84 Brunson QQ, J52 then low turn, large opposing bet; source call vs AJ | Q♠Q♥ J♣5♦2♥8♠, BB200, 2k each preflop, 4k flop bet/call, turn bet 4k/8k/14k; no opponent-specific historical tendency supplied to engine | call 9/9 |
| H05 | pp67–68 nut straight vs two pair and third all-in; 500 approximate pot, hero owes 200 | synthetic J♠T♠ on 9♣8♦7♥2♠; BB10; all contribute 50 earlier; turn bet 50, call 50, third shove to 250; third starting 300; hero/villain starting 500/1000/2000 | call 9/9 |

Verified runs: https://github.com/user4856vw/pokerth/actions/runs/48019601464 (27 decisions plus exact river) and https://github.com/user4856vw/pokerth/actions/runs/48019815942 (9 side-pot decisions). All 36 calls to policy completed. H01/H03 safe-free-check-no-council-consensus; H02 v8-value-selective-negative-showdown-ev or minimax-regret-fold; H04 v6-robust-conditioned-call; H05 pot-odds-lens-call-no-council-consensus. No forced continuation, settlement validation or action EV comparison yet.

### Offline calculations
H01 actual opponent K♠Q♦, all eight known cards. Exact enumerate 44 possible rivers: 14 wins, 0 ties, 30 losses (31.8182%); both evaluators agree. Hero-visible nominal 15 outs, actual K♠ blocked. Exact information not given to decision engine.
H02 simplified one-card gutshot model: immediate pot odds 17/64=26.5625%; hit 4/47=8.5106% from hero-visible unknown cards. Required additional opponent contribution conditional on a successful hit, if all hits win and no other costs/redraws, 17k/(4/47)-64k=135750. Not full EV; actual suits, range, river redraws, future bets affect it. Offline all 432 legal suit completions of A7o vs 54s on A27 produce 166–821 outright wins in 990 two-card runouts; grouped by spades on flop: 0 (180 variants, 166–176 wins, 0–45 ties), 1 (186, 193–203 wins, 0 ties), 2 (60, 374–427 wins, 0 ties), 3 (6, 821 wins, 0 ties). Two/three spade cases are not pure gutshots and not assumed historical. The source does not establish exact suits.
H03 pure bluff at 95k into 92k needs fold probability 95/187=50.8021% if zero equity and no further betting; real EV needs response model.
H04 source describes opponent's premium-pair slowplay tendency; not represented in reconstructed public history. Action match not proof of exploit.
H05 source incomplete; assumed 3-way contribution ledger consistent with pot 500 and price 200. No actual opponent hole cards disclosed in decision fixture, side-pot settlement not exercised. Author's qualitative conditional rationale cannot establish universal call optimality.

## Next gate
Retain all source and derived data. Prioritize calibrated counterfactual action EV with public information and scenario-specific response models, then higher-precision table replication. No hard-coded historical action expectations; no code modifications to production.
