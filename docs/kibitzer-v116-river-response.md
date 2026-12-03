# Response-aware river policy prototype
Fresh 4096 tournament seeds. Only public-state heads-up river strong
checks, as in previous holdout. Check with existing continuation,
half pot lead, three-quarter lead, check/call first bet, check/minraise
first bet (when legal). No unrestricted shoves. Compare terminal
incremental cash including induced bets, calls, counterraises and
settlement. Select a whole response-tree action using the largest
worst 3SE lower incremental EV against checking across 3 range priors
and 5 response models; no positive robust edge -> original check.
Selection uses 64 conditional draws per model, independent evaluation
uses 64 different draws and two new source-derived AI4 personalities
(loose-passive and tight-aggressive). Pair hidden holdings across
arms; native unseeded thread-local RNG streams may diverge, so do not
claim paired response randomness. No-op actions analytically zero.
Do not use validation outcomes in selection. Cluster case confidence
by tournament. Report intervention count, worst outcomes, downside,
all 21 model/prior validation groups. Acceptance requires positive
3SE lower endpoints and no individually significant harm. Research
only: not a mobile-ready solver, not a guarantee of general optimality.
The expensive-call and blocker investigations stay open; this
prototype focuses on the common river response-tree EV criterion.
