# Release 12 — integration and engineering acceptance contract

Branch: release/kibitzer-v12-integration. Base 908719b4cc8e789cba40697e05474e1180bbc875 (Android APK run 47423807148; focused native and mocked QML tests run 47418923289). Device feedback on the interface was positive, not exhaustive device QA. Preserve the existing RC and build branch; do not overwrite or market the integration branch as a completed release.

## Scope and provenance

V11.7 validated research commit 7f1e69b3bac19f26b249e1d82e9e0bd02a126c0e, matched-seed run 47221789557. A1 geometry minraise and B4a HU shove are already the V11.7 additions: do not apply either twice. Keep original caps/source parity, do not retune on the holdout. V11.6 exact river solver is the underlying V11.7 river policy. Current distributed app actually executes V11.5; its A1/B4a adapter is still shadow-only. Release 12 means integrated and audited live behavior, not a renaming exercise.

## Public river tree extraction

The new production-side component accepts the hero's own hole cards, fully exposed board, public chip ledger, public actions, and legal betting state. It has no dealt-deck, opponent-hole-card, RNG, or live engine object field. The response cache evaluates hypothetical holdings, never true opponent cards; only the terminal rank relation enters chip settlement. The tree groups hypothetical responses into public branches and reuses the hero continuation independently of the actual hypothetical holding. It retains the original uniform / power / top-tail priors, five response scenarios and five root actions. Model numbers and inherited thresholds are frozen, not claimed calibrated to real humans. The exact HU continuation retains the archived V7/V8/V9/V10 decisions; sampling parameters on these interfaces are inherited but no sampling happens on a HU river. The 400-action limit is the archived defensive bound; 1e-10 / 1e-12 are numerical tolerances. The `0.12` equity caution gap is the archived policy heuristic, not statistical uncertainty. No new strategic thresholds are introduced.

The native parity fixture compares all 75 expectation values per root with the archived simulator implementation, plus actual selected arm, margin, ordinary continuation, odd-chip ties, refunds, and invalid input. Two synthetic roots are a smoke gate, not evidence of full tournament equivalence or phone performance.

## Remaining promotion gates

1. **River extraction:** run native matrix parity; expand to archived public root and continuation samples, especially all-in/reopen and rare edge cases. Verify exact equality or documented numerical tolerance before using the shared solver in the research harness. Confirm no implicit policy changes.
2. **Authoritative journal:** record executed hero actions at the engine transaction boundary alongside opponent actions, not from intended GUI actions. Replay from initial blinds through every street; independently reconcile pot tiers, per-seat commitments, live/dead seats, actor, increment, legal additional payment, reopen and odd-chip settlement. Reject missing/ambiguous state. Do not duplicate the existing bot journal. No hidden information by construction.
3. **Live integration:** connect root selection and per-hand continuation (check-call/check-minraise) only after reconciliation; reset on street/hand/game and manual intervention. Match exact continuation, audit actual executed amount. Then promote frozen A1/B4a from shadow to active only on tested public geometry and default settings. Preserve V11.5 fallback in unsupported states and explicitly report it.
4. **Literate code audit:** classify each numeric constant as domain identity, derived amount, numerical tolerance, resource limit, frozen empirical/strategic rule or external chart. Explain provenance, invariants, counterexamples and scope; do not replace unexplained constants with merely named unexplained constants. No policy retuning. Review integer arithmetic, stale state, side pots, all-ins, no-free-fold and premium invariants, invalid snapshots and reproducibility. Consolidate duplicated code after parity is established.
5. **Qt/Android integration:** actual build, bounded emulator smoke test exercising public transitions, popup freshness and actions, plus a short Xiaomi visual acceptance check. Mock JavaScript freshness tests are not Android signal-delivery tests. No large tournament reruns or paid CI unless justified by a concrete discrepancy. Keep release version truthful until all gates pass.

## Status

The first production-side public exact river extraction and bounded parity gate are staged here. No live policy activation or release APK yet. Research archive and existing APK remain unchanged.

### First integration results

Run 47433416446 passed: both synthetic roots matched the archived solver in every one of their 75 scenario cells (150 total). Selected arms were 2 and 1, with worst-case advantages 1.54545 BB and 0.207561 BB, respectively. All earlier regression checks also passed. These are parity fixtures, not a fresh strategy-performance estimate.

The next commit adds a separate complete public transaction journal to HandInterface, with pre/post debit checks. Bot actions and local Qt human fold/check/call/raise/all-in transactions populate it; the legacy inference journal remains unchanged. This is intentionally staged: live replay from blinds, authoritative refund/reopen semantics, non-GUI action path audit, and actual Qt compilation remain promotion gates. The journal's valid flag alone does not establish completeness. No playing policy consumes the new journal yet.
