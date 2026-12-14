# Ahead 1.2.2 — release preparation

Status: candidate 1.2.2-3; not yet approved for publication. Supersedes the cancelled 1.1.0 publication.

## Changes

- Native Sailfish page stack, ambience, swipe-back navigation, pulley and context menus, active cover.
- Multimodal planning with four accessible travel mode choices, road and transit route details, map previews, public transport departures/arrivals and service details.
- Multiple driving stops, passenger and GPS safeguards, EV charging search and detour support.
- Retain existing HERE and TomTom routing, traffic options and PicoTTS offline navigation speech.
- Remove unused Android-only recording/platform backends and obsolete QML screens.

## Validation

1.2.1-27: maintainer reported 17/17 targeted checks and successful Harbour validation. Legacy reference search returned no Android backend matches. All required icon sizes found; visual launcher icon geometry not independently checked.

1.2.2-3: fresh SDK build, embedded C++ test suite, Harbour check and full device regression required. Review long translations, ambiences, first-run terms and fresh install, upgrades, journey safety, map previews, traffic and provider configuration.

## Packaging review

Previous rpmlint reported seven errors and 21 warnings, with errors treated as warnings by its configuration. Harbour validation succeeded separately. Corrected stale changelog. Keep GPL-3.0-or-later SPDX metadata, upstream licence text, private library location and relative RPATH as validated; do not suppress actual runtime dependencies. Deprecated OpenSSL 1.1 is a known mapping plugin dependency, requiring a separately validated renderer rebuild to change. Duplicate/hidden upstream licence files and historical FSF address are retained pending evidence-based licence inventory review. No claim of lint-clean packaging or Store approval.

Before publication update customer-facing README/screenshots, confirm distribution architectures, prepare matching application/source/mapping-source archives and SHA256 checksums, and obtain maintainer approval. No publication schedule is set by this change.

Map preview gesture: rightward swipe starting in the route/service banner returns via the existing native page restoration callbacks. It is a local gesture, not a PageStack-wide swipe recognizer. Test panning, pinch zoom, short/reversed/vertical gestures and state restoration; place preview retains its explicit return button.

1.2.2-3 replaces the swipe instruction with a native-looking white glowing spot on the route and service preview banners. Existing banner gesture thresholds and restoration callbacks are unchanged. Verify visibility in both map palettes and on-device performance; the effect is custom, not the internal Silica indicator.
