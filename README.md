# Ahead

**Open mapping. Flexible routing. Clear guidance.**

Ahead is an independent navigation and multimodal journey planner for Sailfish OS. It brings together OpenStreetMap-based vector maps, commercial routing services and native turn-by-turn guidance.

Ahead is a modified fork of [Driver](https://github.com/defecador/harbour-driver) by defecador. It is free and open-source software, licensed under GPL-3.0-or-later.

> **Development status: 0.9.1.** This branch is under active development. TomTom routing, lane guidance and the new map styles are experimental and require further road testing. Ahead is not affiliated with HERE, TomTom or OpenFreeMap.

## Features

- Driving, walking, cycling and public transport journey planning.
- Turn-by-turn navigation, GPS route matching and off-route recalculation.
- Independent selection of map background and driving routing provider.
- OpenFreeMap vector mapping, with custom HERE-inspired daytime colours and a dark nighttime palette adapted from [Pure Maps HERE Vector](https://github.com/RevMikeG/pure-maps-here-vector).
- Bright magenta selected route, alternative routes and congestion colouring.
- Optional tilted, heading-up driving view with 3D buildings.
- Driving-focused guidance with enlarged maneuver text, junction information, distance, arrival time and current speed.
- Experimental TomTom lane guidance within 750 metres of the relevant lane section, when the provider supplies usable lane data.
- Visual driving maneuver banner limited to the next two miles, except when off route.
- Free-drive mode, without a planned destination.
- Restore the last reliable GPS location on startup, without treating it as a live fix.
- Offline road-sign data packs for supported areas, with configurable warnings.
- Metric or imperial units, automatic sunrise/sunset, manual day/night themes and the Classic interface.

## Map and routing providers

The background map and driving routing engine are independent. For example, you can use OpenFreeMap for the map and TomTom for driving directions.

| Function | Provider |
| --- | --- |
| Vector background (default) | OpenFreeMap / OpenMapTiles / OpenStreetMap |
| Optional raster background | HERE Explore or Satellite |
| Driving routes and off-route recalculation | HERE (default) or experimental TomTom |
| Traffic-aware driving route calculation | Selected driving routing provider |
| General map traffic overlay | HERE |
| Address and place search | HERE |
| Walking and standard cycling routes | HERE |
| Green cycling option | Valhalla / FOSSGIS / OpenStreetMap |
| Public transport | HERE |
| Downloadable road alerts | OpenStreetMap-derived sign packs |

### Map appearance

In **Settings → Map provider**, choose:

- **OpenFreeMap:** free public vector tiles, with no map API key required.
- **HERE:** HERE raster maps, requiring a HERE key.
- **Automatic:** HERE in flat view and OpenFreeMap in the pitched view (where a HERE key is available).

The vector map has three label-density settings: **Minimal** (default), **Normal**, and **Detailed**. Minimal mode increases road-label spacing and suppresses some road shields and points of interest to reduce distractions.

Day and night styles are intended to resemble the palettes used by the customised Pure Maps HERE Vector project. The vector and raster maps are not identical: their underlying road geometry, data and rendering differ.

The selected route is magenta (`#E300FF`), with slower sections highlighted in orange or red when traffic data is available. Disabling the general HERE traffic overlay in Map layers does not disable traffic-aware route calculation.

## Getting started

### Sailfish OS

Install the ARM64 RPM built for a compatible Sailfish OS target. The map renderer requires [mapboxgl-qml](https://github.com/rinigus/mapbox-gl-qml), available through [Chum](https://openrepos.net/content/chum). The RPM declares this dependency.

1. Open Ahead and review the service terms.
2. Open **Settings** and enter your HERE API key, then select **Test key**.
3. Optionally add a TomTom API key and select **TomTom** under Driving route provider.
4. Select your map provider, label density, theme and units.
5. Search for a destination, choose a route and start navigation.

### Upgrading from Driver

The refreshed 0.9.0 uses the independent `harbour-ahead` package and `io.github.RevMikeG/Ahead` configuration identity. Back up and manually copy settings and downloaded packs from the old Driver identity before launching Ahead. The old package may be removed after verifying the new installation.

### HERE API key

Create an account at the [HERE developer portal](https://developer.here.com/) and obtain an API key with access to the services you intend to use. Enter it in Ahead's settings.

HERE is used for search, public transport, walking, standard cycling, optional car routing, and raster maps. The traffic overlay follows the selected driving provider. Selecting TomTom for driving does not remove all HERE usage. Ahead requests only the selected transport mode, retaining results for the current origin and destination. Selecting additional modes requests their routes on demand.

### TomTom API key (optional)

Create an account at the [TomTom developer portal](https://developer.tomtom.com/) and obtain a key with Routing API access. In Ahead:

1. Enter the key under **TomTom API key**.
2. Set **Driving route provider** to **TomTom**.
3. Calculate a new driving journey.

TomTom routing requests include live traffic and traffic sections. The app uses the returned journey duration and congestion information, plus lane data where available.

TomTom support is experimental. Country-specific toll avoidance is not implemented. TomTom route-derived legal speed limits are requested when planning routes and recalculating; downloaded road data remains the fallback. HERE remains the default routing provider and can be selected again at any time.

Settings displays monthly UTC request counts for HERE, TomTom and Valhalla. Counts are local to the device, include failed attempts and exclude map/traffic tiles handled by the renderer. They are not provider billing totals.

API keys are supplied by users, not bundled with the app. Review each provider's current pricing, quotas, terms and privacy policy before using its services. Free vector tiles do not mean unlimited commercial routing or traffic requests.

## Navigation and traffic

The app tracks progress along the selected route, displays the upcoming maneuver and recalculates the route when you stray from it. Driving instructions use structured junction data when provided by the routing service; roundabout exit numbers and motorway information depend on the returned data.

Traffic is considered during initial car route calculation and off-route recalculation. The optional traffic overlay follows the selected driving routing provider. A missing provider key disables its traffic layer rather than silently using the other provider.

**Version 0.9.1 does not periodically re-evaluate the existing route or proactively offer faster routes when congestion develops.** The planned delay displayed in driving guidance comes from the calculated itinerary, rather than a continuously refreshed traffic estimate.

Public transport guidance follows the individual legs of a journey, including walking connections, departure countdowns and stop information. Walking and cycling navigation also support adding intermediate stops. Feature availability depends on the data supplied by each provider.

Use Ahead as a navigational aid, not as a substitute for road signs, traffic regulations or your own judgment. Configure the app and review route alternatives while safely parked.

## Road alerts and sign packs

Free drive and road alerts use downloadable OpenStreetMap-derived country packs. In **Settings → Sign data by country**, download the areas you need. Warning coverage depends on installed packs and the completeness of the source data.

Supported features include:

- Stop and give-way warnings.
- Optional speed camera warnings (disabled by default).
- Speed-limit display using available route data or downloaded local speed-limit data.

Speed-limit and camera information may be missing, outdated or incorrect. Some jurisdictions restrict speed camera warnings. Check local rules before enabling them.

The current client downloads packs from the original [Driver signpacks release](https://github.com/defecador/harbour-driver/releases/tag/signpacks), not a separate Ahead release.

For pack maintainers:

- `tools/signpacks/build_pack.py <extract.osm.pbf> <out.drsp>` builds a warning pack (requires Python and osmium).
- `tools/signpacks/build_limits.py` generates corresponding `.drsl` speed-limit data.
- `tools/signpacks/test_build_*.py` contains pack tests.
- `.github/workflows/signpacks.yml` defines pack generation using Geofabrik extracts and publication of the index and assets.

## Connectivity and privacy

Ahead is primarily an online navigation app. OpenFreeMap does not require a key, but fetching map tiles, searching places and calculating routes normally require an internet connection. Downloaded road-alert packs provide local warning data; they do not provide full offline mapping, search or routing.

Depending on the feature and selected provider, search terms, location, route endpoints and API credentials are sent to the relevant external services. Review their privacy policies. Keep API keys private and remove credentials or sensitive journey details from logs before sharing them.

## Building from source

The active development branch is `development`. The original default branch is not the Ahead development branch.

```bash
git clone --branch development https://github.com/RevMikeG/harbour-ahead.git
cd harbour-ahead
```

### Sailfish OS (Qt 5)

Install the [Sailfish OS SDK](https://sailfishos.org/wiki/Application_SDK) and an appropriate ARM64 build target. The tested development target is `SailfishOS-5.1.0.11-aarch64`; substitute your installed target name if different.

```bash
sfdk -c target=SailfishOS-5.1.0.11-aarch64 build
```

The RPM spec runs the C++ test suite during packaging. Expected application RPM for version 0.9.1:

```text
RPMS/harbour-ahead-0.9.1-1.aarch64.rpm
```

Copy the RPM to your Sailfish device and install as a developer:

```bash
devel-su rpm -Uvh ~/Downloads/harbour-ahead-0.9.1-1.aarch64.rpm
```

A separate fixtures RPM is generated for UI development and is not required for ordinary navigation. Device runtime compatibility and the final application build should be checked before distribution.

### Developer flags

- `--fixtures`: use local sample API responses rather than the network for fixture-backed requests.
- `--dev-screen=<name>`: open a development screen (e.g. `freedrive`, `signdata`).
- `--dev-grab=<path.png>`: capture a development screenshot and exit.
- `--dev-dark` / `--dev-light`: force dark or light appearance.

Fixture mode is intended for UI and regression testing, not for real journeys.

## Roadmap

The following features are planned, not yet available:

- **0.9.1 target:** implement proactive TomTom traffic monitoring with updated ETA and faster-route suggestions. Development and release testing will focus on Sailfish OS.
- Improved roundabout diagrams based on actual exit geometry and driving side.
- Further motorway and lane guidance refinements.
- TomTom traffic overlay and investigation of route speed-limit support.
- Native Sailfish main-map controls, dynamic three-minute lookahead zoom, on-demand transport-mode routing, provider-matched traffic overlays, API usage reporting, Harbour validation and release packaging.
- **1.0.0 target:** first stable public release, subject to testing and service licence review.
- **1.x target:** downloadable regional OpenStreetMap-based maps for use without a network connection, with local storage management, updates and a clear offline-map indicator. Download infrastructure and tile licensing must be suitable for bulk/offline use; the public OpenFreeMap endpoint must not be assumed to support bulk downloads.
- **2.0 target:** full offline driving route calculation and off-route recalculation using downloaded regional routing data and an on-device routing engine. Retain HERE and TomTom as optional online providers for live traffic and connected navigation. Offline destination search is also a goal, subject to storage and engine feasibility.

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
- Green cycling: Valhalla via FOSSGIS, based on OpenStreetMap.
- Map rendering: Mapbox GL QML on Sailfish OS.
- Font and icon assets retain their own licences: see `assets/fonts/OFL.txt` and `assets/fonts/LICENSE-MaterialIcons.txt`.

Ahead is distributed under **GPL-3.0-or-later**. See [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT). Third-party services, data, fonts and other assets remain subject to their respective terms and licences. The application's open-source licence does not grant additional rights to commercial mapping or routing data.
