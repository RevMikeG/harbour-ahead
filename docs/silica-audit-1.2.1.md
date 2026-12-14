# Silica audit — 1.2.1-25

Baseline: c631675 (1.2.1-24). Maintainer reported 44/44 targeted device tests passed.

## Source review and corrections

- Native Page roots confirmed in Settings, About, charging search/details, speed data, transport preferences/time, menu, layers, place details, planner, journey manager, road/transit details, stop search and timetable/service pages. First-run terms is native with back navigation disabled intentionally.
- Replace Settings recording controls with labelled native buttons. Explicit pulley flickable and overscroll.
- Replace nested continent and charging selection back controls with native buttons. Their internal subviews still deliberately disable native PageStack back until returned to the main view.
- Move speed-data query to page-owned state; access the ListView header via headerItem, not a delegate-scoped ID.
- Explicitly clear the journey-manager reference on destruction and before map selection or stopping navigation. Existing passenger confirmation, GPS checks and timeout unchanged.
- Retain specialist navigation display, map gestures, semantic line colours, warnings and map preview controls.
- Legacy ManageStopsScreen.qml remains in source; no reference found in AppRoot or NavigationScreen. Do not remove without complete repository reference audit.
- Desktop permissions inspected (Internet, Location, Audio); launcher icon files present at 86, 108, 128 and 172 px nominal sizes. Actual image geometry and Harbour acceptance not verified.

## Remaining verification

This is a targeted source review, not a certification. No SDK, device or pixel-level launcher icon validation performed by the assistant. Run full build, Harbour check, automated tests and device regression. Check native pulley counts and icon inventory against SDK, all ambiences, long translations, foreground/background transitions and safety-gated active journey edits. Confirm all previously deferred 1.2.1-21/22 regression cases. Do not release until maintainer confirms.
