# Kibitzer V11.7 release candidate — freeze and integration

Validated immutable research commit: 7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e; run 47221789557 (8,192 matched seeds, four arms, all 34 jobs passed).
The archive/kibitzer-v117-validated ref preserves the experiment. No new parameter tuning. A1 is QQ/KK geometry minraise only; B4a is the conservative uniform-unseen true-HU effective shove with the frozen caps. P1/P2/P3 remain research; P3 report repaired separately on archive/kibitzer-v117-p3-recovered.

## Release integration boundary
The app-side implementation in the validated snapshot is still V11.5 (see GameHandler::kibitzerAutoplayStep metadata). V11.6 exact river response and V11.7 candidate hooks live in the standalone harness. Do not label or distribute an APK as V11.7 yet. The older pokerth-trainer-v3 branch is untouched.
This change stages the exact three frozen A1/B4a source files in the application source directory with a public-only wrapper. Their originals are retained for audit parity and must remain byte-identical until the final shared-source migration. The wrapper is not called by the app yet.
Remaining work, in order:
1. Extract the V11.6 exact river chooser from the simulator; do not ship a simulator or permit access to hidden cards. Verify public state, legal bets, actual continuation on check-call/check-raise, re-open semantics, per-hand reset and settlement.
2. Build the public adapter for both candidates. Reconcile price, effective stack, seat roles, full journal (including hero actions), table players vs live players, min/max additional payment, round/street and all-in state. Treat ambiguous or unsupported state as no intervention. Respect manual range and configuration differences; do not expand beyond tested default geometry. Compare action/amount against the archived harness fixtures, including nonadjacent seat IDs, folded players, all-ins and odd blinds.
3. Require policy/adapter tests, production-path replay, public-information isolation, Qt/QML build and one bounded Android emulator smoke test before promoting any branch. No phone performance claims or large tournament reruns. Preserve archived source and exact original caps. Only then change displayed policy version.
