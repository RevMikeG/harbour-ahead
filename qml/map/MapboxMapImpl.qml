import QtQuick 2.6
import "../theme/Fmt.js" as Fmt
import QtPositioning 5.4
import MapboxMap 1.0
import "../theme"
import "../components"

// Thin wrapper around the mapboxgl-qml plugin, isolated in its own file so a
// missing plugin only fails this Loader target rather than the whole app
// (see MapView.qml for the fallback).
Item {
    id: root
    anchors.fill: parent

    property real zoomLevel: 2
    property bool ready: false

    signal serviceStopClicked(var stop)
    signal transitStopClicked(var stop)
    signal chargingStationClicked(var station)
    signal searchResultClicked(int index)
    signal mapClicked(var coordinate)
    signal mapPoiTapped(var coordinate, real zoom, real metresPerPixel)
    signal mapLongPressed(var coordinate)
    signal followInterrupted()

    function setStyleJson(json) { if (json && json.length > 0) map.styleJson = json }
    function setStyleUrl(url) { map.styleUrl = url }
    function selectionCenter() { return map.center }
    function setCenter(lat, lng) { map.center = QtPositioning.coordinate(lat, lng) }
    function setZoom(z) { map.zoomLevel = z }
    function panelMargins(left, top, right, bottom) { map.setMargins(left, top, right, bottom) }
    function fitCoordinates(coords, preserve) { if (coords && coords.length > 0) map.fitView(coords, preserve === true) }
    function stopFit() { map.stopFitView() }

    // Frames the coordinates inside a rectangle of the window (rx, ry, rw, rh
    // in this item's pixels) — used by the route-preview window, which sits
    // over only part of the screen. Plain web-mercator math instead of
    // setMargins(), which misbehaved on the device.
    function fitInRect(coords, rx, ry, rw, rh) {
        if (!coords || coords.length === 0 || rw < 20 || rh < 20)
            return
        var minLat = 90, maxLat = -90, minLng = 180, maxLng = -180
        for (var i = 0; i < coords.length; i++) {
            var la = coords[i].latitude, lo = coords[i].longitude
            if (la < minLat) minLat = la
            if (la > maxLat) maxLat = la
            if (lo < minLng) minLng = lo
            if (lo > maxLng) maxLng = lo
        }
        function wx(lng) { return (lng + 180) / 360 }
        function wy(lat) { var s = Math.sin(lat * Math.PI / 180); return 0.5 - Math.log((1 + s) / (1 - s)) / (4 * Math.PI) }
        var x0 = wx(minLng), x1 = wx(maxLng), y0 = wy(maxLat), y1 = wy(minLat)
        var dx = Math.max(x1 - x0, 1e-7), dy = Math.max(y1 - y0, 1e-7)
        var pad = 0.12 * Math.min(rw, rh)
        var tile = 512 * root._mapScale
        var z = Math.log(Math.min((rw - 2 * pad) / (dx * tile), (rh - 2 * pad) / (dy * tile))) / Math.LN2
        z = Math.max(3, Math.min(18, z))
        var scale = tile * Math.pow(2, z)
        var cx = (x0 + x1) / 2, cy = (y0 + y1) / 2
        var shiftX = (rx + rw / 2) - map.width / 2
        var shiftY = (ry + rh / 2) - map.height / 2
        var mx = cx - shiftX / scale, my = cy - shiftY / scale
        var lng = mx * 360 - 180
        var lat = (2 * Math.atan(Math.exp(Math.PI * (1 - 2 * my))) - Math.PI / 2) * 180 / Math.PI
        map.stopFitView()
        map.bearing = 0
        map.pitch = 0
        map.zoomLevel = z
        map.center = QtPositioning.coordinate(lat, lng)
    }
    // Item pixels per mapbox "512 tile" pixel; calibrated on the device.
    property real _mapScale: 1.0

    // --- Navigation follow mode ---------------------------------------
    // Car tilts and rotates to heading; walk/bike stay flat and north-up.
    property bool _following: false
    property real _followTilt: 0
    // Zoom is applied on the first position update, not in setFollow(): the
    // route-fit animation started just before navigation would override it.
    property bool _needFollowZoom: false
    // How close the pitched driving view sits; 18.3 is the default street-level look.
    property real _povZoom: 18.3
    property bool _drivingZoom: false
    property real _animatedZoom: 18.3
    on_AnimatedZoomChanged: if (root._following && root._drivingZoom && !root._needFollowZoom) map.zoomLevel = _animatedZoom
    Behavior on _animatedZoom { NumberAnimation { duration: 2000; easing.type: Easing.InOutQuad } }

    function setDrivingDistance(meters, lat) {
        // Approximate visible ground range from Web Mercator scale, using
        // the actual viewport and allowing space for the guidance panels.
        // The flat-map estimate frames too much foreground in the pitched
        // driving view. Initial device calibration: zoom in by 1.75 levels
        // at 60 degrees of pitch, preserving the ratios between speed bands.
        // This is a visual calibration, not an exact ground-range guarantee.
        var pixels = Math.max(100, root.height * 0.65) / Math.max(0.1, root._mapScale)
        var circumference = 40075016.686 * Math.max(0.01, Math.cos(lat * Math.PI / 180))
        var zoom = Math.log(circumference * pixels / (512 * meters)) / Math.LN2
        var pitchCorrection = 1.75 * Math.max(0, Math.min(1, root._followTilt / 60))
        root.setPovZoom(Math.max(2, Math.min(21, zoom + pitchCorrection)))
    }

    function setPovZoom(z) {
        // Do not restart the animation for negligible latitude/scale changes
        // on every GPS fix. The target is distinct from the animated value.
        if (Math.abs(root._povZoom - z) < 0.015) return
        root._povZoom = z
        root._animatedZoom = z
    }

    function setFollow(active, tilt, driving) {
        root._following = active
        root._drivingZoom = active && driving === true
        root._followTilt = tilt
        map.pitch = active ? tilt : 0
        if (!active || tilt <= 0)
            map.bearing = 0
        root._needFollowZoom = active && root._drivingZoom
        meDot.navigating = active
    }

    // Heading arrow (navigation) or plain dot (follow-me).
    function setArrow(on) { meDot.navigating = on }

    function followTo(lat, lng, headingDeg) {
        // The map itself is rotated to the heading in the pitched view, so the
        // marker must point straight up there.
        meDot.heading = root._followTilt > 0 && root._following ? 0 : headingDeg
        // Simulated runs have no real fix feeding setMyLocation(), so keep
        // the marker on the position being followed.
        map.trackLocation("me", QtPositioning.coordinate(lat, lng))
        root._tracking = true
        if (!root._following)
            return
        if (root._drivingZoom) {
            // The driving view owns the zoom (panning or pinching ends follow
            // mode), so re-assert it: the route-fit animation or a style swap
            // can otherwise leave the camera at the wrong zoom.
            if (root._needFollowZoom) {
                map.stopFitView()
                root._needFollowZoom = false
            }
            if (Math.abs(map.zoomLevel - root._animatedZoom) > 0.01)
                map.zoomLevel = root._animatedZoom
        }
        if (root._followTilt > 0) {
            // Aim the camera ahead of the car so the car sits low on the
            // screen and most of the view shows the road to come.
            var d = 130 * Math.pow(2, 17 - map.zoomLevel)  // metres ahead; shrinks as zoom grows
            var rad = headingDeg * Math.PI / 180
            var dLat = Math.cos(rad) * d / 111320
            var dLng = Math.sin(rad) * d / (111320 * Math.max(0.2, Math.cos(lat * Math.PI / 180)))
            map.center = QtPositioning.coordinate(lat + dLat, lng + dLng)
            map.bearing = headingDeg
        } else {
            map.center = QtPositioning.coordinate(lat, lng)
        }
    }

    Connections {
        target: map
        onGestureInProgressChanged: {
            if (map.gestureInProgress && root._following) {
                root._following = false
                root.followInterrupted()
            }
        }
    }

    // --- Routes ----------------------------------------------------
    property var _routeIds: []
    property bool _traveledAdded: false

    property var _trafficIds: []

    property var _journeyStopMarkers: ({})
    function clearJourneyStops() {
        for (var id in _journeyStopMarkers) {
            map.removeLocationTracking("journey-stop-"+id)
            _journeyStopMarkers[id].destroy()
        }
        _journeyStopMarkers=({})
    }
    function setJourneyStops(legs, colors) {
        clearJourneyStops()
        var points=[]
        function add(stop, boarding, color) {
            if (!stop || typeof stop.lat!=="number" || typeof stop.lng!=="number") return
            var coord=QtPositioning.coordinate(stop.lat,stop.lng)
            if (!coord.isValid) return
            for (var k=0;k<points.length;k++) {
                var p=points[k]
                if (p.coordinate.distanceTo(coord)<20) {
                    p.boarding=p.boarding || boarding
                    p.alighting=p.alighting || !boarding
                    if (boarding) p.color=color
                    return
                }
            }
            points.push({coordinate:coord,boarding:boarding,alighting:!boarding,color:color})
        }
        for (var i=0;i<legs.length;i++) {
            var leg=legs[i]
            if (leg.type!=="transit") continue
            var prev=i>0 ? legs[i-1] : null
            var next=i+1<legs.length ? legs[i+1] : null
            var throughFrom=prev && prev.type==="transit" && (leg.stayOnVehicle || (leg.tripId && leg.tripId===prev.tripId))
            var throughTo=next && next.type==="transit" && (next.stayOnVehicle || (leg.tripId && leg.tripId===next.tripId))
            if (!throughFrom) add(leg.from,true,colors[i])
            if (!throughTo) add(leg.to,false,colors[i])
        }
        for (var j=0;j<points.length;j++) {
            var point=points[j], id=String(j)
            var marker=journeyStopComponent.createObject(root,{
                "markerColor":point.color,
                "boarding":point.boarding,
                "alighting":point.alighting
            })
            if (!marker) continue
            _journeyStopMarkers[id]=marker
            map.trackLocation("journey-stop-"+id,point.coordinate)
        }
    }
    Component {
        id: journeyStopComponent
        Rectangle {
            id: journeyStop
            property color markerColor: "#0072B2"
            property bool boarding: false
            property bool alighting: false
            width: (boarding && alighting ? 24 : 18)*M.dp
            height: width
            radius: width/2
            color: "#ffffff"
            border.color: markerColor
            border.width: 2*M.dp
            visible: false
            z: 7
            Rectangle {
                anchors.centerIn: parent
                width: (journeyStop.boarding && journeyStop.alighting ? 12 : 8)*M.dp
                height: width
                radius: width/2
                color: journeyStop.boarding ? journeyStop.markerColor : "#ffffff"
                border.color: journeyStop.markerColor
                border.width: 2*M.dp
            }
        }
    }

    property var _serviceRouteIds: []
    property var _serviceStopMarkers: ({})
    function clearServiceStops() {
        for (var id in _serviceStopMarkers) {
            map.removeLocationTracking("svc-stop-"+id)
            _serviceStopMarkers[id].destroy()
        }
        _serviceStopMarkers=({})
    }
    function setServiceStops(stops, selectedId) {
        clearServiceStops()
        for (var i=0; i<stops.length; i++) {
            var stop=stops[i]
            if (typeof stop.lat !== "number" || typeof stop.lng !== "number") continue
            var id=String(i)
            var marker=serviceStopComponent.createObject(root, {"stop":stop,"selected":stop.stopId===selectedId})
            if (!marker) continue
            _serviceStopMarkers[id]=marker
            map.trackLocation("svc-stop-"+id,QtPositioning.coordinate(stop.lat,stop.lng))
        }
    }
    Component {
        id: serviceStopComponent
        Rectangle {
            id: callingPoint
            property var stop: null
            property bool selected: false
            width: (selected ? 24 : 14)*M.dp
            height: width; radius: width/2
            color: selected ? M.primary : "#ffffff"
            border.color: stop && stop.cancelled ? "#777777" : "#225c9b"
            border.width: 2*M.dp
            visible: false; z: selected ? 9 : 8
            MouseArea {
                anchors.centerIn: parent
                width: 40*M.dp; height: width
                onClicked: if (callingPoint.stop) root.serviceStopClicked(callingPoint.stop)
            }
        }
    }
    function clearServiceRoute() {
        clearServiceStops()
        for (var i=0; i<_serviceRouteIds.length; i++) {
            var id=_serviceRouteIds[i]
            map.removeLayer(id+"-outline")
            map.removeLayer(id)
            map.removeSource(id)
        }
        _serviceRouteIds=[]
    }
    function showServiceRoute(segments) {
        clearServiceRoute()
        var all=[]
        for (var i=0; i<segments.length; i++) {
            var seg=segments[i], coords=seg.coordinates || []
            if (coords.length<2) continue
            var id="service-preview-"+i
            var color=Fmt.transitServiceColor(seg)
            map.addSourceLine(id,coords)
            map.addLayer(id+"-outline",{"type":"line","source":id,"layout":{"line-cap":"round","line-join":"round"},"paint":{"line-color":"#ffffff","line-width":9}})
            map.addLayer(id,{"type":"line","source":id,"layout":{"line-cap":"round","line-join":"round"},"paint":{"line-color":color,"line-width":6}})
            _serviceRouteIds.push(id)
            for (var j=0; j<coords.length; j++) all.push(coords[j])
        }
        return all
    }
    function clearRoutes() {
        clearJourneyStops()
        for (var t = 0; t < _trafficIds.length; t++) {
            map.removeLayer(_trafficIds[t])
            map.removeSource(_trafficIds[t])
        }
        _trafficIds = []
        for (var i = 0; i < _routeIds.length; i++) {
            var sid = _routeIds[i]
            map.removeLayer(sid + "-outline")
            map.removeLayer(sid)
            map.removeSource(sid)
        }
        _routeIds = []
        clearTraveledOverlay()
    }

    // Greys out the part of the selected route already driven/walked, drawn
    // on top of it. Called by MapView as navigation progress advances.
    function setTraveledOverlay(coordinates, color) {
        if (!coordinates || coordinates.length < 2) {
            clearTraveledOverlay()
            return
        }
        if (!root._traveledAdded) {
            map.addSourceLine("navTraveled", coordinates)
            map.addLayer("navTraveled", {
                "type": "line",
                "source": "navTraveled",
                "layout": {"line-cap": "round", "line-join": "round"},
                "paint": {"line-color": color, "line-width": 7.5}
            })
            root._traveledAdded = true
        } else {
            map.updateSourceLine("navTraveled", coordinates)
        }
    }

    function clearTraveledOverlay() {
        if (root._traveledAdded) {
            map.removeLayer("navTraveled")
            map.removeSource("navTraveled")
            root._traveledAdded = false
        }
    }

    // trafficSegments: [{coordinates, color}] drawn over the route line (the
    // slow stretches in orange/red).
    function addRoute(sourceId, coordinates, color, selected, dashed, trafficSegments) {
        map.addSourceLine(sourceId, coordinates)
        map.addLayer(sourceId + "-outline", {
            "type": "line",
            "source": sourceId,
            "layout": {"line-cap": "round", "line-join": "round"},
            "paint": {"line-color": "#ffffff", "line-width": selected ? 10.5 : 7.0,
                      "line-opacity": selected ? 1.0 : 0.85}
        })
        var paint = {"line-color": color, "line-width": selected ? 7.5 : 5.0}
        if (dashed) paint["line-dasharray"] = [2, 2]
        map.addLayer(sourceId, {
            "type": "line",
            "source": sourceId,
            "layout": {"line-cap": "round", "line-join": "round"},
            "paint": paint
        })
        _routeIds.push(sourceId)
        var segs = trafficSegments || []
        for (var k = 0; k < segs.length; k++) {
            var tid = sourceId + "-t" + k
            map.addSourceLine(tid, segs[k].coordinates)
            map.addLayer(tid, {
                "type": "line",
                "source": tid,
                "layout": {"line-cap": "round", "line-join": "round"},
                "paint": {"line-color": segs[k].color, "line-width": selected ? 7.5 : 5.0}
            })
            _trafficIds.push(tid)
        }
    }


    // --- Private National Highways overlays ------------------------

    property var _nhLineIds: []
    property var _nhMarkers: ({})

    function clearNhOverlays() {
        for (var i = 0; i < _nhLineIds.length; i++) {
            map.removeLayer(_nhLineIds[i])
            map.removeSource(_nhLineIds[i])
        }

        _nhLineIds = []

        for (var id in _nhMarkers) {
            map.removeLocationTracking("nh-marker-" + id)
            _nhMarkers[id].destroy()
        }

        _nhMarkers = ({})
        nhMessageCard.visible = false
        nhMessageCard.signData = null
    }

    function addNhRestriction(id, item, color) {
        if (!item.geometry ||
                item.geometry.type !== "LineString")
            return

        var line = item.geometry.coordinates
        var coordinates = []

        for (var i = 0; i < line.length; i++) {
            var xy = line[i]

            if (!xy || xy.length !== 2 ||
                    !isFinite(xy[0]) || !isFinite(xy[1]))
                return

            coordinates.push(
                QtPositioning.coordinate(xy[1], xy[0]))
        }

        if (coordinates.length < 2)
            return

        map.addSourceLine(id, coordinates)

        var paint = {
            "line-color": color,
            "line-width": 3.5,
            "line-opacity": item.planned ? 0.55 : 0.85
        }

        if (item.planned)
            paint["line-dasharray"] = [2, 2]

        map.addLayer(id, {
            "type": "line",
            "source": id,
            "layout": {
                "line-cap": "round",
                "line-join": "round"
            },
            "paint": paint
        })

        _nhLineIds.push(id)
    }

    function addNhMarker(id, item) {
        var xy = item.coordinates

        if (!xy || xy.length !== 2 ||
                !isFinite(xy[0]) || !isFinite(xy[1]))
            return

        var marker = nhMarkerComponent.createObject(root, {
            "signData": item
        })

        if (!marker)
            return

        _nhMarkers[id] = marker

        map.trackLocation(
            "nh-marker-" + id,
            QtPositioning.coordinate(xy[1], xy[0]))
    }

    function setNhOverlays(signs, speeds, closures) {
        clearNhOverlays()

        // Bound rendering work on mobile hardware.
        var i

        for (i = 0; i < Math.min(speeds.length, 200); i++)
            addNhRestriction("nh-speed-" + i,
                             speeds[i], "#e99b20")

        for (i = 0; i < Math.min(closures.length, 200); i++)
            addNhRestriction("nh-closure-" + i,
                             closures[i], "#d93636")

        for (i = 0; i < Math.min(signs.length, 100); i++)
            addNhMarker("vms-" + i, signs[i])
    }

    Component {
        id: nhMarkerComponent

        Rectangle {
            id: nhSignMarker
            property var signData
            width: 30 * M.dp
            height: 22 * M.dp
            radius: 3 * M.dp
            color: "#202020"
            border.color: "#ffb52e"
            border.width: 1.5 * M.dp
            visible: false
            z: 5

            Text {
                anchors.centerIn: parent
                text: "VMS"
                color: "#ffb52e"
                font.bold: true
                font.pixelSize: 10 * M.dp
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    nhMessageCard.signData = nhSignMarker.signData
                    nhMessageCard.visible = true
                }
            }
        }
    }



    function nhMessageText(sign) {
        if (!sign || !sign.messages)
            return ""

        var pages = []

        for (var i = 0; i < sign.messages.length; i++) {
            var message = sign.messages[i]

            if (!message.pages)
                continue

            for (var j = 0; j < message.pages.length; j++) {
                var lines = message.pages[j]

                if (lines && lines.join)
                    pages.push(lines.join("\n"))
            }
        }

        return pages.join("\n\n")
    }

    Rectangle {
        id: nhMessageCard

        property var signData: null

        visible: false
        z: 30

        anchors.centerIn: parent
        width: Math.min(parent.width - 32 * M.dp, 340 * M.dp)
        height: nhMessageContent.height + 24 * M.dp

        radius: 8 * M.dp
        color: M.surface
        border.color: "#888888"
        border.width: 1

        Column {
            id: nhMessageContent
            anchors.centerIn: parent
            width: parent.width - 24 * M.dp
            spacing: 10 * M.dp

            Text {
                width: parent.width
                text: qsTr("National Highways message sign")
                color: M.ink
                font.bold: true
                font.pixelSize: 15 * M.dp
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                color: M.inkMuted
                font.pixelSize: 13 * M.dp
                wrapMode: Text.WordWrap

                text: nhMessageCard.signData
                    ? (nhMessageCard.signData.roads || []).join(", ")
                      + " · "
                      + (nhMessageCard.signData.direction || "")
                    : ""
            }

            Rectangle {
                width: parent.width
                height: nhSignText.implicitHeight + 24 * M.dp
                color: "#202020"
                radius: 5 * M.dp
                border.color: "#ffb52e"

                Text {
                    id: nhSignText
                    width: parent.width - 20 * M.dp
                    anchors.centerIn: parent
                    horizontalAlignment: Text.AlignHCenter
                    color: "#ffb52e"
                    font.bold: true
                    font.family: "monospace"
                    font.pixelSize: 17 * M.dp
                    wrapMode: Text.WordWrap

                    text: root.nhMessageText(
                        nhMessageCard.signData)
                    textFormat: Text.PlainText
                }
            }

            Text {
                width: parent.width
                color: M.inkMuted
                font.pixelSize: 11 * M.dp
                wrapMode: Text.WordWrap
                text: qsTr("Reported message. Not confirmed for your carriageway.")
            }

            Rectangle {
                width: parent.width
                height: 40 * M.dp
                radius: 5 * M.dp
                color: "#555555"

                Text {
                    anchors.centerIn: parent
                    color: "white"
                    text: qsTr("Close")
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: nhMessageCard.visible = false
                }
            }
        }
    }

    // --- Street Manager: separate informational map layer -----------------
    property var _smLineIds: []
    property var _smMarkers: ({})
    function clearStreetWorks() {
        for (var i=0; i<_smLineIds.length; ++i) {
            map.removeLayer(_smLineIds[i])
            map.removeSource(_smLineIds[i])
        }
        _smLineIds=[]
        for (var id in _smMarkers) {
            map.removeLocationTracking("sm-marker-"+id)
            _smMarkers[id].destroy()
        }
        _smMarkers=({})
        smCard.report=null
    }
    function streetWorksColor(item) {
        return item.status_conflict ? "#777777" : item.planned ? "#8168b4" : "#d17b19"
    }
    function streetWorksTitle(item) {
        if (!item) return ""
        if (item.status_conflict) return qsTr("Conflicting roadworks report")
        if (item.restriction_status === "reported_in_progress") return qsTr("Reported active works")
        if (item.restriction_status === "scheduled_today") return qsTr("Scheduled activity")
        return qsTr("Planned works today")
    }
    function streetWorksText(item) {
        if (!item) return ""
        var rows=[]
        if (item.street_name || item.town) rows.push([item.street_name,item.town].filter(function(x){return !!x}).join(", "))
        if (item.traffic_management)
            rows.push((item.traffic_management_basis === "reported_current" ? qsTr("Reported traffic management: %1") : qsTr("Planned traffic management: %1")).arg(item.traffic_management.replace(/_/g," ")))
        var users=[]
        if (item.carriageway_affected) users.push(qsTr("Carriageway"))
        if (item.pedestrian_affected) users.push(qsTr("Footway"))
        if (item.cycleway_affected) users.push(qsTr("Cycleway"))
        rows.push(users.length ? qsTr("Affected: %1").arg(users.join(", ")) : qsTr("Carriageway impact not established"))
        if (item.dates && item.dates.end_date) rows.push(qsTr("Expected completion: %1").arg(String(item.dates.end_date).slice(0,10)))
        if (item.highway_authority) rows.push(item.highway_authority)
        return rows.join("\n")
    }
    function addStreetLine(id, line, item) {
        var coordinates=[]
        for (var i=0;i<line.length;++i)
            coordinates.push(QtPositioning.coordinate(line[i][1],line[i][0]))
        if (coordinates.length<2) return
        map.addSourceLine(id,coordinates)
        var paint={"line-color":streetWorksColor(item),"line-width":4.0,"line-opacity":0.8}
        if (item.planned || item.status_conflict) paint["line-dasharray"]=[2,2]
        map.addLayer(id,{"type":"line","source":id,"layout":{"line-cap":"round","line-join":"round"},"paint":paint})
        _smLineIds.push(id)
    }
    function setStreetWorks(items) {
        var selectedId=smCard.report ? smCard.report.id : ""
        clearStreetWorks()
        // Active works first, then priority. Bound independent QML objects
        // and MapLibre layers on mobile; do not imply comprehensive coverage.
        var ordered=[]
        for (var k=0;k<items.length;++k) ordered.push(items[k])
        ordered.sort(function(a,b){
            if (!!a.planned !== !!b.planned) return a.planned ? 1 : -1
            return Number(b.priority)-Number(a.priority)
        })
        for(var i=0;i<Math.min(ordered.length,100);++i) {
            var item=ordered[i],g=item.geometry,xy=null
            if (!g || !g.coordinates) continue
            if (g.type==="Point") xy=g.coordinates
            else if (g.type==="LineString") {
                if (g.coordinates.length<2) continue
                xy=g.coordinates[Math.floor(g.coordinates.length/2)]
                if (i<60) addStreetLine("sm-line-"+i,g.coordinates,item)
            } else if (g.type==="Polygon") {
                // Use a reported boundary point rather than claiming a
                // centroid is an affected road or a confirmed closure.
                if (!g.coordinates.length || !g.coordinates[0].length) continue
                xy=g.coordinates[0][0]
                if (i<60) addStreetLine("sm-area-"+i,g.coordinates[0],item)
            }
            if (!xy || xy.length!==2) continue
            var id=String(i)
            var marker=smMarkerComponent.createObject(root,{"report":item})
            if (!marker) continue
            _smMarkers[id]=marker
            map.trackLocation("sm-marker-"+id,QtPositioning.coordinate(xy[1],xy[0]))
            if (selectedId && selectedId===item.id) smCard.report=item
        }
    }
    Component {
        id: smMarkerComponent
        Rectangle {
            id: smMarker
            property var report
            width: 29*M.dp; height: width; radius: width/2
            color: root.streetWorksColor(report)
            border.color: "#ffffff"; border.width: 1
            visible: false; z: 5
            Icon { anchors.centerIn: parent; name: "construction"; color: "#ffffff"; size: 20*M.dp }
            MouseArea { anchors.fill: parent; onClicked: smCard.report=smMarker.report }
        }
    }
    Rectangle {
        id: smCard
        property var report: null
        visible: !!report
        z: 31
        anchors.centerIn: parent
        width: Math.min(parent.width-32*M.dp,340*M.dp)
        height: Math.min(parent.height-24*M.dp,smContent.implicitHeight+24*M.dp)
        radius: 8*M.dp; color: M.surface
        border.color: "#888888"; border.width: 1
        Flickable {
            anchors.fill: parent; anchors.margins: 12*M.dp
            contentHeight: smContent.implicitHeight
            clip: true
            Column {
                id: smContent
                width: smCard.width-24*M.dp
                spacing: M.spacingS
                Text { width: parent.width; wrapMode: Text.WordWrap; color: M.ink; font.bold: true; font.pixelSize: 15*M.dp; text: root.streetWorksTitle(smCard.report) }
                Text { width: parent.width; wrapMode: Text.WordWrap; color: M.ink; font.pixelSize: 13*M.dp; textFormat: Text.PlainText; text: root.streetWorksText(smCard.report) }
                Text { width: parent.width; wrapMode: Text.WordWrap; color: M.inkMuted; font.pixelSize: 11*M.dp; text: qsTr("Department for Transport — Street Manager. Reported location only; restriction and direction not verified. Follow roadside signs.") }
                Rectangle {
                    width: parent.width; height: 40*M.dp; radius: 5*M.dp; color: "#555555"
                    Text { anchors.centerIn: parent; color: "white"; text: qsTr("Close") }
                    MouseArea { anchors.fill: parent; onClicked: smCard.report=null }
                }
            }
        }
    }

    // Charging markers are independent of route pins and traffic layers.
    property var _chargingMarkers: ({})
    function clearChargingStations() {
        for (var id in _chargingMarkers) {
            map.removeLocationTracking("ev-marker-"+id)
            _chargingMarkers[id].destroy()
        }
        _chargingMarkers=({})
    }
    function setChargingStations(items) {
        clearChargingStations()
        for (var i=0;i<items.length;i++) {
            var station=items[i], id=String(station.ocmId)
            var marker=chargingMarkerComponent.createObject(root,{"station":station})
            if (!marker) continue
            _chargingMarkers[id]=marker
            map.trackLocation("ev-marker-"+id,QtPositioning.coordinate(station.lat,station.lng))
        }
    }
    Component {
        id: chargingMarkerComponent
        Rectangle {
            id: charger
            property var station: null
            width: 32*M.dp; height: width
            radius: width/2
            color: "#087e72"
            border.color: "white"
            border.width: 2*M.dp
            visible: false
            z: 9
            Text {
                anchors.centerIn: parent
                text: "\u26A1"
                color: "white"
                font.pixelSize: 20*M.dp
            }
            MouseArea {
                anchors.fill: parent
                onClicked: if (charger.station) root.chargingStationClicked(charger.station)
            }
        }
    }

    property var _transitMarkers: ({})
    function clearTransitStops() {
        for (var id in _transitMarkers) {
            map.removeLocationTracking("pt-marker-"+id)
            _transitMarkers[id].destroy()
        }
        _transitMarkers = ({})
    }
    function setTransitStops(items) {
        clearTransitStops()
        for (var i=0; i<items.length; i++) {
            var stop=items[i], id=String(i)
            var marker=transitMarkerComponent.createObject(root, {"stop":stop})
            if (!marker) continue
            _transitMarkers[id]=marker
            map.trackLocation("pt-marker-"+id, QtPositioning.coordinate(stop.lat,stop.lng))
        }
    }
    Component {
        id: transitMarkerComponent
        Rectangle {
            id: ptMarker
            property var stop: null
            property var modes: stop ? (stop.modes || []) : []
            property bool rail: modes.indexOf("train") >= 0 || modes.indexOf("regionalTrain") >= 0
            width: 30*M.dp; height: width
            radius: width/2
            color: rail ? "#225c9b" : "#6450a1"
            border.color: "white"; border.width: 2*M.dp
            visible: false; z: 6
            Text {
                anchors.centerIn: parent
                text: ptMarker.rail ? "🚆" : ptMarker.modes.indexOf("ferry") >= 0 ? "⛴" :
                    ptMarker.modes.indexOf("lightRail") >= 0 ? "🚊" :
                    ptMarker.modes.indexOf("subway") >= 0 ? "Ⓜ" : "🚌"
                color: "white"; font.pixelSize: 16*M.dp
            }
            MouseArea {
                anchors.fill: parent
                onClicked: if (ptMarker.stop) root.transitStopClicked(ptMarker.stop)
            }
        }
    }

    // Search-result markers have a separate lifecycle from route, transit
    // and charging pins. One marker can represent several coincident results.
    property var _searchMarkers: ({})
    function clearSearchResults() {
        for (var key in _searchMarkers) {
            map.removeLocationTracking("search-result-" + key)
            _searchMarkers[key].destroy()
        }
        _searchMarkers = ({})
    }
    function setSearchResults(groups) {
        clearSearchResults()
        for (var i = 0; i < groups.length; ++i) {
            var marker = searchMarkerComponent.createObject(root, {"resultIndex": i})
            if (!marker) {
                clearSearchResults()
                return false
            }
            _searchMarkers[String(i)] = marker
            map.trackLocation("search-result-" + i, QtPositioning.coordinate(groups[i].lat, groups[i].lng))
        }
        return groups.length > 0
    }
    Component {
        id: searchMarkerComponent
        Rectangle {
            id: searchMarker
            property int resultIndex: -1
            width: 40*M.dp; height: width; radius: width/2
            color: M.primary
            border.color: M.primaryInk
            border.width: 2*M.dp
            visible: false
            z: 12
            Text {
                anchors.centerIn: parent
                text: String(searchMarker.resultIndex + 1)
                color: M.primaryInk
                font.pixelSize: 17*M.dp
                font.bold: true
            }
            MouseArea {
                anchors.fill: parent
                onClicked: root.searchResultClicked(searchMarker.resultIndex)
            }
        }
    }

    // --- Pins --------------------------------------------------------
    property var _pinItems: ({})

    function clearPins() {
        for (var id in _pinItems) removePin(id)
    }

    function addPin(id, lat, lng, kind) {
        removePin(id)
        map.trackLocation("pin-" + id, QtPositioning.coordinate(lat, lng))
        _pinItems[id] = pinComponent.createObject(root, {"kind": kind})
    }

    function removePin(id) {
        var item = _pinItems[id]
        if (item) {
            map.removeLocationTracking("pin-" + id)
            item.destroy()
            delete _pinItems[id]
        }
    }

    Component {
        id: pinComponent
        Pin {}
    }

    // --- My location -------------------------------------------------
    property bool _tracking: false

    function setMyLocation(lat, lng, hasFix) {
        if (!hasFix) {
            if (_tracking) { map.removeLocationTracking("me"); _tracking = false }
            meDot.visible = false
            return
        }
        map.trackLocation("me", QtPositioning.coordinate(lat, lng))
        _tracking = true
    }

    LocationDot { id: meDot; z: 10 }

    Connections {
        target: map
        onLocationChanged: {
            if (id === "me") {
                meDot.visible = visible
                meDot.x = pixel.x - meDot.width / 2
                meDot.y = pixel.y - meDot.height / 2

            } else if (id.indexOf("nh-marker-") === 0) {
                var nhId = id.substring(10)
                var nhItem = root._nhMarkers[nhId]

                if (nhItem) {
                    nhItem.visible = visible
                    nhItem.x = pixel.x - nhItem.width / 2
                    nhItem.y = pixel.y - nhItem.height / 2
                }
            } else if (id.indexOf("sm-marker-") === 0) {
                var smItem=root._smMarkers[id.substring(10)]
                if (smItem) {
                    smItem.visible=visible
                    smItem.x=pixel.x-smItem.width/2
                    smItem.y=pixel.y-smItem.height/2
                }
            } else if (id.indexOf("journey-stop-") === 0) {
                var journeyPoint=root._journeyStopMarkers[id.substring(13)]
                if (journeyPoint) {
                    journeyPoint.visible=visible
                    journeyPoint.x=pixel.x-journeyPoint.width/2
                    journeyPoint.y=pixel.y-journeyPoint.height/2
                }
            } else if (id.indexOf("svc-stop-") === 0) {
                var svc=root._serviceStopMarkers[id.substring(9)]
                if (svc) {
                    svc.visible=visible
                    svc.x=pixel.x-svc.width/2
                    svc.y=pixel.y-svc.height/2
                }
            } else if (id.indexOf("pt-marker-") === 0) {
                var pt=root._transitMarkers[id.substring(10)]
                if (pt) {
                    pt.visible=visible
                    pt.x=pixel.x-pt.width/2
                    pt.y=pixel.y-pt.height/2
                }
            } else if (id.indexOf("ev-marker-") === 0) {
                var ev=root._chargingMarkers[id.substring(10)]
                if (ev) {
                    ev.visible=visible
                    ev.x=pixel.x-ev.width/2
                    ev.y=pixel.y-ev.height/2
                }
            } else if (id.indexOf("search-result-") === 0) {
                var searchMarker = root._searchMarkers[id.substring(14)]
                if (searchMarker) {
                    searchMarker.visible = visible
                    searchMarker.x = pixel.x - searchMarker.width/2
                    searchMarker.y = pixel.y - searchMarker.height/2
                }
            } else if (id.indexOf("pin-") === 0) {
                var pinId = id.substring(4)
                var item = root._pinItems[pinId]
                if (item) {
                    item.visible = visible
                    item.x = pixel.x - item.width / 2
                    item.y = pixel.y - item.height
                }
            }
        }
    }

    MapboxMap {
        id: map
        anchors.fill: parent
        center: QtPositioning.coordinate(0, 0)
        zoomLevel: root.zoomLevel
        minimumZoomLevel: 2
        maximumZoomLevel: 21.5
        onZoomLevelChanged: root.zoomLevel = zoomLevel
        Component.onCompleted: root.ready = true

        MapboxMapGestureArea {
            id: gestures
            map: map
            activeClickedGeo: true
            activePressAndHoldGeo: true
            onClickedGeo: {
                root.mapClicked(geocoordinate)
                if (map.zoomLevel >= 15 && map.pitch < 1)
                    root.mapPoiTapped(geocoordinate, map.zoomLevel, Number(map.metersPerPixel))
            }
            onPressAndHoldGeo: root.mapLongPressed(geocoordinate)
        }
    }
}
