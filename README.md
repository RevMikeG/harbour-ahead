# Ahead

Get **Ahead.**

*Plan your journey. Explore your route. Find your way.*

Ahead is an independent, native navigation and multimodal journey planner for Sailfish OS, combining OpenStreetMap-based maps, commercial routing services and turn-by-turn guidance.

[Download Ahead](https://github.com/RevMikeG/harbour-ahead/releases) · [Report an issue](https://github.com/RevMikeG/harbour-ahead/issues)

## Features

### New in Ahead 1.1

- Plan driving journeys with up to five intermediate stops, using saved places, search or a point selected on the map.
- Add, skip, remove or reorder stops and change the destination during a journey.
- Find EV charging stations nearby, near your destination or along your route, with connector, power and network filters.
- Preview the additional driving time and distance before adding a charging stop.
- Switch the charging map layer on independently of traffic.
- Navigate Settings using expandable sections, with only one open at a time.
- Passenger confirmation protects journey editing while moving; unanswered prompts close after ten seconds.

### Other features

- Driving, walking, cycling and public transport journey planning.
- Turn-by-turn navigation with automatic off-route recalculation and offline spoken guidance.
- OpenFreeMap vector maps, optional HERE raster maps and independent selection of driving routing provider.
- 3D driving view, speed-dependent zoom, day and night themes and free-drive mode.
- Live HERE or TomTom traffic, journey traffic bar with incident symbols, updated arrival estimates and optional faster-route suggestions.
- Independent controls for map traffic overlays and traffic incident collection.
- Junction and roundabout diagrams, individual HERE roundabout guidance where detailed manoeuvres are available, and experimental TomTom lane guidance where supported.
- Fastest and shortest cycling routes.
- Public transport itineraries, walking connections, departure countdowns and stop information.
- Downloadable speed-limit and speed-camera data packs, with optional warnings.
- Saved destinations, recent searches, metric and imperial units.
- Multilingual interface and offline speech in English, German, French, Spanish and Italian.
- GPS-loss detection and automatic guidance recovery.
- Optional current-road display in driving navigation and free drive; uses HERE reverse geocoding when route data is unavailable.

## Installation

Download the aarch64 RPM from [GitHub Releases](https://github.com/RevMikeG/harbour-ahead/releases).

Ahead 0.9.4 and later target 64-bit ARM Sailfish OS devices. The mapping engine is included. The app is built using the Sailfish OS 5.1.0.11 SDK target.

1. Enable installation of untrusted software in Sailfish OS Settings.
2. Open the downloaded RPM and install it.
3. Launch Ahead and review the service terms.
4. Open **Menu → Settings → Routing and API keys** and enter your HERE API key.
5. Optionally enter a TomTom API key and select TomTom as the driving route provider.
6. For charging station discovery, enter your own Open Charge Map API key under **Settings → EV charging**.

Existing users can install updates over their current version. If an optional development fixtures package is installed, remove it or upgrade it alongside the main RPM.

## Maps and routing

The map background and driving route provider can be selected independently.

| Function | Provider |
| --- | --- |
| Default vector maps | OpenFreeMap / OpenMapTiles / OpenStreetMap |
| Optional raster maps | HERE |
| Driving and traffic | HERE (default) or TomTom |
| Place and address search | HERE |
| Walking and cycling | HERE |
| Public transport | HERE |
| EV charging locations | Open Charge Map and its data contributors |
| Downloadable speed limits and camera data | Ahead road-data packs, derived from OpenStreetMap via Geofabrik |

### API keys

- **HERE:** Obtain your own key from the [HERE developer portal](https://developer.here.com/). HERE is used for search, walking, cycling, public transport and optional driving, traffic and raster maps.
- **TomTom (optional):** Obtain a key from the [TomTom developer portal](https://developer.tomtom.com/) with access to the Routing API and, for traffic overlays, the Traffic API.

- **Open Charge Map (optional):** Register for your own API key at [Open Charge Map](https://openchargemap.org/).

OpenFreeMap vector maps do not require an API key. Selecting TomTom for driving does not remove the need for HERE for other services.

API keys are not included with Ahead. Provider pricing, quotas and terms apply. Settings includes local monthly API request counters; these are not provider billing totals.

### Language and voice

Select your preferred language in **Settings**: System language, English (UK), English (US), Deutsch, Français, Español or Italiano. Restart Ahead to apply the change.

The language selection controls the interface, routing requests and bundled PicoTTS voice. Both English variants share the British English interface. Unsupported system languages fall back to British English. Speech synthesis works offline and does not require a system text-to-speech service. Map labels and provider-supplied text depend on their sources.

## EV charging

Open **Settings → EV charging** to save your key and choose a preferred connector and minimum power. Enable the charging overlay from Map appearance or Settings. Zoom in to see nearby charging stations. Tap a marker for station details, or choose charging stations in place search or the journey planner. Along-route searches cover a limited corridor and distance; results are not exhaustive. Detour previews estimate additional driving time and distance, excluding charging time. Reported availability is not a live guarantee; verify connector compatibility, access, pricing and availability before travelling. Station details identify the original data provider and applicable licence. Ahead requests openly licensed records only.

## Navigation and road alerts

Ahead supports traffic-aware driving routes, automatic recalculation, and optional proactive traffic checks. Faster-route suggestions can be disabled, offered for confirmation or accepted automatically. When enabled, proactive checks may generate up to 12 additional routing requests per hour.

Download speed-limit and camera data for supported areas through **Settings → Warnings while driving → Speed limits & camera data**. Ahead publishes its own [European road-data packs](https://github.com/RevMikeG/harbour-ahead/releases/tag/signpacks), currently covering 47 European regions. The packs are derived from Geofabrik OpenStreetMap extracts, with automated rebuilds scheduled for the first day of each month. Once downloaded, the data is available offline.

Opening the road-data settings checks the published country index and displays available updates where detected. Existing users upgrading to 0.9.5 should re-download their road-data packs to ensure they have the latest data.

Route-provided speed limits are preferred where available, with downloaded data as a fallback. Speed-camera warnings are disabled by default.

Always follow road signs, traffic regulations and local restrictions on camera warnings. Navigation instructions and road-alert data may be inaccurate or incomplete. Configure the app and review routes while safely parked.

## Self-hosted traffic information (experimental)

Ahead can optionally connect to a traffic information server you operate yourself. The companion project, [Ahead Open Traffic](https://github.com/RevMikeG/ahead-open-traffic), collects and normalises supported road authority feeds and provides a read-only JSON API. No hosted traffic server or credentials are supplied with Ahead. A custom server is not required for ordinary HERE or TomTom routing and traffic.

### Current country coverage

| Country | Feed | Current support |
| --- | --- | --- |
| Finland (FI) | Fintraffic Digitraffic | Implemented experimental incident and roadworks snapshots; recommended starting point for self-hosting. |
| France (FR) | Bison Futé | Implemented experimental incident snapshots for the non-concession national road network; hourly source, explicit point locations only. |
| Netherlands (NL) | NDW | Experimental DATEX II adapter and app support; verify live compatibility and dataset-specific redistribution permissions before serving. |
| United Kingdom (GB) | National Highways | Private development support for England's strategic road network: NTIS incidents, observed motorway signals and traffic, and National Highways API message signs, speed restrictions and closures. Requires your own authorised access; not a public open feed. |
| Germany (DE) | Motorway data | Server-side restricted evaluation only; not currently retrieved by Ahead. |

Other countries are not yet supported by the custom traffic integration. This table describes implemented adapters and client support, not independently verified live availability or nationwide coverage. Commercial traffic coverage and offline road-data packs are separate.

### 1. Run the collector and read-only API

On a Linux server with Git and Python 3 (the container uses Python 3.13):

```bash
git clone https://github.com/RevMikeG/ahead-open-traffic.git
cd ahead-open-traffic
python3 -m unittest discover -s tests -v
python3 collector.py --once --country FI --country FR
```

Check that `data/FI.json` and `data/FR.json` exist and contain fresh snapshots. In one terminal, keep the collector running:

```bash
python3 collector.py --country FI --country FR
```

In a second terminal in the same repository directory, run the API:

```bash
python3 public_feed.py --country FI --country FR
```

Test locally from a third terminal:

```bash
curl --fail --compressed http://127.0.0.1:8768/v1/countries/FI.json
curl --fail --compressed http://127.0.0.1:8768/v1/countries/FR.json
```

The collector polls every five minutes by default. The API listens on loopback only and rejects expired snapshots. HTTP 503 indicates unavailable or stale data, rather than an empty road network. For permanent operation, supervise both processes using your own service manager, with the repository as their working directory. Add `--country NL` to both processes only after checking the NDW source terms and adapter compatibility.

### 2. Provide secure HTTPS access

Ahead accepts a valid HTTPS origin, for example `https://traffic.example.com`, not a URL ending in an API path. Configure a reverse proxy with a trusted TLS certificate to forward the read-only API to `http://127.0.0.1:8768`. Do not publish the raw data directory, ingestion endpoints, database files or internal diagnostic services.

For a personal authenticated service, the API supports the environment variables `AHEAD_ACCESS_ID` and `AHEAD_ACCESS_PASSWORD`. Set both to independently generated secrets in a protected service environment file before starting the API; Ahead sends these as the `CF-Access-Client-Id` and `CF-Access-Client-Secret` HTTPS headers. Ensure the proxy forwards these headers and does not log their values.

Alternatively, an owner-only Cloudflare Access tunnel can authenticate a service token before forwarding to the loopback API. Follow the companion project's [deployment notes](https://github.com/RevMikeG/ahead-open-traffic#owner-only-tunnel-deployment), including its required service-token-only policy and `--trusted-access-tunnel` option. Do not combine that option with the API environment credentials. Verify unauthenticated requests are denied before using restricted data. Never expose the loopback ports directly to the internet.

### 3. Connect Ahead

1. Open **Menu → Settings → Custom traffic server**.
2. Enter your HTTPS origin in **Server URL**.
3. Enter the access ID and access secret if your server requires them; otherwise leave both blank.
4. Select **Save traffic server**, then **Test connection**. The test checks the Finnish snapshot specifically, so keep FI enabled even if you primarily use another country's feed.
5. Enable **Custom traffic server** and **Traffic incidents**. The **Traffic map overlay** setting is independent and may remain disabled.
6. Optionally enable **Private provider only for incidents** to use the custom FI/FR/NL feed instead of commercial incident requests. The UK private feed is retrieved separately when enabled and relevant to the route. Routing, map traffic and commercial travel-time estimates are unaffected by this switch.

Enable the journey bar in navigation settings if you want route-related incident markers. Approximate open-feed matches are informational only.

### 4. Optional private National Highways integration (UK)

This is an advanced, restricted development configuration, not part of the default collector. Obtain your own National Highways feed access and confirm that your subscriber terms permit your intended personal use before proceeding. NTIS push ingestion and the National Highways subscription-key API are separate services.

For the subscription-key API, store your own key in a private file (permissions 0600), then run the following in separate supervised processes, from the companion repository:

```bash
python3 -u nh_hybrid.py --key-file /path/to/private/nh-api-key
python3 -u nh_compact.py
```

The worker writes its persistent database under `data/nh-api/persistent/`; the compact read API listens on loopback port 8771. Once fresh data is available, test locally:

```bash
curl --fail --compressed 'http://127.0.0.1:8771/v1/countries/GB.mobile.vms.json?bbox=-3,53,-1,54'
```

To allow the authenticated read-only gateway to forward compact UK requests, set `AHEAD_ENABLE_PRIVATE_NH=1` in its protected environment, configure both access credentials as described above, and start:

```bash
python3 public_feed.py --country FI --country FR --enable-private-uk
```

For the alternative trusted Access tunnel configuration, also follow the gateway's owner-access verification requirements (`AHEAD_NH_OWNER_ACCESS_VERIFIED=1` only after verifying access enforcement). Never publish port 8771. NTIS incidents and observed signals/fused traffic require the separate receiver, processing and reference-data pipeline described in the [companion README](https://github.com/RevMikeG/ahead-open-traffic); the subscription-key worker alone does not provide them.

Ahead supports the compact message-sign, speed-restriction and closure endpoints for informational journey bar markers. It also supports an optional authenticated Street Manager roadworks endpoint for England, subject to authorised server access. These feeds are private, approximate, non-navigation-authoritative and not for redistribution. They must not override legal speed limits or routing instructions. Availability depends on feed freshness, access permissions and geographic matching; on-road testing is ongoing.

### API compatibility and data rights

The standard country endpoints are `/v1/countries/FI.json`, `FR.json` and `NL.json` under the same path. Compatible independently developed servers should return schema version 1 JSON with the country code, UTC generation and expiry timestamps, and an incident array containing stable IDs, supported types, start/end times, valid GeoJSON geometry and source attribution. See the companion collector and Ahead's `TrafficIncidents::parseOpen` for the exact contract. Responses must be fresh, HTTP 200, at most 8 MiB decoded, and served without redirects.

Retain provider attribution and comply with each dataset's terms. The software licence does not grant redistribution rights over third-party traffic data. Never expose restricted data publicly. Country requests and UK bounding-box or road queries reveal information about the area being travelled; use a server you trust and protect its logs and credentials.

## Connectivity and privacy

Ahead uses audio permission for spoken navigation, audible alerts and optional custom voice warnings. The microphone is used when you explicitly record a custom warning in Settings.

Ahead is primarily an online navigation application. Map tiles, place search and route calculation normally require internet access. Offline voice guidance and downloaded road-alert data remain available without connectivity. Guidance on an existing route can continue with a usable GPS fix, but new routes require a connection.

Depending on the selected services, location, search terms, route endpoints, charging-search coordinates and API credentials are sent to the relevant providers. Review their privacy policies and keep API keys private.

## Roadmap

| Version | What's coming |
| --- | --- |
| **1.0** | First stable release. |
| **1.1 (current)** | More flexible journeys with multiple stops, the freedom to change plans along the way, and easier discovery of EV charging stations. |
| **1.2** | Better public transport planning, with more journey choices and up-to-date departure information where available. |
| **1.3** | Easier discovery of places to eat, shop and visit, with map-based search results and opening-hours filters. |
| **1.4** | Greater freedom to travel without an internet connection, with downloadable maps, offline search and navigation. |

Alongside these releases, work continues to improve traffic information and expand European coverage.

Planned features are subject to testing, data availability and technical feasibility.

## Feedback and contributions

Report bugs or suggest improvements through [GitHub Issues](https://github.com/RevMikeG/harbour-ahead/issues). Please include your device, Sailfish OS version, Ahead version and selected map and routing providers. Remove API keys and personal location details from screenshots and logs.

Ahead is open source. Contributions should target the `development` branch. See [building from source](docs/BUILDING.md) for developer instructions.

## Credits and licences

Ahead originated from [Driver](https://github.com/defecador/harbour-driver) by defecador and contributors, and has been extensively developed by [RevMikeG](https://github.com/RevMikeG) since 2026. Original copyright notices are retained.

- Vector maps: [OpenFreeMap](https://openfreemap.org/), [OpenMapTiles](https://openmaptiles.org/) and [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.
- Map palette inspiration: [Pure Maps HERE Vector](https://github.com/RevMikeG/pure-maps-here-vector).
- HERE services: © HERE, subject to [terms](https://legal.here.com/en-gb/terms) and [privacy policy](https://legal.here.com/en-gb/privacy).
- Charging locations: [Open Charge Map](https://openchargemap.org/) and its data contributors, under the individual data-provider licences shown in station details; see [terms](https://openchargemap.org/about/terms).
- TomTom services: © TomTom, subject to [developer terms](https://developer.tomtom.com/terms-and-conditions).
- Map rendering: [Mapbox GL QML](https://github.com/rinigus/mapbox-gl-qml) and QMapLibre (MapLibre GL Native). Corresponding mapping source archives accompany the ARM64 release RPMs.
- Offline speech: PicoTTS, Apache 2.0; upstream notices are in `third_party/picotts/`.
- Road-data packs: [Ahead European Road Data](https://github.com/RevMikeG/harbour-ahead/releases/tag/signpacks), built from [Geofabrik](https://download.geofabrik.de/) extracts of [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. The pack format and original tooling originate from Driver.
- Font and interface icon assets retain their respective licences in `assets/fonts/`.

Ahead is licensed under **GPL-3.0-or-later**. See [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT). Third-party components, services and data remain subject to their respective licences and terms.

Ahead is independent and is not affiliated with HERE, TomTom, OpenFreeMap or Open Charge Map.
