# Sequential response ablation
Parent holdout 47075748487: 764 eligible river snapshots, 137 check
plans. Full maximin candidate lost EV under all 21 hypotheses;
held-out personality 5 significantly harmed all three priors.
Case-level artifact confirms 269 negative estimates, 250 without
counterraise changes; this is association, not causal attribution.
 
A original V11.6 check plan and original continuation.
B maximin only on counterraise (preserve first response).
C maximin only at first response (preserve legacy continuation,
  including when evaluating a possible minraise).
D incremental maximin at both nodes: evaluate fold/call/raise relative
  to original V11.6 action AND original continuation, retain old action
  unless a positive worst supported incremental EV justifies a change.
  Candidate minraise uses the common D continuation at counterraises.
  At counterraises no further raise. Unsupported exact observations
  retain legacy, as in previous prototype. No new fitted thresholds.
E previous full maximin (repeat negative control).
Report E-B-C+A as factorial interaction, not a selectable policy.
 
4096 new tournaments, seed domain 2600200000..2600204095, disjoint
from previous populations, 32 shards. 64 independent draws per each
of 3 priors / 7 evaluation models (including models 5/6 not used to
select); replaySeed offset 3000. All five arms receive same holding,
initial public state and same actual first response; all arms taking
the same initial hero action also share actual second response.
Different action branches may consume different native RNG streams.
Assert A has no interventions, B never changes first response,
C never changes counterraise, identical-action paths settle equally.
Report first/counter action transition counts separately, per-case
mean and downside, tournament cluster 3SE intervals. Include no-op
zero for all other captured river states. Each candidate retains
the existing acceptance gate, and E diagnoses replication; no
automatic policy selection or deployment from exploratory results.
Multiple comparisons: a passing candidate still needs independent
confirmation before promotion. Original root selector frozen.
Original four selected-loss fixtures preserved; use as regression,
not holdout. Counter KK call invariant. 77 incremental can retain
call under mixed evidence, intentionally not required to fold.
No Android changes; no full-tournament candidate execution yet.
