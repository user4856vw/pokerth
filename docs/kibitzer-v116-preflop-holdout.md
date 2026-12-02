# V11.6 frozen preflop candidates
Fresh seed domain, 1024 cells, 1000 deals/cell, 2,048,000 arm outcomes.
64 AJs/AQo initial threebet cells: original two positions and 40/75/125/250BB,
four ranges. Replace only a baseline raise with flat call.
960 A8s/A9s BB minraise cells: hero integer depths 6..10, villain
6/8/10/12/20/40, field 4/6/8/10. Replace only baseline fold with call.
Same three prior range hypotheses plus native AI4 Button opening chart
(as an imposed range, not a measured conditional posterior). Candidate
gate per hand: pooled 3SE lower endpoint >0 for every profile, no
individual cell with upper endpoint <0. Equal-weight fixed grid, include
no-op states. New field/depth points separately reported; no interpolation
outside tests. Sample count is a budget, not guarantee. Fresh process per
arm/cell, matched cards, actual native default AI4; no ICM or Android
equivalence claim. AJs/AQo wide-opener loss remains plausible; no
retrospective tuning of this holdout or automatic adoption. Report
interventions and harm, with analytic zero delta for unchanged actions (native RNG streams can diverge after changed actions across trials; no-op outcomes not compared).
