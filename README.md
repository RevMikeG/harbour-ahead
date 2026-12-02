# Ahead

**Open mapping. Flexible routing. Clear guidance.**

Ahead is an independent navigation and multimodal journey planner for Sailfish OS. It brings together OpenStreetMap-based vector maps, commercial routing services and native turn-by-turn guidance.

Ahead is a modified fork of [Driver](https://github.com/defecador/harbour-driver) by defecador. It is free and open-source software, licensed under GPL-3.0-or-later.

> **0.9.4 — public beta release candidate (ARM64).** See Downloads for published releases. Ahead is independent and is not affiliated with HERE, TomTom or OpenFreeMap.

[Downloads and installation instructions](https://github.com/RevMikeG/harbour-ahead/releases)

## Features

- Driving, walking, cycling and public transport journey planning, with routes requested only when the corresponding transport mode is selected.
- Full-screen map with floating Search, Menu and Plan Route buttons, plus map appearance and location shortcuts.
- Native Sailfish typography and interface icons, with Fira Sans retained for navigation signage and driving guidance.
- Saved Home, Work and other destinations at the top of Plan Journey, followed by recent destinations.
- Selectable interface and routing language: English, German, French, Spanish and Italian.
- Offline PicoTTS spoken instructions, with bundled English (UK and US), German, French, Spanish and Italian voices.
- GPS-loss detection, automatic guidance recovery and bounded retries after routing connectivity failures.
- Turn-by-turn navigation, GPS route matching and off-route recalculation.
- Independent selection of map background and driving routing provider.
- OpenFreeMap vector mapping, with custom HERE-inspired daytime colours and a dark nighttime palette adapted from [Pure Maps HERE Vector](https://github.com/RevMikeG/pure-maps-here-vector).
- Bright magenta selected route, alternative routes and congestion colouring.
- Optional tilted, heading-up driving view with 3D buildings and speed-dependent automatic zoom.
- Driving-focused guidance with enlarged maneuver text, junction information, distance, arrival time and current speed.
- Experimental TomTom lane guidance within 750 metres, restricted to lane data matching the upcoming maneuver; hidden when that association cannot be established.
- Visual driving maneuver banner limited to the next two miles, except when off route.
- Free-drive mode, without a planned destination.
- Provider-matched HERE or TomTom traffic overlays.
- Experimental proactive traffic refresh and faster-route offers for HERE and TomTom driving, with optional automatic acceptance.
- Journey traffic bar, refreshed arrival estimates and a ten-second arrival confirmation that returns driving journeys to free drive.
- Geometry-based roundabout diagrams when reliable paired entry and exit data are available; generic guidance otherwise.
- Local monthly API request counters.
- Restore the last reliable GPS location on startup, without treating it as a live fix.
- Downloadable speed-limit and speed-camera data packs for supported areas, with configurable warnings.
- Metric or imperial units, automatic sunrise/sunset, manual day/night themes and the Classic interface.

## Map and routing providers

The background map and driving routing engine are independent. For example, you can use OpenFreeMap for the map and TomTom for driving directions.

| Function | Provider |
| --- | --- |
| Vector background (default) | OpenFreeMap / OpenMapTiles / OpenStreetMap |
| Optional raster background | HERE |
| Driving routes and off-route recalculation | HERE (default) or experimental TomTom |
| Traffic-aware driving route calculation | Selected driving routing provider |
| General map traffic overlay | Selected driving routing provider (HERE or TomTom) |
| Address and place search | HERE |
| Walking and cycling routes | HERE |
| Public transport | HERE |
| Downloadable road alerts | OpenStreetMap-derived sign packs |

### Map appearance

In **Menu → Settings → Maps and appearance → Map provider**, choose:

- **OpenFreeMap:** free public vector tiles, with no map API key required.
- **HERE:** HERE raster maps, requiring a HERE key.
- **Automatic:** HERE in flat view and OpenFreeMap in the pitched view (where a HERE key is available).

The vector map has three label-density settings: **Minimal** (default), **Normal**, and **Detailed**. Minimal mode increases road-label spacing and suppresses some road shields and points of interest to reduce distractions.

Day and night styles are intended to resemble the palettes used by the customised Pure Maps HERE Vector project. The vector and raster maps are not identical: their underlying road geometry, data and rendering differ.

The selected route is magenta (`#E300FF`), with slower sections highlighted in orange or red when traffic data is available. The floating layers button opens **Map appearance**, containing just the traffic toggle and Auto / Day / Night theme choices. The former HERE Explore and Satellite style selector is hidden. Traffic and theme can also be changed in Settings. Auto theme uses calculated daylight at the most recently known location (local time fallback if unavailable). Disabling the traffic overlay does not disable traffic-aware routing.

## Getting started

### Sailfish OS

The ARM64 beta RPM is designed to include its own Mapbox GL QML and QMapLibre mapping engine; installing Chum separately is not required. Install the ARM64 RPM from GitHub Releases. The tested SDK target is SailfishOS 5.1.0.11 aarch64. From 0.9.4 onward, only aarch64 builds are offered. The experimental ARMv7 package remains available in the 0.9.3 release.

1. Open Ahead and review the service terms.
2. Tap the middle floating **Menu** button, open **Settings**, enter your HERE API key and select **Save key** or **Test key**.
3. Optionally enter and save a TomTom API key, then select **TomTom** under Driving route provider.
4. Select your map provider, label density, theme and units.
5. Tap **Search** to browse a destination or **Plan Route** to go directly to route planning. Choose a route and start navigation.

### Language

In Settings, select System language, English (UK), English (US), Deutsch, Français, Español or Italiano. Close and reopen Ahead to apply the choice. The selected language also controls offline voice synthesis and routing requests. Unsupported system languages fall back to British English. Map labels and provider-supplied text depend on their data sources. Translations are under beta review.

### HERE API key

Create an account at the [HERE developer portal](https://developer.here.com/) and obtain an API key with access to the services you intend to use. Enter it in Ahead's settings.

HERE is used for search, public transport, walking, cycling, optional car routing, and raster maps. The traffic overlay follows the selected driving provider. Selecting TomTom for driving does not remove all HERE usage. Ahead requests only the selected transport mode, retaining results for the current origin and destination. Selecting additional modes requests their routes on demand.

### TomTom API key (optional)

Create an account at the [TomTom developer portal](https://developer.tomtom.com/) and obtain a key with Routing API access and Traffic API access if you want the TomTom map overlay. In Ahead:

1. Enter the key under **TomTom API key**.
2. Set **Driving route provider** to **TomTom**.
3. Calculate a new driving journey.

TomTom routing requests include live traffic and traffic sections. The app uses the returned journey duration and congestion information, plus lane data where available.

TomTom support is experimental. Country-specific toll avoidance is not implemented. TomTom route-derived legal speed limits are requested when planning routes and recalculating; downloaded road data remains the fallback. HERE remains the default routing provider and can be selected again at any time.

Settings displays monthly UTC request counts for HERE and TomTom. Counts are local to the device, include failed attempts and exclude map/traffic tiles handled by the renderer. They are not provider billing totals.

API keys are supplied by users, not bundled with the app. Review each provider's current pricing, quotas, terms and privacy policy before using its services. Free vector tiles do not mean unlimited commercial routing or traffic requests.

## Navigation and traffic

The app tracks progress along the selected route, displays the upcoming maneuver and recalculates the route when you stray from it. Driving instructions use structured junction data when provided by the routing service; roundabout exit numbers and motorway information depend on the returned data.

Traffic is considered during initial car route calculation and off-route recalculation. The optional traffic overlay follows the selected driving routing provider. A missing provider key disables its traffic layer rather than silently using the other provider.

### Proactive traffic checks (experimental)

During active TomTom driving guidance, Ahead can reconstruct the remaining route using the standard Calculate Route API and request a better alternative. It compares the alternative against the traffic-adjusted reference route, rather than the original journey ETA.

HERE routes can also be refreshed by route handle to update the active journey estimate and compare alternatives. In **Settings → Navigation**, choose:

- **Off:** no proactive traffic requests.
- **Offer faster route (default):** present a route-change offer.
- **Automatic:** adopt qualifying alternatives automatically.

Checks are limited to one every five minutes (up to 12 additional routing requests per hour) and require savings of at least three minutes **and** 5%. Checks are deferred near manoeuvres or when GPS or route matching is unreliable. Stale offers expire, and off-route recalculation remains independent of this feature. The separate TomTom Route Monitoring service is not required by this implementation. The remaining journey estimate, ETA and current delay are updated when a compatible reference-route response is available. Live API behaviour remains subject to ongoing road testing.

### Driving zoom and roundabouts

Driving navigation and free drive use five speed bands to adjust the map's approximate forward viewing distance:

| Speed (mph) | Forward viewing distance (miles) |
| --- | --- |
| Below 35 | 0.5 |
| 35–44 | 0.67 |
| 45–54 | 1.39 |
| 55–64 | 2.33 |
| 65+ | 3.5 |

Band changes use hysteresis and a settling period to reduce zoom fluctuations. Manual navigation zoom temporarily suspends automatic following, with a nominal 30-second return interval. Actual visible distance depends on map projection, screen size and tilt; road calibration is still needed.

Roundabout guidance uses the provider's exit number and, when separate entry and exit instructions provide sufficient route geometry, a schematic showing the selected exit bearing and circulation direction. Combined TomTom instructions use the provider's left, right, straight or U-turn direction and driving side to draw an approximate schematic. When the exit number is known but the direction is unavailable, a neutral numbered circle is shown rather than a potentially misleading exit arrow. Otherwise a generic icon is retained. The diagram does not claim to show every physical exit.

Public transport guidance follows the individual legs of a journey, including walking connections, departure countdowns and stop information. Walking and cycling navigation also support adding intermediate stops. Feature availability depends on the data supplied by each provider.

Use Ahead as a navigational aid, not as a substitute for road signs, traffic regulations or your own judgment. Configure the app and review route alternatives while safely parked.

## Speed limits and camera data

Free drive and road alerts use downloadable OpenStreetMap-derived country packs. In **Settings → Speed limits & camera data**, download the areas you need. Warning coverage depends on installed packs and the completeness of the source data.

Supported features include:

- Optional speed camera warnings (disabled by default).
- Optional audible overspeed warning.
- Speed-limit display using active HERE or TomTom route data first, then downloaded local speed-limit data. If neither is available, the sign is hidden rather than retaining an unknown limit. Limits are displayed in the selected units.

Speed-limit and camera information may be missing, outdated or incorrect. Some jurisdictions restrict speed camera warnings. Check local rules before enabling them.

The current client downloads packs from the original [Driver signpacks release](https://github.com/defecador/harbour-driver/releases/tag/signpacks), not a separate Ahead release.

For pack maintainers:

- `tools/signpacks/build_pack.py <extract.osm.pbf> <out.drsp>` builds a warning pack (requires Python and osmium).
- `tools/signpacks/build_limits.py` generates corresponding `.drsl` speed-limit data.
- `tools/signpacks/test_build_*.py` contains pack tests.
- `.github/workflows/signpacks.yml` defines pack generation using Geofabrik extracts and publication of the index and assets.

## Connectivity and privacy

Ahead is primarily an online navigation app. OpenFreeMap does not require a key, but fetching map tiles, searching places and calculating routes normally require an internet connection. Downloaded road-alert packs provide local warning data; bundled PicoTTS generates speech without an internet connection. If connectivity is lost, existing route guidance can continue with usable GPS fixes, but new routes and map tiles still require connectivity. Road guidance pauses after ten seconds without a usable fix and resumes when a reliable fix returns. Failed rerouting requests retry with increasing delays. Full offline mapping, search and routing are not included.

Depending on the feature and selected provider, search terms, location, route endpoints and API credentials are sent to the relevant external services. Review their privacy policies. Keep API keys private and remove credentials or sensitive journey details from logs before sharing them.

## Building from source

The active development branch is `development`. The original default branch is not the Ahead development branch.

```bash
git clone --branch development https://github.com/RevMikeG/harbour-ahead.git
cd harbour-ahead
```

### Sailfish OS (Qt 5)

Install the [Sailfish OS SDK](https://sailfishos.org/wiki/Application_SDK) and an appropriate ARM64 build target. The tested development target is `SailfishOS-5.1.0.11-aarch64`; substitute your installed target name if different.

Before building ARM64, prepare the private mapping bundle using [`tools/prepare-private-map.sh`](tools/prepare-private-map.sh) on a Linux host with `curl`, `rpm2cpio`, `cpio` and `patchelf` installed. It downloads the pinned Chum RPM versions and stages their private files in `private-map/` (ignored by Git). This is a local build/testing workflow; do not redistribute the resulting binaries until corresponding source and licence notices have been verified and included as required.

```bash
bash tools/prepare-private-map.sh
sfdk -c target=SailfishOS-5.1.0.11-aarch64 -c no-fix-version build
sfdk -c target=SailfishOS-5.1.0.11-aarch64 check RPMS/harbour-ahead-0.9.4-4.aarch64.rpm
```

The RPM spec runs the C++ test suite during packaging. Expected RPM for version 0.9.4:

```text
RPMS/harbour-ahead-0.9.4-4.aarch64.rpm
```

Copy the RPM to your Sailfish device and install as a developer:

```bash
devel-su rpm -Uvh --replacepkgs ~/Downloads/harbour-ahead-0.9.4-4.aarch64.rpm
```

A separate fixtures RPM is generated for UI development and is not required for ordinary navigation. The preceding build passed Harbour validation, with deprecated OpenSSL 1.1 and private-library rpmlint warnings/errors treated as non-fatal by the SDK. Final Harbour validation of 0.9.4-4 is required before publication. Store approval is not implied.

### Developer flags

- `--fixtures`: use local sample API responses rather than the network for fixture-backed requests.
- `--dev-screen=<name>`: open a development screen (e.g. `freedrive`, `signdata`).
- `--dev-grab=<path.png>`: capture a development screenshot and exit.
- `--dev-dark` / `--dev-light`: force dark or light appearance.

Fixture mode is intended for UI and regression testing, not for real journeys.

## Roadmap

- **0.9.2:** first public beta for ARM64.
- **0.9.3:** display blanking fix and improved journey bar colours; continued road testing.
- **0.9.4:** multilingual interface and voice settings, corrected version reporting, official Sailfish icon geometry and simplified cycling options.
- **Future enhancement:** independent speed-limit and camera datasets.
- **1.0.0:** first stable public release, subject to wider road testing, service and licence review, responsive portrait layouts and Jolla Store submission (ARM64).
- **1.1 target:** live public transport information, including real-time departures, arrivals and delays where supported by available data feeds, and responsive landscape navigation, with experimental automotive display layouts.
- **1.2 target:** downloadable regional OpenStreetMap-based maps for offline viewing, with local storage management, updates and an offline-map indicator. Download infrastructure and tile licensing must be suitable for bulk/offline use; the public OpenFreeMap endpoint must not be assumed to support bulk downloads.
- **2.0 target:** full offline driving routing and off-route recalculation using downloadable regional data and an on-device routing engine. Retain HERE and TomTom as optional online providers for live traffic and connected navigation. Offline destination search is also a goal, subject to storage and engine feasibility.

Versions and scope may change as development progresses.

## Feedback and contributions

Report problems or suggest improvements through [GitHub Issues](https://github.com/RevMikeG/harbour-ahead/issues). For navigation bugs, include the app version, Sailfish OS version, selected routing and map providers, and a description of the behaviour. Remove API keys and personal location details before posting logs or screenshots.

Contributions should target the development branch and preserve the existing licence and upstream attribution.

## Credits, licences and data

- Original application: [Driver by defecador](https://github.com/defecador/harbour-driver).
- Ahead development: [RevMikeG](https://github.com/RevMikeG).
- Navigation palette inspiration: [Pure Maps HERE Vector](https://github.com/RevMikeG/pure-maps-here-vector).
- Vector tiles: [OpenFreeMap](https://openfreemap.org/) and [OpenMapTiles](https://openmaptiles.org/), based on [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.
- HERE services: © HERE, subject to [terms](https://legal.here.com/en-gb/terms) and [privacy policy](https://legal.here.com/en-gb/privacy).
- TomTom driving services: © TomTom, subject to applicable [developer terms](https://developer.tomtom.com/terms-and-conditions).
- Map rendering: [Mapbox GL QML](https://github.com/rinigus/mapbox-gl-qml) 3.2.1 and QMapLibre 3.0.0+git2 (MapLibre GL Native), staged from Chum for local ARM64 builds. The corresponding mapping source archive is provided alongside the RPM in the GitHub release assets; upstream licence notices are included in the packaged application.
- Offline speech: PicoTTS, Apache 2.0; see `third_party/picotts/` for upstream notices and revision information.
- Font and icon assets retain their own licences: see `assets/fonts/OFL.txt` and `assets/fonts/LICENSE-MaterialIcons.txt`.

Ahead is distributed under **GPL-3.0-or-later**. See [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT). Third-party services, data, fonts and other assets remain subject to their respective terms and licences. The application's open-source licence does not grant additional rights to commercial mapping or routing data.
