# PT-PF-004 extension — multi-limper suited connectors

Motivation: Grudzien and Herzog, Winning in Tough Hold 'em Games, Quiz 4, p. 319, recommend folding 65s against one limper and calling with more than one in their fixed-limit context. No explicit reference action for 54s is supplied. This is a synthetic no-limit headless extension, not a normative fixed-limit reproduction.

Frozen policy: baa5b453e12b097233aa9fbaa8b6a203ec1fe50c; V11.7 headless with A1/B4a enabled. Six-handed, BTN hero, SB and BB still to act, no antes, equal starting stacks, UTG through subsequent consecutive seats limp (remaining seats before BTN fold). Cards 6s5s and 5s4s. Prices 1 BB and pots 2.5/3.5/4.5 BB. Seeds 101, 202, 303. 90 decisions. No strategy changes.

Verified run: https://github.com/user4856vw/pokerth/actions/runs/48001711703/job/147258156616

| Hand | Limpers | 5 BB | 10 BB | 20 BB | 50 BB | 100 BB |
|---|---:|---|---|---|---|---|
| 65s | 1 | Fold | Fold | Call | Call | Call |
| 65s | 2 | Fold | Fold | Call | Call | Call |
| 65s | 3 | Fold | Fold | Call | Call | Call |
| 54s | 1 | Fold | Fold | Fold | Fold | Fold |
| 54s | 2 | Fold | Fold | Fold | Fold | Fold |
| 54s | 3 | Fold | Fold | Fold | Fold | Fold |

Every seed agreed within each configuration; all calls cost 1 BB; A1/B4a zero interventions. Short-stack folds diagnostic preflop-short-stack-range-fold; other decisions preflop-limp-no-random-multiway-equity. No variation of action with limper count at tested depths. Immediate break-even shares before further action: 28.57%, 22.22%, 18.18%. These are not full-game EV estimates. No explicit loose-passive profile in decision rule. No postflop counterfactuals performed; neither profitability nor correctness established for 54s. 65s agrees with reference for multiple limpers but not the one-limper control at ordinary stack depths. Retain the whole matrix for future multiway EV and implied-odds research, without changing production.
