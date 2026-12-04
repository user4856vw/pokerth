# First educational drill-down

The existing equity and pot-odds popups expose actual Monte Carlo estimates and input formulas. Added a secondary button to the equity popup for flop/turn snapshots, using the SAME board analyzer as the strategic machinery. It captures the actual displayed snapshot rather than reading a moving game state. The C++ bridge is pure with respect to game state: inputs are only heroCodes and boardCodes. Optional per-card integer win/tie/loss counts are retained only when explicitly requested. Default policy output and numerical calculations are intended to remain unchanged; regression tests check equality.
- Nominal outs here mean one-card private straight or flush completion from a hand below straight, not all improving cards.
- Exact enumeration of a single uniformly random opponent's legal holdings on the next street; no actual opponent holdings or future cards.
- Show probability of draw completion under a uniform next card, distinguish beatable outs and ties, show actual numerator/denominator and discounted share-weighted count. This is not a full equity or EV calculation, and not a river guarantee on the flop. Multiple opponents and assigned ranges are not silently substituted into the diagnostic.
- On-demand only; no automatic additional enumeration. Existing game advice and autoplay decisions unchanged.
- Initial text-based drill-down using existing popup, no additional main table row. New strings use qsTr; translations, card-grid UX, full range-aware equity and decision-specific advanced explanation remain pending.
- Bounded CI: native C++ fixture and prior strategy regression, frozen byte parity; no APK build or tournament reruns. Qt binding and visual/mobile QA remain pending.
