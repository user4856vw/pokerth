# V11.5 — narrow expensive four-bet continuation experiment

Only new live action change: veto an existing exact-price CALL with
ATo/KQo in the frozen 31.5BB four-bet geometry, after opening 3BB and
hero's three-bet to 9BB. Exact tested equal hero/villain starting depths:
40/75/125/250BB. Ten alive; BTN vs UTG (dead SB and BB), or BB vs BTN
(dead SB); exact public action order, ledger and matched stack
reconciliation. Excludes manual ranges, all-ins, side pots, other hands,
other prices, other stack depths and positions, and missing history.
No blanket rule or interpolation. Very low coverage is intentional.

Evidence: fresh holdout 46828165208, 16,000 states per hand/profile.
ATo incremental improvement from veto (BB/state), broad/tight/polarized/
additional wider profile: +8.2898/+10.2140/+5.1283/+4.8545;
corresponding 3SE lower endpoints +7.2652/+9.1914/+4.0709/+3.8137.
KQo: +7.6101/+14.3250/+9.7494/+3.6180; lower endpoints
+6.4152/+13.1420/+8.6068/+2.4711. No individually significantly
harmful cells for either hand. AJs/AQo failed at least one prespecified
gate and remain unchanged. Overall four-hand gate NOT_MET.
Selective release per individually assessed hand; not a claim that
the four-hand policy passed. This is a bounded empirical candidate
under constructed range hypotheses and native AI4 continuation, not a
universal strategic result or proof of tournament benefit.

Keep all V11 safeguards, including BB correction. No postflop edits.
New audit fourBetV115 records source, eligibility, prior action,
reason, amount and change. Existing V11 audit attributes only V11
changes. Policy identifier kibitzer-autoplay-v11.5-expensive-fourbet.
River value extraction, blocker-aware inference and unequal stacks
remain research items. Unit tests cover exact geometry, multiple
blind scales, both positions, protected hands/actions, malformed
public history, ledger, out-of-grid prices and stack sizes.
