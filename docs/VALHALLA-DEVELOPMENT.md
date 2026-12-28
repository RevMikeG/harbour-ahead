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
