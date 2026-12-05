# Ahead

Get **Ahead.**

*Plan your journey. Explore your route. Find your way.*

Ahead is an independent, native navigation and multimodal journey planner for Sailfish OS, combining OpenStreetMap-based maps, commercial routing services and turn-by-turn guidance.

[Download Ahead](https://github.com/RevMikeG/harbour-ahead/releases) · [Report an issue](https://github.com/RevMikeG/harbour-ahead/issues)

## Features

- Driving, walking, cycling and public transport journey planning.
- Turn-by-turn navigation with automatic off-route recalculation and offline spoken guidance.
- OpenFreeMap vector maps, optional HERE raster maps and independent selection of driving routing provider.
- 3D driving view, speed-dependent zoom, day and night themes and free-drive mode.
- Live HERE or TomTom traffic, journey traffic bar, updated arrival estimates and optional faster-route suggestions.
- Junction and roundabout diagrams, with experimental TomTom lane guidance where supported.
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
4. Open **Menu → Settings** and enter your HERE API key.
5. Optionally enter a TomTom API key and select TomTom as the driving route provider.

Existing users can install updates over their current version.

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
| Downloadable speed limits and camera data | Ahead road-data packs, derived from OpenStreetMap via Geofabrik |

### API keys

- **HERE:** Obtain your own key from the [HERE developer portal](https://developer.here.com/). HERE is used for search, walking, cycling, public transport and optional driving, traffic and raster maps.
- **TomTom (optional):** Obtain a key from the [TomTom developer portal](https://developer.tomtom.com/) with access to the Routing API and, for traffic overlays, the Traffic API.

OpenFreeMap vector maps do not require an API key. Selecting TomTom for driving does not remove the need for HERE for other services.

API keys are not included with Ahead. Provider pricing, quotas and terms apply. Settings includes local monthly API request counters; these are not provider billing totals.

### Language and voice

Select your preferred language in **Settings**: System language, English (UK), English (US), Deutsch, Français, Español or Italiano. Restart Ahead to apply the change.

The language selection controls the interface, routing requests and bundled PicoTTS voice. Both English variants share the British English interface. Unsupported system languages fall back to British English. Speech synthesis works offline and does not require a system text-to-speech service. Map labels and provider-supplied text depend on their sources.

## Navigation and road alerts

Ahead supports traffic-aware driving routes, automatic recalculation, and optional proactive traffic checks. Faster-route suggestions can be disabled, offered for confirmation or accepted automatically. When enabled, proactive checks may generate up to 12 additional routing requests per hour.

Download speed-limit and camera data for supported areas through **Settings → Speed limits & camera data**. Ahead publishes its own [European road-data packs](https://github.com/RevMikeG/harbour-ahead/releases/tag/signpacks), currently covering 47 European regions. The packs are derived from Geofabrik OpenStreetMap extracts, with automated rebuilds scheduled for the first day of each month. Once downloaded, the data is available offline.

Opening the road-data settings checks the published country index and displays available updates where detected. Existing users upgrading to 0.9.5 should re-download their road-data packs to ensure they have the latest data.

Route-provided speed limits are preferred where available, with downloaded data as a fallback. Speed-camera warnings are disabled by default.

Always follow road signs, traffic regulations and local restrictions on camera warnings. Navigation instructions and road-alert data may be inaccurate or incomplete. Configure the app and review routes while safely parked.

## Connectivity and privacy

Ahead requires audio permission solely for spoken navigation instructions and audible alerts. Sailfish OS describes this permission as allowing both playback and recording, but Ahead does not use the microphone or record audio.

Ahead is primarily an online navigation application. Map tiles, place search and route calculation normally require internet access. Offline voice guidance and downloaded road-alert data remain available without connectivity. Guidance on an existing route can continue with a usable GPS fix, but new routes require a connection.

Depending on the selected services, location, search terms, route endpoints and API credentials are sent to the relevant providers. Review their privacy policies and keep API keys private.

## Roadmap

| Version | Planned features |
| --- | --- |
| **1.0** | First stable ARM64 release, responsive portrait layouts and intended Jolla Store submission |
| **1.1** | Expanded journey planning, route exploration and public transport capabilities |
| **1.2** | Further improvements to journey planning, travel information, map exploration and connectivity resilience |

The roadmap is subject to testing, data availability and technical feasibility.

## Feedback and contributions

Report bugs or suggest improvements through [GitHub Issues](https://github.com/RevMikeG/harbour-ahead/issues). Please include your device, Sailfish OS version, Ahead version and selected map and routing providers. Remove API keys and personal location details from screenshots and logs.

Ahead is open source. Contributions should target the `development` branch. See [building from source](docs/BUILDING.md) for developer instructions.

## Credits and licences

Ahead is a modified fork of [Driver](https://github.com/defecador/harbour-driver) by defecador, developed by [RevMikeG](https://github.com/RevMikeG).

- Vector maps: [OpenFreeMap](https://openfreemap.org/), [OpenMapTiles](https://openmaptiles.org/) and [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.
- Map palette inspiration: [Pure Maps HERE Vector](https://github.com/RevMikeG/pure-maps-here-vector).
- HERE services: © HERE, subject to [terms](https://legal.here.com/en-gb/terms) and [privacy policy](https://legal.here.com/en-gb/privacy).
- TomTom services: © TomTom, subject to [developer terms](https://developer.tomtom.com/terms-and-conditions).
- Map rendering: [Mapbox GL QML](https://github.com/rinigus/mapbox-gl-qml) and QMapLibre (MapLibre GL Native). Corresponding mapping source archives accompany the ARM64 release RPMs.
- Offline speech: PicoTTS, Apache 2.0; upstream notices are in `third_party/picotts/`.
- Road-data packs: [Ahead European Road Data](https://github.com/RevMikeG/harbour-ahead/releases/tag/signpacks), built from [Geofabrik](https://download.geofabrik.de/) extracts of [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. The pack format and original tooling originate from Driver.
- Font and interface icon assets retain their respective licences in `assets/fonts/`.

Ahead is licensed under **GPL-3.0-or-later**. See [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT). Third-party components, services and data remain subject to their respective licences and terms.

Ahead is independent and is not affiliated with HERE, TomTom or OpenFreeMap.


<img width="300" height="660" alt="Brooke Street Navigation Map" src="https://github.com/user-attachments/assets/43f5d214-c908-4916-be47-7db36ac3ed9d" />
<img width="300" height="660" alt="Screenshot_20261205_155934_001" src="https://github.com/user-attachments/assets/b23b6805-8776-4832-9b12-c4364ed86890" />
<img width="300" height="660" alt="Screenshot_20261205_155850_001" src="https://github.com/user-attachments/assets/6ab3f1dd-c970-463f-b176-8b2707785974" />
