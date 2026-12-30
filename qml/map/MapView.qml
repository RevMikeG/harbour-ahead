import QtQuick 2.6
import QtPositioning 5.4
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

// Public map surface used by the screens. Loads the real MapboxMap wrapper
// through a Loader so a missing mapboxgl-qml plugin degrades to a placeholder
// instead of crashing the app (see MapboxMapImpl.qml).
Item {
    id: root
    anchors.fill: parent

    property real myLat: 0
    property real myLng: 0
    property bool hasFix: false
    // Accuracy (m) of the latest fix, or -1; Navigator only gets fixes
    // better than maxFixAccuracy.
    property real fixAccuracy: -1
    property double lastUsableFixMs: 0
    signal usableFixReceived()
    property bool gpsStale: false

    Timer {
        interval: 1000
        repeat: true
        running: !root.arrivalPaused && !root.simulating && (root.navigating || root.followMe)
        onTriggered: {
            if (root.lastUsableFixMs <= 0 || new Date().getTime() - root.lastUsableFixMs <= 10000 || root.gpsStale) return
            root.gpsStale = true
            root._haveTarget = false
            root._lastFixMs = 0
            root._haveHeadRef = false
            root.mySpeed = -1
            if (root.navigating) Navigator.positionLost()
        }
    }

    function hasFreshFix() {
        return hasFix && fixAccuracy >= 0 && fixAccuracy <= maxFixAccuracy
                && lastUsableFixMs > 0 && new Date().getTime() - lastUsableFixMs <= 30000
    }
    readonly property real maxFixAccuracy: 100

    // While navigating, real GPS fixes drive Navigator (unless a simulated
    // run is feeding it instead — see NavigationScreen.qml) and the map
    // follows the position instead of sitting still.
    property bool navigating: false
    property bool simulating: false
    // The arrival card remains visible until Done, but guidance has ended.
    // Release GPS and stop driving-camera work before the display can sleep.
    readonly property bool arrivalPaused: navigating && Navigator.state === "arrived"
    onArrivalPausedChanged: {
        if (arrivalPaused) {
            gestureResume.stop()
            resetDrivingZoom()
            _haveTarget = false
            lastUsableFixMs = 0
        }
    }

    // Free drive: without a destination the map follows the position, and
    // once the car moves at driving speed it tilts into the same heading-up
    // view navigation uses (without a route).
    property bool followMe: false
    property bool freeDriving: false
    onFreeDrivingChanged: if (!freeDriving) TrafficIncidents.stopFreeDrive()
    onGpsStaleChanged: if (gpsStale && freeDriving) TrafficIncidents.stopFreeDrive()
    // False while another screen is open: follow-me never starts over those.
    property bool freeDriveAllowed: true
    // Latest speed (m/s) and last known heading (degrees), -1 when unknown.
    property real mySpeed: -1
    property real myHeading: -1
    property bool _autoFollowDone: false
    property double _lastLocationSavedMs: 0
    property var _startupLocation: AppSettings.lastLocation()
    property int _fastFixes: 0
    property real _slowSinceMs: 0
    property real _lastFixMs: 0
    property real _lastFixLat: 0
    property real _lastFixLng: 0
    property real _headRefLat: 0
    property real _headRefLng: 0
    property bool _haveHeadRef: false

    // Smooth movement: GPS reports about once a second, so the marker and
    // camera are moved many times a second towards where the car should be
    // by now (see _renderTick).
    property bool _haveTarget: false
    property real _tgtLat: 0
    property real _tgtLng: 0
    property real _tgtHeading: 0
    property real _tgtSpeed: 0
    property real _tgtMs: 0
    property real _showLat: 0
    property real _showLng: 0
    property real _showHeading: 0
    property real _lastTickMs: 0

    signal serviceStopClicked(var stop)
    signal transitStopClicked(var stop)
    property bool transitLayerEnabled: false
    property bool transitMapAllowed: false
    property var lastTransitCenter: null
    property double lastTransitRequest: 0
    function refreshTransitStops() {
        if (!transitLayerEnabled || !transitMapAllowed || AppTools.fixtures ||
                AppTools.devScreen !== "" || !mapLoader.item || mapLoader.item.zoomLevel < 13) {
            if (lastTransitCenter || TransitBoard.stopsBusy || TransitBoard.stops.length)
                TransitBoard.clearStops()
            lastTransitCenter = null
            if (mapLoader.item) mapLoader.item.clearTransitStops()
            return
        }
        var c = selectionCenter()
        if (!c || !c.isValid || TransitBoard.stopsBusy) return
        var now = Date.now()
        if (now-lastTransitRequest < 10000) return
        if (lastTransitCenter && c.distanceTo(lastTransitCenter)<900 && now-lastTransitRequest<120000) return
        var latSpan=0.025, lonSpan=Math.min(0.08,latSpan/Math.max(0.32,Math.cos(c.latitude*Math.PI/180)))
        lastTransitCenter=c
        lastTransitRequest=now
        TransitBoard.loadStops(c.latitude-latSpan,c.longitude-lonSpan,c.latitude+latSpan,c.longitude+lonSpan)
    }
    onTransitLayerEnabledChanged: refreshTransitStops()
    onTransitMapAllowedChanged: refreshTransitStops()
    Timer {
        interval: 5000; repeat: true
        running: root.transitLayerEnabled && root.transitMapAllowed
        onTriggered: root.refreshTransitStops()
    }
    Connections {
        target: TransitBoard
        onStopsChanged: if (mapLoader.item) {
            if (root.transitLayerEnabled && root.transitMapAllowed && mapLoader.item.zoomLevel >= 13)
                mapLoader.item.setTransitStops(TransitBoard.stops)
            else mapLoader.item.clearTransitStops()
        }
    }
    signal chargingStationClicked(var station)
    signal searchResultClicked(int index)
    property bool chargingMapAllowed: false
    property var lastChargingCenter: null
    property double lastChargingRequest: 0
    function refreshChargingMap(force) {
        if (!AppSettings.chargingLayer || !chargingMapAllowed || !AppSettings.chargingApiKey.length
                || AppTools.fixtures || AppTools.devScreen !== "" || !mapLoader.item
                || mapLoader.item.zoomLevel < 11) {
            if (lastChargingCenter || ChargingMap.busy || ChargingMap.stations.length) ChargingMap.clear()
            lastChargingCenter=null
            if (mapLoader.item) mapLoader.item.clearChargingStations()
            return
        }
        var c=selectionCenter()
        if (!c || !c.isValid) return
        var t=new Date().getTime()
        if (!force && (ChargingMap.busy || t-lastChargingRequest<30000)) return
        if (!force && lastChargingCenter && c.distanceTo(lastChargingCenter)<4000 && t-lastChargingRequest<300000) return
        lastChargingCenter=c
        lastChargingRequest=t
        ChargingMap.search(AppSettings.chargingApiKey,c.latitude,c.longitude,15,
            AppSettings.chargingConnector>0 ? [AppSettings.chargingConnector] : [],
            AppSettings.chargingMinPower,0)
    }
    onChargingMapAllowedChanged: refreshChargingMap(false)
    Timer {
        interval: 5000; repeat: true
        running: AppSettings.chargingLayer && root.chargingMapAllowed
        onTriggered: root.refreshChargingMap(false)
    }
    Connections {
        target: AppSettings
        onChargingChanged: root.refreshChargingMap(true)
    }
    Connections {
        target: ChargingMap
        onChanged: if (mapLoader.item) {
            if (AppSettings.chargingLayer && root.chargingMapAllowed)
                mapLoader.item.setChargingStations(ChargingMap.stations)
            else mapLoader.item.clearChargingStations()
        }
    }
    signal mapClicked(var coordinate)
    signal mapPoiTapped(var coordinate, real zoom, real metresPerPixel)
    readonly property real mapZoomLevel: mapLoader.item ? mapLoader.item.zoomLevel : 0
    signal mapLongPressed(var coordinate)
    signal followInterrupted()

    function debugSetStyle(json) {
        if (mapLoader.item) mapLoader.item.setStyleJson(json)
    }

    // True while the pitched driving view is on: the map then uses the
    // 3D-buildings vector style (see AppTools.request3dStyle) instead of the
    // flat HERE/OpenFreeMap style.
    property bool view3d: false

    readonly property bool localMap: AppSettings.mapProvider === "local"
    readonly property bool vectorMap: !localMap && (AppSettings.mapProvider === "openfreemap"
        || !AppSettings.hasHereKey || (AppSettings.mapProvider === "auto" && root.view3d))
    onLocalMapChanged: root.applyStyle()
    readonly property bool localNight: AppSettings.localMapColours === "night"
        || (AppSettings.localMapColours === "auto" && M.dark)
    onLocalNightChanged: if (root.localMap) root.applyStyle()
    readonly property bool localExtrusions: root.view3d && AppSettings.localBuildings3d
    onLocalExtrusionsChanged: if (root.localMap) root.applyStyle()
    property string localStyleKey: ""
    property string localMapState: ""

    function retryLocalMap() {
        if (!root.localMap || !mapLoader.item || root.localMapState === "loading") return
        root.localStyleKey = ""
        root.applyStyle()
    }

    // Raster traffic tiles become excessively wide in the pitched view.
    // Route-specific congestion segments are independent of this setting.
    readonly property bool showTrafficOverlay: !root.localMap && AppSettings.traffic && !root.view3d
        && !root.navigating && root.visible && Qt.application.active
    onShowTrafficOverlayChanged: root.applyStyle()

    function applyStyle() {
        if (!mapLoader.item) return
        nhOverlayRefresh.restart()

        if (root.localMap) {
            var key = (root.localNight ? "night" : "day") + ":" + AppSettings.mapLabels
                + ":" + AppSettings.localRoadEmphasis + ":" + root.localExtrusions
            var disabled = AppSettings.disabledMapPoiGroups
            for (var i = 0; i < disabled.length; ++i) key += ":" + disabled[i]
            if (root.localStyleKey === key) return
            // Never leave an online basemap active while switching to local.
            if (root.localMapState !== "ready")
                mapLoader.item.setStyleJson(AppTools.blankLocalMapStyle(root.localNight))
            root.localStyleKey = key
            root.localMapState = "loading"
            AppTools.requestLocalMapStyle(root.localNight, root.localExtrusions)
            return
        }
        if (root.localMapState !== "") {
            AppTools.cancelLocalMapStyle()
            root.localStyleKey = ""
            root.localMapState = ""
        }

        if (root.vectorMap) {
            AppTools.request3dStyle(root.showTrafficOverlay, M.dark, root.view3d)
            return
        }
        applyFlatStyle()
    }

    function applyFlatStyle() {
        if (!mapLoader.item) return
        if (AppSettings.hasHereKey) {
            var json = AppTools.hereStyleJson("explore", root.showTrafficOverlay, M.dark)
            if (json.length > 0) {
                mapLoader.item.setStyleJson(json)
                return
            }
        }
        mapLoader.item.setStyleUrl("https://tiles.openfreemap.org/styles/liberty")
    }

    function setMargins(left, top, right, bottom) {
        if (mapLoader.item) mapLoader.item.panelMargins(left, top, right, bottom)
    }

    function selectionCenter() { return mapLoader.item ? mapLoader.item.selectionCenter() : null }
    function fitCoordinates(coords, preserve) {
        if (mapLoader.item) mapLoader.item.fitCoordinates(coords, preserve)
    }

    function fitInRect(coords, x, y, w, h) {
        if (mapLoader.item) mapLoader.item.fitInRect(coords, x, y, w, h)
    }

    function centerOnMe() {
        if (mapLoader.item && root.hasFix) {
            mapLoader.item.setCenter(root.myLat, root.myLng)
            mapLoader.item.setZoom(15)
        }
    }

    // Locate-me: centre on the position and keep following it.
    function locateMe() {
        root.centerOnMe()
        root.setFollowMe(true, false)
    }

    // keep3d: a navigation that starts right after wants the 3D style as well,
    // so leaving the driving view must not flatten the map in between.
    function setFollowMe(on, keep3d) {
        if (on === root.followMe) return
        root.followMe = on
        if (root.navigating) return
        root._haveTarget = false
        if (on) {
            root._fastFixes = 0
            root._slowSinceMs = 0
            if (mapLoader.item) {
                mapLoader.item.setFollow(true, 0)
                mapLoader.item.setArrow(false)
            }
        } else {
            root._leaveFreeDrive(keep3d === true)
            if (mapLoader.item) mapLoader.item.setFollow(false, 0)
        }
    }

    function enterFreeDriveAfterArrival() {
        root._enterFreeDrive()
    }

    function _enterFreeDrive() {
        if (root.freeDriving || root.navigating) return
        root.freeDriving = true
        root.resetDrivingZoom()
        var tilt = AppSettings.view3d ? 60 : 0
        root.view3d = tilt > 0
        if (root.view3d) root.applyStyle()
        if (mapLoader.item) mapLoader.item.setFollow(true, tilt, true)
    }

    function _leaveFreeDrive(keep3d) {
        if (!root.freeDriving) return
        root.freeDriving = false
        root.resetDrivingZoom()
        root._fastFixes = 0
        root._slowSinceMs = 0
        if (root.navigating) return
        if (root.view3d && keep3d !== true) {
            root.view3d = false
            root.applyStyle()
        }
        if (mapLoader.item) {
            mapLoader.item.setFollow(root.followMe, 0)
            mapLoader.item.setArrow(false)
        }
    }

    // New position to glide to. speed < 0: worked out from the previous one.
    function setFollowTarget(lat, lng, heading, speed) {
        if (root.arrivalPaused) return
        var now = new Date().getTime()
        var here = QtPositioning.coordinate(lat, lng)
        var moved = root._haveTarget ? QtPositioning.coordinate(root._tgtLat, root._tgtLng).distanceTo(here) : 0
        if (speed < 0) {
            var dt = (now - root._tgtMs) / 1000
            speed = root._haveTarget && dt > 0.05 ? moved / dt : 0
        }
        // A real jump (reroute, simulation start) is not something to glide over.
        var jump = !root._haveTarget || moved > 100
        root._tgtLat = lat
        root._tgtLng = lng
        root._tgtHeading = heading
        root._tgtSpeed = speed >= 1 ? speed : 0
        root._tgtMs = now
        if (jump) {
            root._showLat = lat
            root._showLng = lng
            root._showHeading = heading
            root._lastTickMs = now
            root.updateFollowPosition(lat, lng, heading)
        }
        root._haveTarget = true
    }

    function _renderTick() {
        var now = new Date().getTime()
        var dt = Math.min(0.2, (now - root._lastTickMs) / 1000)
        root._lastTickMs = now
        // Where the car should be by now, for at most 1.5s if fixes stop coming.
        var dist = root._tgtSpeed * Math.min(1.5, (now - root._tgtMs) / 1000)
        var rad = root._tgtHeading * Math.PI / 180
        var cosLat = Math.max(0.2, Math.cos(root._tgtLat * Math.PI / 180))
        var lat = root._tgtLat + Math.cos(rad) * dist / 111320
        var lng = root._tgtLng + Math.sin(rad) * dist / (111320 * cosLat)
        var a = 1 - Math.exp(-dt / 0.12)
        var dLat = (lat - root._showLat) * a
        var dLng = (lng - root._showLng) * a
        var turn = ((root._tgtHeading - root._showHeading + 540) % 360) - 180
        var dHead = turn * (1 - Math.exp(-dt / 0.3))
        // Standing still: nothing to redraw.
        if (Math.abs(dLat) < 2e-8 && Math.abs(dLng) < 2e-8 && Math.abs(dHead) < 0.02)
            return
        root._showLat += dLat
        root._showLng += dLng
        root._showHeading = (root._showHeading + dHead + 360) % 360
        root.updateFollowPosition(root._showLat, root._showLng, root._showHeading)
    }

    Timer {
        id: renderTimer
        interval: 33
        repeat: true
        running: !root.arrivalPaused && (root.navigating || root.followMe) && root._haveTarget && !root.gpsStale
        onRunningChanged: if (running) root._lastTickMs = new Date().getTime()
        onTriggered: root._renderTick()
    }

    // One usable GPS fix (or a simulated one). speed/heading are -1 when the
    // receiver didn't report them.
    function _handleFix(lat, lng, accuracy, speed, heading, nowMs) {
        if (root.arrivalPaused) return
        root.gpsStale = false
        var here = QtPositioning.coordinate(lat, lng)
        var navSpeed = speed >= 0 ? speed : 0
        var navHeading = heading
        if (speed < 0 && root._lastFixMs > 0) {
            var dt = (nowMs - root._lastFixMs) / 1000
            if (dt > 0.05)
                speed = QtPositioning.coordinate(root._lastFixLat, root._lastFixLng).distanceTo(here) / dt
        }
        root._lastFixMs = nowMs
        root._lastFixLat = lat
        root._lastFixLng = lng
        root.mySpeed = speed >= 0 ? speed : 0
        // Receivers report no heading when standing still; keep the last good one.
        if (heading < 0 || root.mySpeed < 1) {
            heading = -1
            if (!root._haveHeadRef) {
                root._headRefLat = lat
                root._headRefLng = lng
                root._haveHeadRef = true
            } else if (QtPositioning.coordinate(root._headRefLat, root._headRefLng).distanceTo(here) >= 8) {
                heading = QtPositioning.coordinate(root._headRefLat, root._headRefLng).azimuthTo(here)
                root._headRefLat = lat
                root._headRefLng = lng
            }
        } else {
            root._headRefLat = lat
            root._headRefLng = lng
            root._haveHeadRef = true
        }
        if (heading >= 0) root.myHeading = heading

        if (root.navigating) {
            if (!root.simulating) {
                Navigator.updatePosition(lat, lng, accuracy, navSpeed, navHeading)
                if (Navigator.state === "arrived") return
                // On the route the car is drawn on the road, not where GPS
                // wandered to; off it, where it really is.
                if (Navigator.snapped)
                    root.setFollowTarget(Navigator.snappedLat, Navigator.snappedLng,
                                         Navigator.snappedHeading, root.mySpeed)
                else
                    root.setFollowTarget(lat, lng, root.myHeading >= 0 ? root.myHeading : 0, root.mySpeed)
            }
        } else if (root.followMe) {
            if (root.mySpeed >= 4.2) {
                root._fastFixes++
                root._slowSinceMs = 0
            } else {
                root._fastFixes = 0
                if (root._slowSinceMs === 0) root._slowSinceMs = nowMs
            }
            if (!root.freeDriving && root._fastFixes >= 3) {
                root._enterFreeDrive()
            } else if (root.freeDriving && root._slowSinceMs > 0 && nowMs - root._slowSinceMs > 120000) {
                // Parked, not just waiting at a red light.
                root._leaveFreeDrive(false)
                if (mapLoader.item) mapLoader.item.setZoom(16)
            }
            root.setFollowTarget(lat, lng, root.myHeading >= 0 ? root.myHeading : 0, root.mySpeed)
        }
        if (root.freeDriving && !root.navigating && !root.simulating && root.freeDriveAllowed)
            TrafficIncidents.updateFreeDrive(lat, lng, heading, accuracy, root.mySpeed)
        root.sampleDrivingZoom(speed, nowMs)
        RoadAlerts.updatePosition(lat, lng, root.mySpeed, heading, nowMs)
    }

    // Dev screens: pretend the GPS reported this fix.
    function simulateFix(lat, lng, speed, heading) {
        root.myLat = lat
        root.myLng = lng
        root.hasFix = true
        if (mapLoader.item && !renderTimer.running) mapLoader.item.setMyLocation(lat, lng, true)
        root._handleFix(lat, lng, 5, speed, heading, new Date().getTime())
    }

    onFollowInterrupted: {
        if (!root.arrivalPaused && root.navigating && Navigator.mode === "car") {
            root._navFollowing = false
            gestureResume.restart()
        }
        // The user took the map: stop following. Flattening swaps the style on
        // Android, which must not happen under their finger, hence the delay.
        if (root.followMe && !root.navigating) {
            root.followMe = false
            flattenTimer.restart()
        }
    }

    Timer {
        id: flattenTimer
        interval: 700
        onTriggered: {
            if (root.followMe || root.navigating) return
            root._leaveFreeDrive(false)
            if (mapLoader.item) mapLoader.item.setFollow(false, 0)
        }
    }


    readonly property bool showNhOverlays:
        AppSettings.privateTrafficEnabled &&
        AppSettings.trafficIncidents &&
        !root.simulating &&
        !root.gpsStale &&
        !root.arrivalPaused &&
        root.visible &&
        (root.freeDriving ||
         (root.navigating && Navigator.mode === "car"))

    onShowNhOverlaysChanged: root.refreshNhOverlays()

    function refreshNhOverlays() {
        if (!mapLoader.item)
            return

        if (!root.showNhOverlays) {
            mapLoader.item.clearNhOverlays()
            return
        }

        mapLoader.item.setNhOverlays(
            TrafficIncidents.nhVmsItems,
            TrafficIncidents.nhSpeedItems,
            TrafficIncidents.nhClosureItems)
    }

    Timer {
        id: nhOverlayRefresh
        interval: 500
        repeat: false
        onTriggered: root.refreshNhOverlays()
    }

    Connections {
        target: TrafficIncidents
        onNhVmsChanged: nhOverlayRefresh.restart()
        onNhRestrictionsChanged: nhOverlayRefresh.restart()
    }

    // Street Manager has its own lifecycle so NH refreshes cannot erase it.
    readonly property bool showStreetWorks: root.showNhOverlays
    onShowStreetWorksChanged: root.refreshStreetWorks()
    function refreshStreetWorks() {
        if (!mapLoader.item) return
        if (!root.showStreetWorks) {
            mapLoader.item.clearStreetWorks()
            return
        }
        mapLoader.item.setStreetWorks(TrafficIncidents.streetWorks)
    }
    Timer {
        id: streetWorksRefresh
        interval: 500
        repeat: false
        onTriggered: root.refreshStreetWorks()
    }
    Connections {
        target: TrafficIncidents
        onStreetWorksChanged: streetWorksRefresh.restart()
    }

    function showServiceRoute(segments, stops, selectedId) {
        if (!mapLoader.item) return false
        var coords=mapLoader.item.showServiceRoute(segments)
        if (coords.length<2) return false
        mapLoader.item.setServiceStops(stops || [],selectedId || "")
        root.setFollowMe(false,false)
        mapLoader.item.fitInRect(coords, 0, 80*M.dp, root.width, Math.max(20,root.height-160*M.dp))
        return true
    }
    function clearServiceRoute() {
        if (mapLoader.item) mapLoader.item.clearServiceRoute()
    }
    function clearRoutes() {
        if (mapLoader.item) mapLoader.item.clearRoutes()
    }

    // itineraries: array of {mode, coordinates}; selectedIndex highlighted, rest grey.
    function showRoutes(itineraries, selectedIndex) {
        clearRoutes()
        if (!mapLoader.item || !itineraries) return
        for (var i = itineraries.length - 1; i >= 0; i--) {
            if (i === selectedIndex) continue
            mapLoader.item.addRoute("route" + i, itineraries[i].coordinates, "" + M.routeAlt, false, false)
        }
        if (selectedIndex >= 0 && selectedIndex < itineraries.length) {
            var it = itineraries[selectedIndex]
            // Draw public transport legs independently: no artificial straight
            // connector across a missing geometry or an interchange.
            if (it.mode === "transit" && it.legs && it.legs.length) {
                var colors = Fmt.transitLegColors(it.legs)
                for (var j = 0; j < it.legs.length; ++j) {
                    var leg = it.legs[j]
                    var walking = leg.type === "pedestrian"
                    var color = colors[j]
                    if (leg.coordinates && leg.coordinates.length >= 2)
                        mapLoader.item.addRoute("routeSelLeg" + j, leg.coordinates, color, true, walking, [])
                }
                if (mapLoader.item.setJourneyStops) mapLoader.item.setJourneyStops(it.legs,colors)
                return
            }
            var dashed = it.mode === "pedestrian"
            var segs = []
            var tr = it.traffic || []
            for (var k = 0; k < tr.length; k++) {
                if (tr[k].end > tr[k].start)
                    segs.push({"coordinates": it.coordinates.slice(tr[k].start, tr[k].end + 1),
                               "color": tr[k].level >= 2 ? "#e5251b" : "#ff9500"})
            }
            mapLoader.item.addRoute("routeSel", it.coordinates, "" + M.routeLine, true, dashed, segs)
        }
    }

    // --- Navigation follow mode ---------------------------------------
    // tilt > 0 keeps the map rotated to the heading and pitched (car);
    // tilt 0 keeps it flat and north-up (walk/bike).
    function startFollowMode(tilt, simulate) {
        root.navigating = true
        root._navFollowing = true
        root.resetDrivingZoom()
        gestureResume.stop()
        root._haveTarget = false
        root.view3d = tilt > 0
        if (root.view3d) root.applyStyle()
        // While simulating, the real PositionSource's fixes (if any) must
        // not also feed Navigator alongside the simulated ones.
        root.simulating = simulate === true
        if (mapLoader.item) mapLoader.item.setFollow(true, tilt, Navigator.mode === "car")
        // setMargins() is deliberately NOT called here any more: on a real
        // device it was pulling the camera away to a completely different,
        // far-off view the instant navigation started — before any GPS fix
        // could even be involved, so framing math against the plugin's own
        // fit-bounds state is the likely cause. Needs verifying against the
        // actual plugin behaviour (not just its exposed API) before trying
        // again; until then the banner/bottom bar simply overlap the map.
    }

    // Five fixed bands, with 3 mph hysteresis on either side of each
    // boundary. Require ten seconds for acceleration and two for deceleration.
    property int zoomBand: -1
    property int _candidateBand: -1
    property double _candidateSince: 0
    property double _lastZoomSample: 0
    property bool _navFollowing: false
    property bool _manualZoom: false
    readonly property var _zoomBoundaries: [35, 45, 55, 65]
    readonly property var _lookaheadMiles: [0.5, 2/3, 50/36, 60*140/3600, 3.5]
    readonly property bool drivingZoomActive: !arrivalPaused && ((navigating && Navigator.mode === "car" && _navFollowing) || (freeDriving && followMe))

    function resetDrivingZoom() {
        zoomBand = -1
        _candidateBand = -1
        _lastZoomSample = 0
        _manualZoom = false
        zoomResume.stop()
    }

    function sampleDrivingZoom(speed, nowMs) {
        if (!drivingZoomActive || speed < 0 || !isFinite(speed))
            return
        var mph = speed * 2.236936292
        var candidate = zoomBand
        if (candidate < 0) {
            candidate = 0
            while (candidate < 4 && mph >= _zoomBoundaries[candidate])
                candidate++
            zoomBand = candidate
            _candidateBand = -1
            applyDrivingZoom()
        } else {
            while (candidate < 4 && mph >= _zoomBoundaries[candidate] + 3)
                candidate++
            while (candidate > 0 && mph < _zoomBoundaries[candidate - 1] - 3)
                candidate--
            if (candidate === zoomBand) {
                _candidateBand = -1
            } else if (candidate !== _candidateBand || nowMs - _lastZoomSample > 15000) {
                // Sailfish may deliver fixes less frequently than requested.
                // A five-second gap must not continually restart settling.
                _candidateBand = candidate
                _candidateSince = nowMs
            } else if (nowMs - _candidateSince >= (candidate < zoomBand ? 2000 : 10000)) {
                zoomBand = candidate
                _candidateBand = -1
                applyDrivingZoom()
            }
        }
        _lastZoomSample = nowMs
        // Reapply the current target if a style/viewport change invalidated it.
        applyDrivingZoom()
    }

    function applyDrivingZoom() {
        if (!drivingZoomActive || _manualZoom || zoomBand < 0 || !mapLoader.item)
            return
        mapLoader.item.setDrivingDistance(_lookaheadMiles[zoomBand] * 1609.344,
                                          root.myLat)
    }

    function setPovZoom(z) {
        if (mapLoader.item) {
            _manualZoom = true
            mapLoader.item.setPovZoom(z)
            zoomResume.restart()
        }
    }

    Timer {
        id: zoomResume
        interval: 30000
        onTriggered: {
            root._manualZoom = false
            root.applyDrivingZoom()
        }
    }

    // Pinching or panning deliberately leaves the follow camera alone for
    // thirty seconds; return to the automatic band afterwards.
    Timer {
        id: gestureResume
        interval: 30000
        onTriggered: {
            if (!root.arrivalPaused && root.navigating && Navigator.mode === "car" && !root._navFollowing) {
                root.setFollowActive(true, root.view3d ? 60 : 0)
                root.followResumed()
            }
        }
    }
    signal followResumed()

    function stopFollowMode() {
        root.navigating = false
        root._navFollowing = false
        gestureResume.stop()
        root.resetDrivingZoom()
        root.simulating = false
        root._haveTarget = false
        if (mapLoader.item) mapLoader.item.setFollow(false, 0)
        if (root.view3d) {
            root.view3d = false
            root.applyStyle()
        }
        clearTraveledOverlay()
    }

    // Toggles just the camera-follow behaviour without touching margins or
    // the traveled overlay — used for the "Overview"/"Follow" button and to
    // resume following after a pan (MapView.followInterrupted) interrupted it.
    function setFollowActive(active, tilt) {
        gestureResume.stop()
        root._navFollowing = active
        if (mapLoader.item) mapLoader.item.setFollow(active, tilt, Navigator.mode === "car")
        if (active) root.applyDrivingZoom()
    }

    function updateFollowPosition(lat, lng, headingDeg) {
        if (mapLoader.item) mapLoader.item.followTo(lat, lng, headingDeg)
    }

    function setTraveledCoordinates(coords) {
        if (mapLoader.item) mapLoader.item.setTraveledOverlay(coords, "" + M.routeAlt)
    }

    function clearTraveledOverlay() {
        if (mapLoader.item) mapLoader.item.clearTraveledOverlay()
    }

    function showSearchResults(groups) {
        return !!mapLoader.item && mapLoader.item.setSearchResults(groups)
    }
    function clearSearchResults() {
        if (mapLoader.item) mapLoader.item.clearSearchResults()
    }
    function restoreBrowseCamera(center, zoom) {
        if (mapLoader.item && center && center.isValid && zoom > 0) {
            mapLoader.item.stopFit()
            mapLoader.item.setCenter(center.latitude, center.longitude)
            mapLoader.item.setZoom(zoom)
        }
    }

    function clearPins() {
        if (mapLoader.item) mapLoader.item.clearPins()
    }

    function showPin(id, place, kind) {
        if (mapLoader.item && place)
            mapLoader.item.addPin(id, place.navLat !== undefined ? place.navLat : place.lat,
                                   place.navLng !== undefined ? place.navLng : place.lng, kind)
    }

    function removePin(id) {
        if (mapLoader.item) mapLoader.item.removePin(id)
    }

    PositionSource {
        id: posSource
        active: !root.arrivalPaused
        // Network/WiFi-based positioning can self-report a perfectly
        // reasonable accuracy while being wrong by kilometres (seen first-
        // hand: right after a reboot, before GPS has a satellite lock, a
        // fix like this snapped the follow camera to a completely wrong
        // place). GPS-only is slower to get a first fix but trustworthy,
        // which matters far more for turn-by-turn than for the blue dot.
        // Retain the existing Sailfish satellite-only positioning policy.
        preferredPositioningMethods: PositionSource.SatellitePositioningMethods
        // 1s fixes while navigating (turns need to be caught promptly);
        // 4s the rest of the time, since the blue dot doesn't need to be
        // millisecond-accurate and this is easier on the battery.
        updateInterval: root.navigating || root.freeDriving ? 1000 : (root.followMe ? 2000 : 4000)
        onPositionChanged: {
            if (root.arrivalPaused) return
            root.hasFix = position.latitudeValid && position.longitudeValid
            if (root.hasFix) {
                root.myLat = position.coordinate.latitude
                root.myLng = position.coordinate.longitude
            }
            // While gliding, the marker is placed by _renderTick (on the road).
            if (mapLoader.item && (!root.hasFix || !renderTimer.running))
                mapLoader.item.setMyLocation(root.myLat, root.myLng, root.hasFix)

            // A fix with no reported accuracy, or a very poor one (common
            // for the first fix or two indoors, where the positioning
            // backend can fall back to a network/cell-based estimate),
            // must not be allowed to snap the follow camera somewhere
            // wrong — better to keep waiting than to jump to a bad guess.
            var accuracy = position.horizontalAccuracyValid ? position.horizontalAccuracy : -1
            root.fixAccuracy = root.hasFix ? accuracy : -1
            var fixIsUsable = root.hasFix && accuracy >= 0 && accuracy <= root.maxFixAccuracy
            if (!fixIsUsable || root.simulating)
                return
            // Persist only real, usable fixes. Never turn a cached coordinate
            // into a live GPS fix or save simulated journeys.
            var nowMs = new Date().getTime()
            if (!AppTools.fixtures && AppTools.devScreen === ""
                    && (root._lastLocationSavedMs === 0 || nowMs - root._lastLocationSavedMs >= 5000)) {
                AppSettings.rememberLocation(root.myLat, root.myLng)
                root._lastLocationSavedMs = nowMs
            }
            // First good fix after launch: show where we are and keep following.
            if (!root._autoFollowDone) {
                root._autoFollowDone = true
                if (root.freeDriveAllowed && !root.navigating && AppTools.devScreen === "") {
                    root.centerOnMe()
                    root.setFollowMe(true, false)
                }
            }
            root.lastUsableFixMs = nowMs
            root.gpsStale = false
            root._handleFix(root.myLat, root.myLng, accuracy,
                            position.speedValid ? position.speed : -1,
                            position.directionValid ? position.direction : -1,
                            nowMs)
            root.usableFixReceived()
        }
    }

    Connections {
        target: AppSettings
        onMapStyleChanged: root.applyStyle()
        onMapProviderChanged: root.applyStyle()
        onMapLabelsChanged: root.applyStyle()
        onLocalMapAppearanceChanged: if (root.localMap) root.applyStyle()
        onDisabledMapPoiGroupsChanged: if (root.localMap) root.applyStyle()
        onHereApiKeyChanged: root.applyStyle()
        onTomtomApiKeyChanged: root.applyStyle()
        onDrivingProviderChanged: root.applyStyle()
    }

    Connections {
        target: M
        onDarkChanged: root.applyStyle()
    }

    Connections {
        target: AppTools
        onTrafficOverlayProviderChanged: root.applyStyle()
        onLocalMapStyleReady: {
            if (!root.localMap || !mapLoader.item) return
            if (json.length > 0) {
                mapLoader.item.setStyleJson(json)
                root.localMapState = "ready"
            } else {
                mapLoader.item.setStyleJson(AppTools.blankLocalMapStyle(root.localNight))
                root.localMapState = "unavailable"
            }
        }
        onStyle3dReady: {
            if (root.localMap || !root.vectorMap || !mapLoader.item)
                return
            if (json.length > 0)
                mapLoader.item.setStyleJson(json)
            else
                mapLoader.item.setStyleUrl("https://tiles.openfreemap.org/styles/liberty")
        }
    }

    // Recover if the local service has not finished starting yet.
    Timer {
        interval: 15000
        repeat: true
        running: root.localMap && root.localMapState === "unavailable"
                 && root.visible && Qt.application.active
        onTriggered: root.retryLocalMap()
    }

    Loader {
        id: mapLoader
        anchors.fill: parent
        source: "MapboxMapImpl.qml"
        asynchronous: false
        onStatusChanged: {
            if (status === Loader.Ready) {
                root.applyStyle()
                nhOverlayRefresh.restart()
                streetWorksRefresh.restart()
                if (root.hasFix && root.fixAccuracy >= 0 && root.fixAccuracy <= root.maxFixAccuracy)
                    root.centerOnMe()
                else if (AppTools.devScreen === "" && root._startupLocation.lat !== undefined) {
                    item.setCenter(root._startupLocation.lat, root._startupLocation.lng)
                    item.setZoom(15)
                }
            }
        }
        Connections {
            target: mapLoader.item
            ignoreUnknownSignals: true
            onServiceStopClicked: root.serviceStopClicked(stop)
            onTransitStopClicked: root.transitStopClicked(stop)
            onChargingStationClicked: root.chargingStationClicked(station)
            onSearchResultClicked: root.searchResultClicked(index)
            onMapClicked: root.mapClicked(coordinate)
            onMapPoiTapped: root.mapPoiTapped(coordinate, zoom, metresPerPixel)
            onMapLongPressed: root.mapLongPressed(coordinate)
            onFollowInterrupted: root.followInterrupted()
        }
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 2 * M.dp
        width: attribution.implicitWidth + 8 * M.dp
        height: attribution.implicitHeight + 4 * M.dp
        color: M.surface
        opacity: 0.9
        visible: mapLoader.status === Loader.Ready
        MText {
            id: attribution
            anchors.centerIn: parent
            font.pixelSize: 10 * M.dp
            text: (root.localMap ? "© OpenStreetMap · OSM Scout Server"
                : root.vectorMap ? "© OpenMapTiles · © OpenStreetMap" : "© HERE")
                + (root.localMap && root.localMapState === "loading" ? "\n" + qsTr("Loading local map…") : "")
                + (root.localMap && root.localMapState === "unavailable"
                   ? "\n" + qsTr("Local map unavailable — tap to retry") : "")
                + (root.showTrafficOverlay && AppTools.trafficOverlayProvider === "tomtom" ? " · © TomTom" : "")
                + (root.vectorMap && root.showTrafficOverlay && AppTools.trafficOverlayProvider === "here" ? " · © HERE" : "")
                + (root.showNhOverlays &&
                   (TrafficIncidents.nhVmsItems.length > 0 ||
                    TrafficIncidents.nhSpeedItems.length > 0 ||
                    TrafficIncidents.nhClosureItems.length > 0)
                   ? "\nPowered by National Highways’ Transport Data Feeds" : "")
                + (root.showStreetWorks && TrafficIncidents.streetWorks.length > 0
                   ? "\nDepartment for Transport — Street Manager" : "")

        }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (root.localMap && root.localMapState === "unavailable")
                    root.retryLocalMap()
                else
                    Qt.openUrlExternally("https://www.openstreetmap.org/copyright")
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: mapLoader.status === Loader.Error
        color: M.bg

        Column {
            anchors.centerIn: parent
            width: parent.width * 0.72
            spacing: M.spacingM
            Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "map"; size: 40 * M.dp; color: M.inkMuted }
            MText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                variant: "subtitle"
                color: M.inkMuted
                text: qsTr("Map unavailable — check your connection or reinstall Ahead")
            }
        }
    }
}
