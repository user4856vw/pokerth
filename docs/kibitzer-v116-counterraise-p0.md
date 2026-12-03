# P0: priced river response evidence
Source run 47058743400, aggregate 144123807426, artifact 15701400790.
Four original public snapshots from shards 67,56,96,53 respectively.
Observed first bets and additional hero raise amounts, followed by
observed opponent additional re-raise payment and hero call price
(0 if no such response):
- 2600008515 h15: 2085,3154,0,0
- 2600014648 h7: 662,1324,2895,2233
- 2600015968 h15: 572,1144,2501,1876
- 2600019509 h16: 1892,3375,0,0
The first and fourth check-minraises are capped by hero stack.
The second and third subsequently call a counterraise via V6.
No hidden cards or actual outcomes enter the diagnostics.

Confirmed structural coverage gap: V8 training context 8 (priced
river response) has no observations; posterior ignores such action.
V6 generic strength likelihood may override conservative legacy
counterraise fold. Price-aware models 3/4 explicitly never raise in
priced response; they cannot validate a re-raise branch.
Do not declare call incorrect from losses. Enumerate the actual public
action likelihood over 990 holdings using source-derived exact native
model; separate exact size from coarse aggression-only sensitivity.
Apply three pre-response priors, seven response hypotheses.
Zero-probability observations are unsupported, never interpreted as
zero loss or imputed a convenient range. All conditional payoff
comparisons use the same observed first bet, model and prior.
Output conditional check-minraise minus call EV, and exact
counterraise call-minus-fold showdown EV excluding unmatched excess.
Independent uniform-prior oracle: default AI4 observed re-raise
21 compatible holdings in each counterraise fixture, hero wins
20/21 KK versus 3/21 77. Assert 6/1/18/51 stronger legal holdings
in four initial snapshots. Assertions are forensic regression
expectations, not strategic thresholds. Need new held-out benchmark
before any policy change. No Android changes; one bounded CI job.
