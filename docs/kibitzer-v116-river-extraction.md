# V11.6 exact river solver extraction — stage 1

The validated headless river solver combines board-rank caching, response hypotheses, a complete public betting tree, hero continuation, and tiered settlement. The live application must not import the headless Table/deck or the simulator's hidden-state machinery.

This stage moves the existing Ranked, RankIndex and BoardCache implementations verbatim into src/gui/qt6-qml/cpp/kibitzer_river_exact_cache.h. The optimized benchmark on this branch includes the same implementation. The immutable reference branch remains unchanged. This is a structural extraction, not policy tuning, and the cache is not yet invoked by the application.

## Derivation
A hypothetical opponent holding blocks its own two cards. The rank index counts all compatible opposing holdings, subtracts each blocked-card index, and restores the one overlapping pair when included. Win and tie counts use ordered rank lower/upper bounds; equity = (wins + ties/2)/legal holdings. Exact river board enumeration has C(47,2) = 1,081 board-compatible pairs; excluding a particular hypothetical holding leaves C(45,2) = 990 opponent pairs. These are combinatorial identities, not strategic thresholds.

BoardCache uses the two inherited AI4 range strings and the inherited public action-likelihood models; its exact arithmetic does not validate those opponent assumptions. The cutoff of six BB in the native range switch is an inherited AI4 model choice, not a mathematical identity. The numeric tolerances and other legacy thresholds must receive explicit provenance in the later review, not be tuned during extraction.

## Tests
The rank-index oracle exhaustively compares all board-compatible hypothetical holdings against direct enumeration for all three indexes. The posterior test compares both stress shapes against the inherited non-cached posterior and exact heads-up evaluator. Compile the optimized headless translation unit to verify the extraction remains usable there.

## Next integration boundary
The remaining response tree must be extracted into a pure public betting state, with exact hero continuation and layer-by-layer settlement (including unmatched excess and odd-chip allocation). The live human-action journal is currently incomplete. No river plan may execute until public state mapping, legal action parity and check-call/check-raise lifecycle are verified. No APK promotion is implied by these cache tests.
