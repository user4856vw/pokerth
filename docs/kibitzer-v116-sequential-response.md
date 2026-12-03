# Sequential river response conditioning, P0 research candidate
Parent forensic run 47074187655. No change to production or original
exact solver. Restrict experiment to already selected check-call and
check-minraise plans. No modifications to lead plans or other streets.
At actual first priced river decision, compare fold, call, legal minimum
raise, using full conditional future payoffs. After a raise, compare
only terminal call/fold. Reconstruct history from original public
snapshot and observed actions. For each of five original response
models and three priors, maintain exact amount/action likelihood and
a separately labeled coarse (action-class, no size) likelihood.
No actual hidden holdings, validation model identity or outcomes
cross policy boundary. Group by legal effective response action/payment.
Zero-mass scenarios explicitly unsupported; require some exact-size
support before changing legacy; coarse alone is not sufficient.
At future counterraise, use a single common policy across all model
branches, not an oracle knowing which model generated the response.
Select maximum worst conditional chip EV relative to folding; use
the original action for numerical ties. This is a conservative NEW
criterion, not a claim of GTO or tournament payout optimality. No
forced 77 fold; KK positive worst-case call is protected in fixture.
Case-selected forensic fixtures are not holdout observations.
 
4096 fresh baseline tournaments (2600100000..2600104095); 32 shards.
Existing V11.5 shadow selector unchanged. Collect all public strong
river checks, validate only original check plans; other cases have
analytic zero changes. 64 paired conditional draws per case for each
3 priors / 7 models, including personalities 5/6 not used to select.
Share actual first opponent bet, and actual second response when the
first hero move agrees. Native response RNG can diverge after changed
action. Independent hidden samples distinct from previous runs.
Validate against original exact-plan continuation, not against V11.5.
Count first-action changes, counter changes, unsupported observations,
negative draws, per-case harms, chip EV and clustered 3SE intervals.
Counter_events counts both arm paths, not distinct observed actions.
Timing nested calls double counts some work; label as such, not device
performance. Gate unchanged: all 21 lo3>0, no significant harmful case,
nonzero intervention. This is a bounded diagnostic, not yet full
tournament-level validation or Android integration. Further response
model stress and ICM remain out of scope.
