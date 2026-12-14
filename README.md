# Ahead

Get **Ahead.**

*Plan your journey. Explore your route. Find your way.*

Ahead is a native navigation and multimodal journey planner for Sailfish OS. It brings driving, walking, cycling and public transport together in one application, with interactive maps, live journey information and offline spoken navigation guidance.

[Download Ahead](https://github.com/RevMikeG/harbour-ahead/releases) · [Report an issue](https://github.com/RevMikeG/harbour-ahead/issues)

## What's new in 1.2.2

- A redesigned native Sailfish interface with ambience-aware pages, swipe-back navigation, pulley menus and an active cover.
- Improved public transport planning, with departure and arrival time selection, transport preferences and alternative journeys.
- Live departure and arrival boards, stop search, service details, calling points and service route maps.
- Public transport guidance, including notifications for approaching stops.
- Driving journeys with up to five intermediate stops, route editing and passenger confirmation.
- EV charging discovery near a location or along a route, with detour previews.
- Interactive map previews with a dedicated swipe-back banner.

## Explore and navigate

### Driving

- HERE or TomTom routing, automatic rerouting and traffic-aware journey estimates.
- Offline spoken turn-by-turn guidance, junction and roundabout instructions, and lane guidance where supported.
- Live traffic overlays, route congestion, incident markers and optional faster-route suggestions.
- Multiple intermediate stops, with options to skip, reorder, remove or add stops and change the destination.
- Speed limits, speed-camera warnings, audible overspeed alerts and downloadable road-data packs.
- 2D and 3D map views, automatic zoom, day and night palettes and free-drive mode.

### Walking, cycling and public transport

- Walking routes and alternative cycling routes.
- Public transport itineraries, including walking connections, departure and arrival times and changes.
- Stop search, departure and arrival boards, favourite stops and detailed service information.
- Calling points, accessibility information where available and service route maps.
- Journey guidance and notifications for approaching stops.

### Places and maps

- Address and place search, with country selection.
- Home, Work, saved places and recent destinations.
- Select a point directly on the map to view its details or use it in a journey.
- OpenFreeMap vector maps and optional HERE raster maps.
- Independent map, traffic and routing provider settings.
- Metric or imperial units and multilingual interface and speech.

## Installation

Download the aarch64 RPM from [GitHub Releases](https://github.com/RevMikeG/harbour-ahead/releases).

The 1.2.2 package targets 64-bit ARM Sailfish OS devices and includes its mapping engine. It is built for the Sailfish OS 5.1.0.11 SDK target.

1. Enable installation of untrusted software in Sailfish OS Settings if required.
2. Open the downloaded RPM and install it.
3. Launch Ahead and review the service terms.
4. Open **Menu → Settings → Routing and API keys** and configure the services you wish to use.
5. Optionally configure EV charging, traffic and road alerts.

Existing installations can be upgraded without uninstalling the application. If the optional development fixtures package is installed, remove it or upgrade it alongside the main RPM.

## Maps and services

| Function | Provider |
| --- | --- |
| Default vector maps | OpenFreeMap / OpenMapTiles / OpenStreetMap |
| Optional raster maps | HERE |
| Driving and commercial traffic | HERE or TomTom |
| Place and address search | HERE |
| Walking and cycling | HERE |
| Public transport planning and boards | Transitous; HERE routing where supported |
| EV charging | Open Charge Map and its data contributors |
| Downloadable road-alert data | Ahead road-data packs, derived from OpenStreetMap |

### API keys

- **HERE:** Obtain a key from the [HERE developer portal](https://developer.here.com/) for HERE search, routing, traffic and raster map services.
- **TomTom (optional):** Obtain a key from the [TomTom developer portal](https://developer.tomtom.com/) with access to routing and traffic services as needed.
- **Open Charge Map (optional):** Register for a key at [Open Charge Map](https://openchargemap.org/) to discover charging stations.

OpenFreeMap vector maps do not require an API key. Transitous public transport information is available without a personal Transitous API key. Service availability depends on the provider, geographic coverage and available data.

API keys are not supplied with Ahead. Provider pricing, quotas and terms apply. Local API request counters are estimates of application usage, not provider billing totals.

## Using Ahead

Open the main menu to search for places, plan journeys, find public transport stops or change map layers and settings. Choose a starting point and destination, then select driving, walking, cycling or public transport to compare available journeys.

Select a route to preview it on the map, or open its details for more information. Swipe right on the glowing back indicator in the route preview banner to return to the previous page. Pan and zoom the map normally outside the banner.

When driving, configure routes and settings while safely parked. Journey editing while moving requires passenger confirmation. Guidance and road alerts are advisory; always follow road signs and applicable laws.

## EV charging

Open **Settings → EV charging** to configure an API key, preferred connector and minimum power. Charging stations can be displayed on the map independently of traffic.

Search nearby, near a destination or along a driving route. View station information, filter results and preview the additional driving distance and time before adding a charging stop. Charging time is not included in the detour estimate.

Reported availability is not guaranteed to be live. Check connector compatibility, access, pricing and availability before travelling. Search results may not include every station.

## Public transport

Search for stations and stops, view departures or arrivals, save favourite stops and open individual services for calling points, accessibility information and route maps.

Plan journeys for departure now, a future departure or a desired arrival time. Choose preferred transport modes and explore earlier or later alternatives. Real-time information and accessibility details depend on the data supplied by transport operators; scheduled information may be displayed when live updates are unavailable.

## Navigation and road alerts

Traffic overlays and incident collection can be enabled independently. Faster-route suggestions can be disabled, offered for confirmation or accepted automatically. Proactive route checks may generate additional API requests.

Download supported country packs from **Settings → Warnings while driving → Speed limits & camera data**. The [European road-data packs](https://github.com/RevMikeG/harbour-ahead/releases/tag/signpacks) are derived from Geofabrik OpenStreetMap extracts and remain available offline after downloading.

Route-provided speed limits are preferred where available, with downloaded data as a fallback. Speed-camera warnings are disabled by default. Observe local restrictions on camera warnings.

## Optional self-hosted traffic

Ahead supports a configurable HTTPS traffic server through [Ahead Open Traffic](https://github.com/RevMikeG/ahead-open-traffic). This integration is optional and experimental; no hosted server or access credentials are included.

Supported configurations include country snapshots for Finland, France and the Netherlands, and restricted UK National Highways information for authorised private use. Coverage, freshness and access depend on the source and server configuration. Restricted traffic data must not be redistributed.

See the companion project's documentation for collector setup, secure HTTPS deployment and dataset-specific terms. In Ahead, configure the HTTPS origin and any required access credentials under **Settings → Custom traffic server**, save the configuration and check connectivity. Enable traffic incidents separately from the map overlay.

## Languages and connectivity

Choose System language, English (UK), English (US), Deutsch, Français, Español or Italiano in Settings. Restart Ahead to apply the language change. The bundled PicoTTS speech engine works offline and does not need a system text-to-speech service.

Ahead is primarily an online navigation application. Map tiles, search, route calculation, live traffic and public transport normally require connectivity. Spoken guidance and downloaded road-alert data work offline, and guidance on an existing route can continue with a usable GPS fix.

## Privacy

Ahead uses location for maps, search and navigation, internet access for configured online services, and audio access for spoken guidance and warning sounds. It does not offer microphone recording.

Depending on the enabled services, location, search terms, journey endpoints, charging-search coordinates and API credentials are sent to the relevant providers. Custom traffic requests may reveal information about the area being travelled. Use trusted services and keep API credentials private.

## Roadmap

Future development includes improved place discovery and downloadable maps with offline search and navigation. Availability depends on technical feasibility and data licensing.

## Help and source code

Report problems or suggest improvements through [GitHub Issues](https://github.com/RevMikeG/harbour-ahead/issues). Include the application version, Sailfish OS version, device and relevant service configuration. Remove personal location details and credentials from diagnostic information.

See [Building from source](docs/BUILDING.md) for compilation instructions.

## Licences and data attribution

Ahead is licensed under **GPL-3.0-or-later**. See [LICENSE](LICENSE), [COPYRIGHT](COPYRIGHT) and [mapping licences](docs/MAPPING-LICENSES.md) for copyright notices and third-party component information.

- Vector maps: OpenFreeMap, OpenMapTiles and [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL.
- HERE services: © HERE; [terms](https://legal.here.com/en-gb/terms) and [privacy policy](https://legal.here.com/en-gb/privacy).
- TomTom services: © TomTom; [developer terms](https://developer.tomtom.com/terms-and-conditions).
- Public transport: [Transitous](https://transitous.org/) and contributing transport datasets.
- Charging locations: [Open Charge Map](https://openchargemap.org/) and contributing providers; applicable licences are displayed in station details.
- Road-data packs: Geofabrik extracts of OpenStreetMap data, ODbL.
- Map rendering and offline speech: Mapbox GL QML, QMapLibre and PicoTTS; corresponding notices are included with the source and packages.

Third-party services and datasets remain subject to their respective terms. Ahead is independent and is not affiliated with the service providers.
