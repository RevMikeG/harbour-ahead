# Ahead 1.3.0-1: local Valhalla driving experiment

This development build adds Valhalla as an opt-in driving provider. HERE and
TomTom remain selectable and existing settings remain unchanged. The railway
backend, public transport, map renderer, search and map downloads are not
modified. No public routing server is used for the new provider.

## Phone setup

1. Install OSM Scout Server from SailfishOS:Chum (search for
   `harbour-osmscout-server`). Start it and select a profile with Valhalla
   routing enabled. In its Map Manager download routing data for a small
   region containing both journey ends and the route between them.
2. Start the server, or enable automatic activation for localhost requests.
   Ahead uses the documented local HTTP API at
   `http://127.0.0.1:8553/v2/route`. See
   [OSM Scout Server API](https://github.com/rinigus/osmscout-server/blob/master/README.api.md).
3. In Ahead, Settings > Routing and API keys > Driving route provider,
   select **Valhalla (local)**. Use saved locations or choose points on the map
   for routing without a HERE key; address search still uses HERE.
4. Plan a short route, inspect the result and test simulated guidance before
   using it on a real journey. Verify rerouting, intermediate stops, and a
   junction where the Valhalla response includes lane data.

## Implementation

The Valhalla request uses OSRM format, GeoJSON step shapes, auto costing,
provider instructions and break waypoints. Only explicit active and valid lanes
with a matching indicated direction at the maneuver anchor are shown. No
guessed lanes, live traffic speeds, closures or speed limits are generated.
Rerouting and charging detour comparison use the same local provider.
Live faster-route checks and country-specific toll avoidance are not available
with this provider. Existing configured traffic overlays are independent of
routing and may still access their own online provider.

Map rendering and POI/address search remain unchanged for this stage.
Downloaded routing graphs are separate from downloadable basemap tiles; a
future stage will connect MapLibre to the local tile/style service and add
offline search. Server startup and map download management are currently
performed in OSM Scout Server itself.

## Verification

New deterministic tests cover URL construction, lane normalization, missing
or invalid recommendations, wrong anchors, intermediate stops and malformed
routes. The RPM check also runs them. The source was reviewed against Valhalla
3.8.0's OSRM serializer. The development workspace did not have a functional
Qt SDK or Sailfish device; no compilation, live server test or phone validation
has been claimed. Run the SDK build, tests and device checks before release.

Valhalla is MIT licensed; OpenStreetMap data is subject to ODbL attribution and
database licensing. OSM Scout Server is a separately installed dependency.
This client uses its local API without redistributing its binaries or maps.

## 1.3.0-2 — downloaded basemap experiment

Select **Settings > Maps and appearance > Map provider > Downloaded maps
(local)**. In OSM Scout Server, enable the Mapbox GL vector map component and
download the vector maps and font data for the regions you need (in addition
to the Valhalla routing graph). Start the server. For POIs, choose Normal or
Detailed label density. Automatic/day/night theme selects the server's built-in
`osmbright` or `mc` style. Neither style is bundled into Ahead.

The style, vector tiles, glyphs and sprites are requested exclusively from
127.0.0.1:8553. Ahead rebuilds the resource URLs, rejects unsupported style
sources, and does not follow style redirects or fall back to online tiles.
The map renderer, camera, route lines and navigation controls are unchanged;
the local palettes have flat building footprints, even in the pitched driving
view. Online map providers are still selectable manually. Live raster traffic
is disabled with local maps; other optional live overlays, transit, address
search and traffic services remain separate and may still use the network.
No coverage detection or automatic downloading is implemented here.

If the style server is unavailable, the basemap is blank with a retry message.
Tap the message or wait for a foreground retry. A successful style request is
not evidence that all regional tiles or fonts are installed.

Verify on the device:
- Pan/zoom within a downloaded region; verify road labels, POIs, buildings.
- Change day/night and label density; check route overlays remain visible.
- Switch between online and downloaded maps, including during a route preview.
- With Wi-Fi/mobile data disabled and a GPS fix or a saved start point,
  plan and simulate a Valhalla route, including rerouting and lane guidance.
- Stop the server, select local maps, confirm the retry state; restart and
  confirm recovery. Check outside the downloaded region does not stream tiles.
- Existing driving providers and Darwin should remain usable when online.

The existing Valhalla test executable now also checks local map URL
construction, style normalization, label filtering, invalid styles and the
blank fallback. The SDK and rendering tests still require the maintainer's
build and device. No new map packages are redistributed by Ahead.

## 1.3.0-3 — offline address and POI search

In Settings > Routing and API keys, select Address and place search:
- **Automatic (follow maps)** (default): local search with downloaded maps,
  otherwise HERE, preserving the previous behaviour for online maps.
- **Downloaded search (local)**: always use OSM Scout Server search.
- **HERE (online)**: use the existing configured HERE key and country scopes.

In OSM Scout Server enable the geocoding/search component (Geocoder-NLP where
available) and download its search databases for the desired regions. These
are separate from the vector tiles and Valhalla routing graphs. Open Ahead's
normal Search page and type a town, street, postcode, address or named POI.
Results depend on the coverage of the downloaded OpenStreetMap search data;
addresses/postcodes are not guaranteed to be complete. Use the nearby
category menu to search within 10 km of the last known map/GPS location,
including fuel, static EV chargepoint locations, parking, restaurants, cafes,
supermarkets and pharmacies. A saved GPS fix is needed for proximity search;
free-text searches work without one. Separate online EV charging details,
live availability and route detour services remain unchanged.

The documented v2/search and v1/guide APIs are called on 127.0.0.1:8553 using
a separate network manager with no proxy or redirects, bounded response
sizes and timeouts. A failed local request does not fall back to HERE.
Changing provider clears the previous query; no query is replayed online.
The local provider covers all installed search regions; the online country
selector is hidden in local mode. A result's coordinates are used for pin
placement and Valhalla routing; no separate entrance is inferred. Named
results participate in the existing saved places, recent destinations, map
preview and route planner. Local reverse geocoding is not yet implemented:
map taps use coordinate pins, and the HERE reverse-geocoded road-name
fallback is suppressed in local mode (route-supplied street names remain).
Other online services remain independent.

Verification:
- Search for a town, address, postcode and named POI with downloaded data.
- Choose a nearby category with a known location and inspect distances.
- Open a result, plan a Valhalla route, and save/reopen the destination.
- Repeat in flight mode; test no matches and an unavailable server.
- Switch to HERE explicitly and test country scopes and search results.
- Check changing providers or editing a query cannot show stale results.

New deterministic tests cover URL escaping, location bias, nearby categories,
invalid and empty responses, coordinate validation and duplicate results.
The Sailfish SDK/device build and actual search database behaviour require
maintainer verification.

## 1.3.0-4 — POI visibility and discoverability

Downloaded map POI symbols and labels are enlarged in both day and night
styles, increasing with zoom. Collision detection remains enabled; the
minimal label density still hides POIs. Search now has a fixed Nearby POIs
button immediately below the text field. If using online search, the button
explicitly enables the downloaded search provider; it can be changed back
in Settings. Nearby category queries use the visible map centre when the
page opens, with the last known location as a fallback. A GPS fix is no
longer mandatory. Unnamed nearby results such as parking areas are retained.
The downloaded geocoder database is still required.

Device checks: inspect POI readability at several zoom levels in both
palettes, verify minimal density, open Nearby POIs without a current GPS
fix, check each category and named search in a downloaded area, and confirm
existing address search, online search and route planning. Deterministic
tests cover the new style sizing and unnamed nearby result handling.

## 1.3.0-5 — Search pulley and place contact details

Search's pulley now contains Nearby POIs alongside the existing EV charging
station search and, when relevant, Select on map. The category list is
expanded within Search, keeping the pulley inside the project's four-item
limit. Petrol stations use the offline OSM fuel category, not the existing
EV charging provider. The previous offline categories remain available,
with convenience shops, pubs, hotels, toilets, cash machines, hospitals,
railway stations, bus stops, places of worship and attractions added from
the documented Geocoder-NLP tag inventory. Closing the list restores the
previous search view. Explicitly enabling offline search still changes the
search provider and can be reversed in Settings.

Selecting an offline search result from ordinary Search opens Place details.
The geocoder's actual category, phone and HTTP(S) website fields are retained,
with the existing address/postcode and distance, and the website may be
opened explicitly. Missing contact data is omitted. Website schemes and
credentials are validated before a link is exposed. The current
OSM Scout Server search/guide responses do not expose opening hours.
Existing Place details directions, saving and charging/transit actions
remain intact.

Direct taps on rendered basemap POIs are not implemented: the documented
MapboxMap QML API does not expose a rendered-feature hit test. Do not
approximate a tapped feature with an unrelated nearby search result.

Device verification: open the pulley, choose each category, verify results
and select a known named POI with contact details; open its website and
check that a missing website is not shown. Verify normal address search,
saved destinations, EV charging, map previews and driving. Source tests
cover accepted category tags, contact-field preservation and rejected URL
schemes; SDK and device verification remain outstanding.

## 1.3.0-6 — select POIs on downloaded maps (experimental)

On the stationary, unpitched map with standard or detailed labels, zoom to
street level (15 or above) and tap a POI. The existing Chum renderer has no
public QML rendered-feature query. Ahead instead reads the same local
OpenMapTiles vector tile source (max zoom 14), including neighbours when a
tap falls near a tile boundary. It considers only point geometry in the
POI layer, uses the current style's rank filter and a bounded map-scale tap
radius, and deduplicates overlapping tile buffers. A single candidate
opens Place details; multiple candidates open a native selection page.
This is tile proximity, not a true rendered-label hit test; symbol
collision and text offsets may affect which candidate is returned.
No POI action is taken if a tile request fails. Existing long-press,
planning, map selection, EV/transit markers and active navigation are
preserved. No lookup is initiated in minimal label mode, during guidance,
free drive, route previews or when another native page is active.

For named map POIs, a separate local geocoder request may fill address,
postcode, phone and validated website. A unique exact-name match within
20 metres is required. The vector-tile coordinates, title and category
remain unchanged; missing/ambiguous contact information stays absent.
No online fallback and no new mapping dependency are introduced.

Device checks: tap isolated POIs and dense clusters at several street
zoom levels; select from the candidate list, use Back, open Place details
and check navigation/preview/saving. Test tiles near boundaries and
ordinary blank map taps, day/night, minimal labels, and flight mode.
Test names with and without known contact information. Test panning,
rapid taps and leaving the page before a response, and confirm existing
transit, charging and navigation gestures. Synthetic regression tests
cover MVT point decoding, ranks, unrelated layers, malformed messages,
tile boundaries, deduplication and strict geocoder association. SDK
compilation and actual renderer/tile responses require device verification.

## 1.3.0-7 — downloaded-map POI category filters

The Layers screen (Map appearance) now offers saved switches for petrol,
downloaded-map EV charging, parking, food and drink, groceries, other shops,
healthcare, transport, accommodation, attractions, worship and other POIs.
Show all and Hide all update all categories together. New installations
and upgrades start with all categories enabled; the existing minimal
label density still hides all POIs. These preferences apply to downloaded
maps only, not offline/online search, Open Charge Map or live transit
overlays. The settings remain available in minimal mode for later use.

A common OpenMapTiles classifier drives both the symbol-layer style filter
and the local MVT tap picker. It considers class and subclass (EV charging
takes precedence over fuel), retains the supplied rank filter and leaves
road/non-POI layers untouched. Requests in flight when filters change are
cancelled. Unrecognised types belong to Other; classification depends on
the tags supplied by the downloaded dataset. The existing tap-proximity
and symbol-collision limitation still applies.

Device verification: use the downloaded map in normal/detailed label mode,
switch categories individually and check visible icons, tap hidden and
visible POIs, switch day/night, restart Ahead, and test Show all/Hide all.
Confirm minimal labels and online maps, address/POI search, existing live
EV and transit layers, and driving navigation remain unchanged. Regression
tests cover the common classification and preservation of both POI layers'
filters, unrelated layers and the local tile picker. Actual renderer
evaluation, persistence and SDK builds still require verification.

## 1.3.0-8 — experimental offline map manager

Settings > Maps and appearance > Manage offline maps opens a native page
for the OSM Scout Server catalogue. The documented HTTP API does not
expose management; this optional integration uses the local session
D-Bus manager interface used by the server's GUI in version 3.1.7.
References (interface/behaviour only, no upstream source incorporated):
https://github.com/rinigus/osmscout-server/blob/3.1.7/gui/src/mapmanager.h
and https://github.com/rinigus/osmscout-server/blob/3.1.7/server/src/mapmanager.cpp.

The page reads the manager's status and merges its available, subscribed,
provided and reported-update lists by ID. It distinguishes regions the
server reports available on device from subscribed but incomplete
downloads. Dataset sizes are server estimates in MiB, not actual on-disk
usage and not necessarily remaining download bytes. The catalogue can be
filtered by name. Explicit Subscribe, Download subscribed maps, Check for
map updates and Download reported updates actions use server-managed
operations. No automatic downloads, direct file access, storage
configuration, external commands or deletion are implemented. The
server owns and may share these maps with other apps; unsubscription and
physical deletion remain in its own Map Manager. Geographic coverage
cannot be inferred from a region name or a successful style response.

Calls are asynchronous, serialized and fail closed. The page reports an
unavailable or incompatible interface rather than changing sandbox
permissions or falling back to guessing local files. Progress and errors
are reported by the server. Status polls only while this page is
foregrounded and the server is reported busy with a download/deletion;
manual refresh is always available. Existing local HTTP map, search and
routing requests are unchanged. Do not disable Sailjail to make this
work: app-to-app D-Bus may be restricted on the target device. Initial
storage/data-profile setup is still performed in the server GUI.

Device verification: open the page with the server running, verify
installed and subscribed regions against its GUI, and check the
catalogue filter, estimates, and update status. If the D-Bus interface is
blocked, record the displayed error. Only if it connects, try subscribing
to a small desired region and explicitly downloading it over Wi-Fi.
Observe progress, leave/re-enter the page, and verify the region after
completion. Stop the server and verify the failure state; recheck existing
local/online maps, search and navigation. Removal and coverage validation
are deferred. Parser regression tests exercise the distinct response
shapes, overlapping IDs, updates and invalid data; SDK build and actual
D-Bus access require device verification.

## 1.3.0-9 — Sailjail-compatible map setup and junction guidance

Device testing of 1.3.0-8 confirmed that the map manager's D-Bus
interface is blocked by Sailjail. Remove that integration and its Qt
D-Bus dependency; do not change sandbox permissions. Settings > Offline
maps setup now provides a bounded localhost HTTP activation check and
instructions for managing downloads in OSM Scout Server. A successful
check does not establish regional coverage, installed map data, or
routing engine readiness. No direct downloads or updates are performed
by Ahead.

Valhalla lane information distinguishes active recommended lanes
(solid blue), other explicitly compatible lanes (outlined blue), and
unrecommended/unknown lanes (muted). A compatible lane must have a
recognized valid indication present in its supplied directions; a
recommendation is still required for the entire lane display. Existing
navigation state and maneuver association guards remain in place.
Explicit step junction names, exits and sign destinations are preserved;
motorway class is accepted only from the intersection at the maneuver
anchor, not a later intersection. See Valhalla's OSRM route serializer:
https://github.com/valhalla/valhalla/blob/master/src/tyr/route_serializer_osrm.cc.
Unknown lane data is never inferred. No changes to spoken instructions.

Regression fixtures cover compatible versus recommended lanes, malformed
indications, exact intersection anchoring, sign data and activation
response validation. Host Qt/Sailfish SDK and device testing are still
required. On device, verify Scout Server stopped/running, no Sailjail
errors, local maps/search/routing, HERE guidance, active/compatible
lane distinction, exits and close successive motorway junctions while
stationary or with a passenger operating the test device.

## 1.3.0-10 — local routing connection resilience

1.3.0-9 passed maintainer device testing. Isolate Valhalla route
calculation (planning, rerouting and charging detour calculations) in a
dedicated network manager with no proxy, cookies, cached credentials,
redirects or automatic online fallback. On Qt 5 the local-only manager
explicitly permits loopback requests independently of the online manager.
The same local-only accessibility setting is reapplied before the
existing map-style, address/POI and Scout Server activation requests.
MapLibre tile rendering itself is unchanged.
Only the exact HTTP loopback routing endpoint is accepted. Each local
response has a 30-second deadline and a 32 MiB response limit, with
incremental reads and strict HTTP 200/JSON-object validation. Failures
return an explicit local routing error. The established navigation
failure handling keeps the previous route, retries with backoff and
preserves pending stops; no GPS matching or routing preference changes
are included here. HERE and TomTom still use the existing online path.

Regression tests check the endpoint and request attributes, proxy
configuration, invalid responses, redirects and the response size limit.
Qt 5.6 API compatibility was reviewed against upstream headers and
implementation; compilation and real-device offline behaviour still
need verification. Test with downloaded maps and a known in-region route,
using a map-selected origin initially to avoid cold GPS acquisition:
- With Wi-Fi and mobile data disabled, plan a Valhalla route and start
  guidance. Confirm downloaded maps, POI search and routing remain usable.
- Simulate a missed turn or use a passenger-operated device; confirm
  an existing route can reroute with the local provider.
- Stop OSM Scout Server during a route calculation, verify failure
  feedback, and restart it. Verify planning succeeds on a fresh attempt
  and active guidance retains its previous route until a usable
  replacement is available.
- Re-enable connectivity and verify other configured providers still work.
- Do not assume a successful connection means all regional tiles or
  routing graphs are present.

## 1.3.0-12 — route comparison and offline rerouting

Combined the planned -11 and -12 milestones. The car planner exposes
routing preferences in its pulley menu for Valhalla only. Preferences are
saved locally and sent as Valhalla auto costing options; road, toll and
ferry avoidance is preferential, not a guarantee. Unpaved road avoidance
also depends on map classification and endpoint accessibility. The chosen
route retains its settings for offline reroutes and charging detour
comparisons, including pending intermediate stops. No online fallback.
The map preview shows available alternatives and lets the user change
the selected route before starting guidance; via-point routing still
requests a single route.

Valhalla driving projects within a window based on actual route progress,
including on very long segments, and ranks nearby candidates with bounded
course/continuity penalties without widening the snap corridor. Rejected
fixes still cannot advance navigation. A local replacement must retain
pending stops and end within 150 m of the requested destination; journey
editing also keeps its established tighter limit.

SDK/device verification required: change each preference and compare
alternatives; confirm the selected route starts correctly; turn off Wi-Fi
and mobile data (keep GPS and downloaded Scout data active); safely test
a missed turn, parallel roads, roundabouts, long segments, a lost/recovered
GPS fix and a local server interruption. Verify reroute retains pending
stops and preferences; verify charging detour, other providers, existing
offline speed limits, and lane guidance.

## 1.3.0-14 — route-side POIs and offline map appearance

Combined -13 and -14. The Valhalla car planner exposes **Places along
route** once a route is available. Scout Server's documented POST
/v1/guide takes a selected route section as latitude/longitude arrays.
Requests remain loopback-only with a 30-second timeout and bounded
request/response size. Each section covers up to 48 km, searching within
1.5 km of the route and requesting up to 60 places. Previous/next
sections allow longer journeys to be searched; a result-limit warning
is shown if a section may be incomplete. Results are locally checked
against the section and ordered by approximate progress. Distances
from the route are geometric rather than actual driving detour
distances. Opening a place uses the existing PlaceCard and via-point
workflow, so existing stop-order controls remain available. No
live EV status is implied by OSM charging POIs. The normal search and
active navigation controllers are not altered.

In Settings > Maps and appearance, downloaded maps now have automatic,
day and night colour modes independent of the app theme, wider road
lines/larger road labels, and opt-in 3D buildings in the pitched view.
Defaults preserve the existing appearance. Road emphasis retains the
Scout style's class colours and existing zoom functions. Extrusion
uses the OpenMapTiles render_height attribute when available, leaving
footprints flat otherwise. The original POI visibility and label
density filters remain in effect. Online map providers are unchanged.

Tests cover section geometry, route-guide request contract, geometric
filtering, and road/building style transformation. SDK and device
verification are pending. Verify route POIs with network disabled and
downloaded search data active, category selection, moving between
sections, details, adding a via point, cancel/back, and server failure.
Test day/night and road visibility in both themes, POI filters, pitched
view with 3D buildings enabled/disabled, route overlay and lane guidance.
Building height data and rendering depend on the downloaded tiles and
the device's MapLibre implementation.

References: OSM Scout Server README.api.md (route guide); OpenMapTiles
schema (building layer).

## 1.3.0-15 — offline navigation performance and release readiness

Following maintainer verification of -12 and -14, this build keeps the
existing navigation and map interface. Finding the inclusive GPS matching
window now uses two binary searches on cumulative route distances instead
of two full-route scans on every fix. The remaining-route start index is
also found by binary search. The projection, progress, heading, lane and
reroute policies have not changed. Repeated distance values (zero-length
segments), exact window boundaries and route ends retain their previous
behaviour. Window lookup is O(log N); projecting the selected segments
and constructing remaining-route coordinates still have their own costs.

Obsolete local map-style downloads are aborted when superseded or when
leaving the local provider. Responses are read incrementally with a
2 MiB cap and the existing eight-second timeout. Only the current style
request can update the map. There is no online fallback in local mode.

A standalone C++14 run compared 6,000 long/short route windows and progress
indices with the old scans, plus edge cases. The SDK QtTest suite includes
equivalence tests for coincident vertices and 100,000-point routes.
The application RPM and full device regression tests remain to be run on
Sailfish OS; no real-device timings or battery improvements are claimed.

### Device acceptance checklist before public release

Run using downloaded Scout map, search and Valhalla routing data for the
whole area. First test while parked or as a passenger. Disable Wi-Fi and
mobile data while retaining location services; confirm the location fix
and local server status independently. Never interact with the phone while
driving. Re-enable connectivity after the offline test.

- [ ] Offline map loads, pans and zooms, including after a cold app restart.
- [ ] Day/night, road emphasis, POI filters and optional 3D buildings
  survive rapid changes and restart; the route remains visible.
- [ ] Local search finds addresses and POIs; place details and route-side
  POIs work, including changing sections and adding a via point.
- [ ] Valhalla alternatives and routing preferences work without Internet;
  selected alternative, stops and preferences survive rerouting.
- [ ] Voice instructions, turn preview, lane guidance where mapped, and
  existing offline speed limits work on a real journey.
- [ ] Missed turn reroutes locally, including after a stop; no online
  fallback or retry storm. Arrival and stop completion are correct.
- [ ] GPS loss, poor accuracy, parallel roads, junctions and recovery
  do not jump progress or advance an incorrect maneuver.
- [ ] Scout Server unavailable during planning/guidance: clear failure,
  retained navigation where possible, successful recovery after restart.
- [ ] Long route: compare map responsiveness, GPS updates and memory
  growth during planning, active guidance and background/foreground.
  Check logs for repeated errors and unexpected requests; record device,
  route length, duration and any observed lag rather than assuming gains.
- [ ] Existing HERE navigation, Transitous, personal Darwin integration,
  saved journeys and EV search remain functional with connectivity restored.
- [ ] RPM version, installation, launch and all package regression tests
  pass on the baseline SDK/device; verify other intended architectures
  and Harbour restrictions separately before public release.

## 1.3.0-16 — named and category POI search around a town

The normal offline search field accepts explicit English "in" queries:
`Karstadt restaurants in Hamburg`, `restaurants in Hamburg` or
`Karstadt in Hamburg, Germany`. They use Scout Server's documented
`/v1/guide` name/type and reference-place search, with a 20 km radius
and the existing 8-suggestion/20-submitted-result limits. The device
position does not bias the reference-place lookup. The server uses its
first geocoded reference, so add the country/region when names are
ambiguous. Distances in result cards retain the device-relative convention.

Common English category words (restaurants, cafes, parking, pharmacies,
supermarkets etc.) can be used alone or after a business name. Other names
are passed through to the POI name search. Ordinary address and free-text
queries without this explicit "in" syntax continue through the geocoder;
use comma-separated addresses or place names for ordinary geocoding.
Results depend on the downloaded region's Geocoder-NLP index and OSM
name/category coverage; the search is not a complete business directory.
There is no fallback to an external provider. Nearby POIs, route-side
POIs and HERE search are unchanged. Tests cover encoded URLs, named and
category-only queries, the remote origin, missing/empty replies and
ordinary text. SDK/device verification pending.

## 1.3.0-17 — search results on the map

When search has results, **Show results on map** opens the shared map
and frames the locations. It works for offline name/category/address
search, nearby POIs and online search, using the selected map provider.
Numbered, tappable markers have independent location tracking and do not
replace existing route pins. Coincident results share a marker; tapping
again cycles through the places, with an explicit count in the bottom
card. Select a marker to see its title and address, then open place
details or choose it for the planner. Return to results reopens the same
search without requiring another submission. The preview pauses follow-me
and suppresses unrelated map actions and POI selection; it is not offered
during active navigation/free drive. The camera and following state are
restored when closing the preview.

Host-side checks: `node tests/search-map/test-groups.js` passes grouping,
coincident markers, invalid coordinates, empty/single and 20-point cases.
SDK QML loading and real MapLibre tracking remain to be verified on the
device. Test a remote city with downloaded maps, one/multiple/overlapping
locations, pan/pinch, return to results, place details, planner selection,
repeated opening/closing, and confirm no stray markers remain.

## Remaining 1.3.0 development roadmap

| Build | Scope |
| --- | --- |
| 1.3.0-12 | Combined alternatives, preferences, offline rerouting and GPS matching — maintainer reports working |
| 1.3.0-14 | Combined route-side POIs and offline map styling, road visibility and optional 3D buildings — maintainer reports working |
| 1.3.0-15 | Offline performance improvements; complete device and road acceptance checklist |
| 1.3.0-16 | Named and category POI search around a chosen town |
| 1.3.0-17 | Search results map preview |
| 1.3.0 | Public release after maintainer approval |

Retain existing offline speed limits. Leave the personal Darwin
integration unchanged and BODS deferred.
