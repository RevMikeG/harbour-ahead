# Ahead 0.9.2 — Public Beta

First public beta for Sailfish OS ARM64 (aarch64). Tested development target: SailfishOS 5.1.0.11. The preceding development build passed all Harbour validation categories. This is not a Jolla Store approval.

## Highlights
- HERE and optional TomTom driving routes, walking, cycling and public transport.
- Private MapLibre-based renderer; no separate Chum map plugin required for this ARM64 package.
- Native Sailfish typography with Fira Sans navigation signage.
- Saved destinations first in Plan Journey.
- Offline PicoTTS voice guidance, GPS recovery and network retry improvements.
- Traffic-aware journey estimates, optional faster routes and free drive.

## Known limitations
Beta software: road test coverage is limited. Internet is needed for new routes, search and map tiles. Independent speed-limit and camera datasets are deferred. Speed limits and camera data may be incorrect. Bundled mapping plugin currently links against deprecated OpenSSL 1.1. Other architectures are not supported by this beta.

## Publication checklist
1. Obtain exact source RPMs for both Chum mapping binaries; verify their source RPM header names and inspect all source, patches, submodules and notices.
2. Collect upstream licence and copyright notices into private-map/licenses/ and ensure full corresponding source is available, including any vendored dependencies.
3. Build from the intended release commit; run sfdk check and test the actual RPM on device. Verify the private plugin loads without relying on the Chum copy.
4. Publish the application RPM, complete corresponding source archive(s), licence notices and SHA256SUMS.txt together in a GitHub pre-release tagged v0.9.2 at the actual build commit. Do not upload the fixtures RPM.
5. Verify the released assets and source downloads are accessible. Keep source available as required by the applicable licences.

Report bugs at https://github.com/RevMikeG/harbour-ahead/issues. Never include API keys or personal journey data in logs.
