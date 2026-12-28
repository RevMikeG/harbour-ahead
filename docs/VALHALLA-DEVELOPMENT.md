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
