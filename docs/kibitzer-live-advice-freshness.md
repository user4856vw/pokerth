# Live advice freshness contract

Live advice is a snapshot, not an object reference to a changing game. A cheap C++ context token represents the public decision identity: session/game/hand, street, visible board, hero cards, active seat ledger, public action journal, legal amounts and current model configuration. The hero's own engine cards and authoritative street must match the GUI projection; transition windows fail closed. No opponent hole card, future board card or private bot state is read.

The QML cache is invalidated on decision-related signals. Unchanged public context (e.g. animation notifications) does not dismiss a popup. Changed context clears the entire live advice map, closes live explanation/model dialogs and rejects stale bet-response edits. All live explanation entry points use the same context check, including the click-time check before opening an educational subpage. A fresh calculation is accepted only if its context matches the pre-calculation and post-calculation state. Saved historical reviews remain bound to their original snapshot and are deliberately not refreshed.

The context SHA-256 is an identity token, not a security or poker policy parameter. The existing 180 ms timer only coalesces GUI refresh events; it no longer authorizes reuse of an old calculation.

QA uses a mocked bridge executing the actual QML JavaScript refresh/invalidation functions. Covers missed notifications, same-street changes, new hands, unavailable context, context changes during calculation, unchanged animation notification, and preservation of historical views. Real Qt signal delivery and layout still require Android verification. Existing native strategy/education tests remain mandatory. No change to decision thresholds.
