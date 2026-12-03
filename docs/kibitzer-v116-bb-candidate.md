# V11.6 BB candidate — research integration only
Holdout 46987267672 passed for both A8s/A9s. Exact tested grid:
hero 6/7/8/9/10 BB; villain 6/8/10/12/20/40; field 6/8/10;
BTN minraise into posted blinds, all others fold. Four-handed no
changes in holdout. Preserve later risk vetoes (require legacy,
V7 and final all fold), a conservative subset of the tested candidate.
Strict ledger and journal, sparse physical seat IDs supported.
No release branch touched. 4096 new matched tournament pairs.
Record reasons for target BB decisions with one BTN opponent.
Zero interventions would mean insufficient coverage, not success.
Real native AI4 generally opens to 3BB; fractional stack ratios
are common. Do not silently relax price or depth. A separate
continuous-geometry study is required. No Android equivalence or
ICM claim. Unit tests cover exact geometry, protected decisions,
sparse seats and malformed inputs. No postflop modifications.
