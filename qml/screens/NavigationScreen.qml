import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

// Full-screen turn-by-turn overlay, pushed on top of the (still visible,
// edge-to-edge) map. Deliberately has no opaque background of its own —
// unlike the other pushed screens — so the map shows through between the
// top banner and the bottom bar.
Item {
    id: root
    signal closed()
    signal manageJourneyRequested()
    // Emitted each simulated tick so AppRoot can steer the map's follow
    // camera (which lives outside this screen, alongside MapView).
    signal positionSimulated(real lat, real lng, real heading)
    // Emitted when the Follow/Overview button is tapped; AppRoot applies it
    // to the map and, on a later out-of-band pan, sets `following` back to
    // false itself (see MapView.followInterrupted).
    signal followToggled(bool wantFollow)

    property var selectedIncidentGroup: []
    readonly property real incidentPanelInset: incidentDetails.visible ? incidentDetails.height + M.spacingS : 0
    property int selectedIncidentIndex: 0
    function incidentIcon(kind) {
        return kind === "nh_vms" || kind === "nh_signal" ? "info" : kind === "nh_speed" ? "info"
             : kind === "closure" || kind === "nh_closure" ? "block" : (kind === "roadworks" || kind === "sm_roadworks") ? "construction"
             : kind === "accident" ? "car_crash" : kind === "congestion" ? "traffic" : "warning"
    }
    function incidentLabel(kind) {
        switch (kind) {
        case "nh_closure": return qsTr("Reported closure")
        case "nh_speed": return qsTr("Reported speed restriction")
        case "nh_vms": return qsTr("Motorway message sign")
        case "nh_signal": return qsTr("Observed motorway signal")
        case "closure": return qsTr("Road closure")
        case "roadworks": return qsTr("Roadworks")
        case "sm_roadworks": return qsTr("Reported roadworks")
        case "accident": return qsTr("Accident")
        case "congestion": return qsTr("Congestion")
        case "lane_restriction": return qsTr("Lane restriction")
        default: return qsTr("Road hazard")
        }
    }
    function incidentTitle(it) {
        if (!it) return ""
        if (it.type === "sm_roadworks") {
            if (it.restriction_status === "reported_in_progress") return qsTr("Reported active works")
            if (it.restriction_status === "scheduled_today") return qsTr("Scheduled activity")
            return qsTr("Planned works today")
        }
        var label = incidentLabel(it.type)
        if (it.type === "nh_closure" || it.type === "nh_speed")
            return it.planned ? qsTr("Planned: %1").arg(label) : label
        return it.approximate && it.type !== "nh_vms" ? qsTr("Possible %1").arg(label) : label
    }
    function incidentDescription(it) {
        if (!it) return ""
        var rows = []
        if (it.type === "sm_roadworks") {
            if (it.street_name || it.town)
                rows.push([it.street_name,it.town].filter(function(x){return !!x}).join(", "))
            if (it.traffic_management)
                rows.push((it.traffic_management_basis === "reported_current" ? qsTr("Reported: %1") : qsTr("Planned: %1")).arg(it.traffic_management.replace(/_/g," ")))
            if (it.dates && it.dates.end_date)
                rows.push(qsTr("Expected completion: %1").arg(String(it.dates.end_date).slice(0,10)))
            return rows.join("\n")
        }
        if (it.type === "nh_signal") {
            if (it.road) rows.push(it.road + " · " + (it.direction || ""))
            if (it.mandatory_mph) rows.push(qsTr("Last observed mandatory sign: %1 mph").arg(it.mandatory_mph))
            if (it.advisory_mph) rows.push(qsTr("Last observed advisory sign: %1 mph").arg(it.advisory_mph))
            if (it.closedLanes && it.closedLanes.length)
                rows.push(qsTr("Reported closed lane numbers: %1 of %2 lanes").arg(it.closedLanes.join(", ")).arg(it.laneCount))
            else if (it.laneClosed) rows.push(qsTr("Lane closure reported; lane position unknown"))
        }
        if (it.type === "nh_speed" && Number(it.speed_mph) > 0) {
            rows.push(qsTr("Reported restriction: %1 mph").arg(it.speed_mph))
            if (it.compliance === "mandatory") rows.push(qsTr("Reported as mandatory"))
            else if (it.compliance === "advisory") rows.push(qsTr("Reported as advisory"))
        }
        if (it.type === "nh_closure" || it.type === "nh_speed") {
            if (it.planned && Number(it.start) > 0)
                rows.push(qsTr("Starts: %1").arg(Qt.formatDateTime(new Date(Number(it.start) * 1000), Qt.DefaultLocaleShortDate)))
        }
        if (it.type === "nh_vms" && it.messages) {
            for (var i = 0; i < it.messages.length; ++i) {
                var msg = it.messages[i]
                if (typeof msg === "string" && msg.length) rows.push(msg)
                else if (msg && typeof msg.text === "string" && msg.text.length) rows.push(msg.text)
                else if (msg && typeof msg.message === "string" && msg.message.length) rows.push(msg.message)
            }
            if (rows.length === 0) rows.push(qsTr("Message text unavailable"))
        }
        if (it.description) rows.push(it.description)
        if (it.relatedReports) {
            for (var j = 0; j < it.relatedReports.length; ++j) {
                var report = it.relatedReports[j]
                rows.push(qsTr("Also reported by %1").arg(report.attribution || report.source || ""))
                if (report.description && report.description !== it.description)
                    rows.push(report.description)
            }
        }
        if (it.type.indexOf("nh_") === 0)
            rows.push(qsTr("Information only — follow roadside signs"))
        return rows.join("\n")
    }
    // Synthetic visual-only reports are never passed to Navigator or speech.
    // Require both fixture playback and an explicitly selected developer screen.
    readonly property bool incidentPreview: AppTools.fixtures && root.simulate && AppTools.devScreen === "journeybar"
    function previewIncidents() {
        var types = ["accident","closure","roadworks","congestion","nh_speed","nh_signal","sm_roadworks"]
        var out = []
        for (var i=0; i<types.length; ++i) {
            var fraction = (i+1)/8
            out.push({id:"fixture:"+i,type:types[i],fraction:fraction,
                      distance:fraction*Navigator.journeyBarLookAhead,approximate:true,
                      speed_mph:40,mandatory_mph:50,
                      description:"TEST ONLY — synthetic incident",attribution:"TEST ONLY"})
        }
        return out
    }
    // Limit only the presentation: speech and route matching retain all reports.
    function isSpeedReport(it) {
        return it.type === "nh_speed" ||
            (it.type === "nh_signal" && !it.laneClosed &&
             !(it.closedLanes && it.closedLanes.length) &&
             (Number(it.mandatory_mph) > 0 || Number(it.advisory_mph) > 0))
    }
    function limitedJourneyReports(items) {
        var speed = null, other = null
        for (var i=0; i<items.length; ++i) {
            var it=items[i], distance=Number(it.distance)
            if (!isFinite(distance) || distance < 0) continue
            // Planned reports remain in the underlying collection, not the active alert slots.
            if (it.planned) continue
            if (isSpeedReport(it)) {
                if (!speed || distance < Number(speed.distance)) speed=it
            } else {
                if (!other || distance < Number(other.distance)) other=it
            }
        }
        var result=[]
        if (speed) result.push(speed)
        if (other) result.push(other)
        result.sort(function(a,b) { return Number(a.fraction)-Number(b.fraction) })
        return result
    }
    readonly property var displayedIncidents: limitedJourneyReports(incidentPreview ? previewIncidents() : Navigator.journeyBarIncidents)
    function clusterIncidents(items, h) {
        var groups = [], spacing = 34 * M.dp
        if (h <= spacing) return groups
        for (var i=0; i<items.length; i++) {
            var fraction = Number(items[i].fraction)
            if (!isFinite(fraction) || fraction < 0 || fraction > 1) continue
            var y = Math.max(0, Math.min(h-spacing, (1-fraction)*h-spacing/2))
            var last = groups.length ? groups[groups.length-1] : null
            if (last && Math.abs(last.y-y)<spacing) last.items.push(items[i])
            else groups.push({y:y, items:[items[i]]})
        }
        return groups
    }
    Timer { id: incidentTimeout; interval: 10000; onTriggered: root.selectedIncidentGroup = [] }
    property double lastTrafficSpeechMs: 0
    Connections {
        target: Navigator
        onIncidentsChanged: {
            // Never keep a tapped report after it expires, is passed or
            // disappears on a replacement route.
            if (root.selectedIncidentGroup.length) {
                var current = root.displayedIncidents
                var fresh = []
                var selected = root.selectedIncidentGroup[root.selectedIncidentIndex]
                var selectedIndex = 0
                for (var k = 0; k < root.selectedIncidentGroup.length; ++k) {
                    for (var j = 0; j < current.length; ++j) {
                        if (current[j].id && current[j].id === root.selectedIncidentGroup[k].id) {
                            if (selected && selected.id === current[j].id) selectedIndex = fresh.length
                            fresh.push(current[j])
                            break
                        }
                    }
                }
                root.selectedIncidentGroup = fresh
                root.selectedIncidentIndex = selectedIndex
            }
            if (!root.driving || root.muted || !AppSettings.voiceGuidance || root.simulate
                    || root.gpsStale || Navigator.state !== "guiding" || Navigator.offRoute
                    || Navigator.rerouting || !Navigator.snapped || Navigator.currentSpeed < 4
                    || Navigator.distanceToManeuver < Math.max(500, Navigator.currentSpeed * 35)
                    || new Date().getTime() - root.lastTrafficSpeechMs < 60000) return
            var items = Navigator.journeyBarIncidents
            for (var i=0; i<items.length; ++i) {
                var it = items[i]
                if (it.approximate || it.distance < 50 || it.distance > 1000 || TrafficIncidents.alreadyWarned(it.id)) continue
                if (it.type !== "accident" && it.type !== "closure" && it.type !== "hazard"
                        && it.type !== "lane_restriction" && !(it.type === "congestion" && it.delay >= 180)) continue
                var message = qsTr("%1 ahead").arg(root.incidentLabel(it.type))
                if (NavigationSpeech.sayIfIdle(message, AppSettings.lang)) {
                    TrafficIncidents.markWarned(it.id)
                    root.lastTrafficSpeechMs = new Date().getTime()
                }
                break
            }
        }
    }
    property bool simulate: false
    property bool following: true
    // Place the user tapped on the map to maybe add as a stop (walk/bike
    // only); AppRoot fills it in and listens for the two signals below.
    property var stopCandidate: null
    signal addStopRequested()
    signal stopCandidateDismissed()
    // Camera-distance slider for the pitched driving view (zoom level:
    // higher = closer). AppRoot supplies povControls and listens for changes.
    property bool povControls: false
    property real povZoom: 18.3
    readonly property real povZoomMin: 16.8
    readonly property real povZoomMax: 21.0
    property bool muted: false
    onMutedChanged: if (muted) NavigationSpeech.stop()
    Component.onDestruction: {
        NavigationSpeech.stop()
        TrafficIncidents.clearUkRoad()
    }
    function speakInstruction(text, kind) {
        if (root.muted || !AppSettings.voiceGuidance || !text) return
        var message = text
        if (kind === "far" || kind === "near" || kind === "repeat") {
            if (!/^(in |after |continue for )/i.test(message) && AppSettings.lang.indexOf("en") === 0) {
                var d = Navigator.distanceToManeuver
                var distance = AppSettings.units === "imperial"
                    ? (d >= 402.336 ? (d / 1609.344).toFixed(1) + " miles" : Math.max(10, Math.round(d / 0.9144 / 10) * 10) + " yards")
                    : (d >= 1000 ? (d / 1000).toFixed(1) + " kilometres" : Math.max(10, Math.round(d / 10) * 10) + " metres")
                if (d > 25) message = "In " + distance + ", " + message
            }
        }
        NavigationSpeech.say(message, AppSettings.lang)
    }
    Connections {
        target: AppSettings
        onVoiceGuidanceChanged: if (!AppSettings.voiceGuidance) NavigationSpeech.stop()
    }
    // Accuracy (m) of the latest GPS fix, -1 before any; AppRoot keeps it up to date.
    property real gpsAccuracy: -1
    property bool gpsStale: false
    property string currentRoadText: ""
    property bool ukDetailsOpen: false
    // A quiet, continuously updated preview, not a modal warning. Never
    // show planned restrictions as active or compete with a nearby turn.
    readonly property bool nhPreviewAllowed: journeyBar.visible && !root.gpsStale
        && !root.simulate && Navigator.snapped && AppSettings.privateTrafficEnabled
        && AppSettings.trafficIncidents && Navigator.distanceToManeuver > Math.max(500, Navigator.currentSpeed * 35)
    readonly property var approachingNh: nhPreviewAllowed ? nearestNh(root.displayedIncidents) : null
    function nearestNh(items) {
        for (var i = 0; i < items.length; ++i) {
            var it = items[i]
            if (it.type.indexOf("nh_") !== 0 || it.planned || !it.directionCompatible
                    || it.distance < 50 || it.distance > 1609.344) continue
            return it
        }
        return null
    }
    function nhPreviewText(it) {
        if (!it) return ""
        if (it.type === "nh_signal") {
            if (it.laneClosed || (it.closedLanes && it.closedLanes.length))
                return qsTr("Possible lane closure ahead")
            if (it.mandatory_mph) return qsTr("Observed speed sign: %1 mph").arg(it.mandatory_mph)
            if (it.advisory_mph) return qsTr("Observed advisory sign: %1 mph").arg(it.advisory_mph)
        }
        if (it.type === "nh_speed" && Number(it.speed_mph) > 0)
            return qsTr("Reported restriction: %1 mph").arg(it.speed_mph)
        return incidentLabel(it.type)
    }
    Timer {
        interval: 5000; repeat: true
        running: root.driving && root.following && !root.simulate && !root.gpsStale
                 && Navigator.state === "guiding" && !Navigator.offRoute && !Navigator.rerouting
                 && AppSettings.privateTrafficEnabled && AppSettings.trafficIncidents
        triggeredOnStart: true
        onTriggered: TrafficIncidents.updateUkRoad(root.currentRoadText)
        onRunningChanged: if (!running) { TrafficIncidents.clearUkRoad(); root.ukDetailsOpen = false }
    }
    function ukSummary() {
        var signs = TrafficIncidents.ukSignals, links = TrafficIncidents.ukFused
        var limits = [], advice = [], closures = 0, min = 999, max = 0, slower = 0
        for (var i=0; i<signs.length; ++i) {
            var s=signs[i]
            if (s.mandatory_mph !== undefined && limits.indexOf(s.mandatory_mph)<0) limits.push(s.mandatory_mph)
            if (s.advisory_mph !== undefined && advice.indexOf(s.advisory_mph)<0) advice.push(s.advisory_mph)
            if (s.laneClosed || s.closedLanes) closures++
        }
        for (var j=0; j<links.length; ++j) {
            var l=links[j], speed=l.speedKph/1.609344
            min=Math.min(min,speed); max=Math.max(max,speed)
            if (l.profileKph>0 && l.speedKph<l.profileKph*0.7) slower++
        }
        var rows=[]
        if (limits.length) rows.push(qsTr("Reported limits: %1 mph").arg(limits.sort(function(a,b){return a-b}).join(", ")))
        if (advice.length) rows.push(qsTr("Advisory: %1 mph").arg(advice.sort(function(a,b){return a-b}).join(", ")))
        if (closures) rows.push(qsTr("Lane closure signals: %1").arg(closures))
        if (links.length) rows.push(qsTr("Observed speeds: %1–%2 mph; slower links: %3/%4").arg(Math.round(min)).arg(Math.round(max)).arg(slower).arg(links.length))

        var nhSigns = TrafficIncidents.nhVmsItems
        var nhSpeeds = TrafficIncidents.nhSpeedItems
        var nhClosures = TrafficIncidents.nhClosureItems

        var activeSpeeds = 0
        var plannedSpeeds = 0
        var activeClosures = 0
        var plannedClosures = 0

        for (var k = 0; k < nhSpeeds.length; k++) {
            if (nhSpeeds[k].planned)
                plannedSpeeds++
            else
                activeSpeeds++
        }

        for (var n = 0; n < nhClosures.length; n++) {
            if (nhClosures[n].planned)
                plannedClosures++
            else
                activeClosures++
        }

        if (TrafficIncidents.nhVmsStatus === "ready")
            rows.push(qsTr("Regional message signs: %1")
                      .arg(nhSigns.length))

        if (TrafficIncidents.nhSpeedStatus === "ready")
            rows.push(qsTr("Speed restriction sections: %1 active, %2 planned")
                      .arg(activeSpeeds).arg(plannedSpeeds))

        if (TrafficIncidents.nhClosureStatus === "ready")
            rows.push(qsTr("Closure sections: %1 active, %2 planned")
                      .arg(activeClosures).arg(plannedClosures))

        return rows.join("\n")
    }
    onGpsStaleChanged: if (gpsStale && root.onFootOrWheels) NavigationSpeech.stop()

    Rectangle {
        z: 100
        visible: Navigator.fasterRouteSaving > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - 2 * M.spacingM
        height: offerContent.height + 2 * M.spacingM
        radius: M.radiusCard
        color: M.surface
        Column {
            id: offerContent
            anchors.centerIn: parent
            width: parent.width - 2 * M.spacingM
            spacing: M.spacingS
            MText {
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("Faster route available — save %1").arg(Fmt.duration(Navigator.fasterRouteSaving))
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: M.spacingS
                PrimaryButton { text: qsTr("Use route"); onClicked: Navigator.acceptFasterRoute() }
                TextButton { text: qsTr("Keep route"); onClicked: Navigator.dismissFasterRoute() }
            }
        }
    }

    Rectangle {
        z: 101
        visible: Navigator.mode === "transit" && Navigator.state === "guiding"
                 && Navigator.transitAlternatives.length > 0
        anchors.centerIn: parent
        width: parent.width - 2 * M.spacingM
        height: Math.min(parent.height * 0.75, alternativeContent.height + 2 * M.spacingM)
        radius: M.radiusCard
        color: M.surface
        clip: true
        MouseArea { anchors.fill: parent }
        Flickable {
            anchors.fill: parent
            anchors.margins: M.spacingM
            contentHeight: alternativeContent.height
            clip: true
            Column {
                id: alternativeContent
                width: parent.width
                spacing: M.spacingS
                MText {
                    width: parent.width
                    variant: "subtitle"
                    text: qsTr("Alternative connections")
                }
                Repeater {
                    model: Navigator.transitAlternatives
                    delegate: Column {
                        width: alternativeContent.width
                        spacing: M.spacingS
                        MText {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: qsTr("%1 – %2 · %3").arg(modelData.departureText)
                                .arg(modelData.arrivalText).arg(Fmt.duration(modelData.duration))
                        }
                        MText {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: qsTr("%1 changes · %2 walking").arg(modelData.transfers)
                                .arg(Fmt.duration(modelData.walkDuration))
                        }
                        MText {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: {
                                var names = []
                                for (var i = 0; i < modelData.legs.length; ++i) {
                                    var leg = modelData.legs[i]
                                    if (leg.type === "transit")
                                        names.push((leg.lineName || leg.transportMode) + " " + (leg.headsign || ""))
                                }
                                return names.join(" · ")
                            }
                        }
                        PrimaryButton {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Use this connection")
                            enabled: !root.gpsStale && !Navigator.rerouting
                            onClicked: Navigator.acceptTransitAlternative(index)
                        }
                    }
                }
                TextButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Keep current journey")
                    onClicked: Navigator.dismissTransitAlternatives()
                }
            }
        }
    }

    Haptics { id: haptics }

    // Keeps the CPU, the 1s transit tick and GPS running with the screen off,
    // holds the display on when it should be, and publishes the transit
    // alerts (see components/NavSystem.qml, platform specific). While riding
    // transit the screen may sleep (the choice made for this feature): the
    // alight/missed notification wakes the rider back up in time.
    NavSystem {
        id: navSystem
        active: Navigator.state === "guiding" || Navigator.state === "waitingForGps"
                || Navigator.state === "rerouting"
        screenOn: false // AppRoot owns display blanking across mode transitions.
    }

    Connections {
        target: Navigator
        onAnnounce: {
            root.speakInstruction(text, kind)
            if (!root.muted && AppSettings.vibration) haptics.vibrate()
            if (kind === "alight" || kind === "alightNow" || kind === "missed")
                navSystem.notify(text)
        }
    }

    // --- Simulated GPS (dev/testing only) -----------------------------
    // Walks the planned route's own coordinate list at a plausible speed so
    // navigation can be exercised and screenshotted without a real drive.
    property var _simCoords: []
    property real _simTraveled: 0
    property real _simTotalLength: 0
    property real _simSpeed: 14

    function _simSetup() {
        var itin = TripPlanner.selected
        root._simCoords = (itin && itin.coordinates) ? itin.coordinates : []
        root._simTraveled = 0
        var mode = itin ? itin.mode : "car"
        // Transit walks its own flattened coordinate list (every leg's own
        // polyline back to back) at one average pace: Navigator's own tick
        // (sped up via setSimulationClock, see AppRoot.startNavigation) is
        // what actually drives wait/ride phase timing, not this GPS walk —
        // so this only needs to be plausible, not leg-accurate.
        root._simSpeed = mode === "pedestrian" ? 1.4 : mode === "bicycle" ? 4.2 : mode === "transit" ? 6 : 14
        var total = 0
        for (var i = 0; i < root._simCoords.length - 1; i++)
            total += root._simCoords[i].distanceTo(root._simCoords[i + 1])
        root._simTotalLength = total
    }

    function _simStep(deltaMeters) {
        if (root._simCoords.length < 2)
            return null
        root._simTraveled = Math.min(root._simTraveled + deltaMeters, root._simTotalLength)
        var acc = 0
        for (var i = 0; i < root._simCoords.length - 1; i++) {
            var segLen = root._simCoords[i].distanceTo(root._simCoords[i + 1])
            if (acc + segLen >= root._simTraveled || i === root._simCoords.length - 2) {
                var t = segLen > 0 ? Math.min(1, Math.max(0, (root._simTraveled - acc) / segLen)) : 1
                var a = root._simCoords[i], b = root._simCoords[i + 1]
                return {
                    lat: a.latitude + (b.latitude - a.latitude) * t,
                    lng: a.longitude + (b.longitude - a.longitude) * t,
                    heading: a.azimuthTo(b),
                    done: root._simTraveled >= root._simTotalLength
                }
            }
            acc += segLen
        }
        return null
    }

    Component.onCompleted: {
        TrafficIncidents.resetWarnings()
        if (root.simulate)
            root._simSetup()
    }

    Timer {
        id: simTimer
        interval: 250
        repeat: true
        // Played back at 4x so a multi-minute trip finishes in seconds.
        running: root.simulate && root._simCoords.length > 1 && Navigator.state !== "arrived"
        onTriggered: {
            var p = root._simStep(root._simSpeed * 4 * (interval / 1000))
            if (!p)
                return
            Navigator.updatePosition(p.lat, p.lng, 5, root._simSpeed, p.heading)
            root.positionSimulated(p.lat, p.lng, p.heading)
            if (p.done)
                stop()
        }
    }

    // Whether the current leg is turn-by-turn (car/walk/bike, or a transit
    // walking leg) rather than one of the wait/ride/alight transit phases.
    readonly property bool onFootOrWheels: Navigator.mode !== "transit" || Navigator.transitPhase === "walk"

    // --- Top banner ----------------------------------------------------
    // A square card in the top-left corner while turn-by-turn guidance is
    // showing; its size follows the window (so it shrinks in split screen).
    // The other states (transit, waiting for GPS, ...) use a short, wider
    // card. Motorway ramps and exits get the blue motorway-sign look.
    readonly property bool turnCard: onFootOrWheels && Navigator.state === "guiding" && !Navigator.rerouting && !Navigator.offRoute
    readonly property real cardSide: Math.max(104 * M.dp, Math.min(240 * M.dp, Math.min(width, height) * 0.36))
    readonly property bool driving: Navigator.mode === "car"
    readonly property real drivingText: Math.max(22 * M.dp, cardSide * 0.17)
    readonly property real drivingCardWidth: Math.min(width - 2 * M.spacingS, Math.max(cardSide, width - 72 * M.dp))
    readonly property var roadSign: Fmt.roadSign(Navigator.maneuverAction, Navigator.instruction, Navigator.junctionGuidance)
    readonly property bool motorway: turnCard && driving && roadSign.highway
        && (Navigator.junctionGuidance.highway === true
            || !/^A\d+(?![0-9])$/.test(roadSign.ref || ""))
    readonly property bool distantManeuver: turnCard && Navigator.mode === "car"
        && Navigator.distanceToManeuver > 3218.688 && !Navigator.offRoute
    readonly property var laneData: Navigator.upcomingLanes
    readonly property bool showLanes: Navigator.mode === "car" && laneData.length > 0
        && Navigator.state === "guiding" && !Navigator.offRoute && !Navigator.rerouting
    function laneArrow(direction) {
        switch (direction) {
        case "LEFT": return "↰"
        case "RIGHT": return "↱"
        case "SLIGHT_LEFT": return "↖"
        case "SLIGHT_RIGHT": return "↗"
        case "SHARP_LEFT": return "↙"
        case "SHARP_RIGHT": return "↘"
        case "UTURN_LEFT": return "↶"
        case "UTURN_RIGHT": return "↷"
        default: return "↑"
        }
    }

    Rectangle {
        id: banner
        MouseArea {
            anchors.fill: parent
            enabled: root.turnCard
            z: 20
            onClicked: root.speakInstruction(Navigator.instruction, "repeat")
        }
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: M.spacingS
        width: root.turnCard ? (root.driving ? root.drivingCardWidth : root.cardSide)
                             : Math.min(root.width - 2 * M.spacingS, Math.max(root.cardSide * 2, 300 * M.dp))
        height: !visible ? 0 : root.turnCard ? Math.max(root.driving ? 0 : root.cardSide, Math.max(turnIcon.y + turnIcon.height, turnDistance.y + turnDistance.height) + instructionColumn.implicitHeight + turnContent.pad) : Math.max(80 * M.dp, root.cardSide * 0.6)
        radius: M.restyled ? 0 : 12 * M.dp
        // Tints amber while off the planned route or hurrying for a
        // connection, green once it's time to get off, blue for motorway
        // ramps and exits.
        color: Navigator.mode === "transit" && Navigator.transitPhase === "alight" ? M.good
                : (Navigator.state === "guiding" && (Navigator.offRoute || (root.onFootOrWheels && Navigator.hurry))) ? M.traffic
                : root.motorway ? "#00549f"
                : M.banner
        visible: Navigator.state !== "arrived" && !root.distantManeuver

        Rectangle {
            visible: M.sign && !root.motorway
            anchors.fill: parent
            radius: parent.radius
            color: "transparent"
            border.width: M.borderW * 1.5
            border.color: M.borderColor
        }
        Rectangle {
            visible: M.quiet
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 4 * M.dp
            color: M.primary
        }
        // The white inner frame of a motorway sign.
        Rectangle {
            visible: root.motorway
            anchors.fill: parent
            anchors.margins: 3 * M.dp
            radius: Math.max(0, parent.radius - 3 * M.dp)
            color: "transparent"
            border.width: Math.max(2, 2 * M.dp)
            border.color: "#ffffff"
        }

        Item {
            id: turnContent
            visible: root.turnCard
            anchors.fill: parent
            readonly property real pad: root.cardSide * 0.08

            Item {
                id: turnIcon
                x: turnContent.pad
                y: turnContent.pad
                width: root.cardSide * 0.42
                height: width
                readonly property var guidance: Navigator.junctionGuidance
                readonly property var symbol: Fmt.turnSymbol(Navigator.maneuverAction, Navigator.maneuverDirection, guidance)
                readonly property bool roundabout: Navigator.maneuverAction === "roundaboutEnter" || Navigator.maneuverAction === "roundaboutExit"
                readonly property bool numberedFallback: roundabout && !schematic && (guidance.roundaboutExit || 0) > 0
                readonly property bool schematic: roundabout
                    && guidance.roundaboutExitBearing !== undefined
                    && guidance.roundaboutClockwise !== undefined
                Icon {
                    anchors.centerIn: parent
                    visible: !turnIcon.schematic && !turnIcon.numberedFallback
                    name: turnIcon.symbol.name
                    transform: Scale { origin.x: turnIcon.width / 2; xScale: turnIcon.symbol.mirror ? -1 : 1 }
                    size: parent.width
                    color: "#ffffff"
                }
                Canvas {
                    id: roundaboutCanvas
                    anchors.fill: parent
                    visible: turnIcon.schematic
                    onVisibleChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    Connections {
                        target: Navigator
                        onManeuverChanged: roundaboutCanvas.requestPaint()
                    }
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        if (!turnIcon.schematic) return
                        var cx = width / 2, cy = height / 2
                        var r = width * 0.25
                        var start = Math.PI / 2
                        // Exit bearing is measured relative to the approaching vehicle.
                        var end = (Number(turnIcon.guidance.roundaboutExitBearing) - 90) * Math.PI / 180
                        var clockwise = turnIcon.guidance.roundaboutClockwise
                        ctx.lineWidth = Math.max(2, width * 0.065)
                        ctx.lineCap = "round"
                        ctx.lineJoin = "round"
                        ctx.strokeStyle = "rgba(255,255,255,0.35)"
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, 0, Math.PI * 2)
                        ctx.stroke()
                        ctx.strokeStyle = "#ffffff"
                        ctx.beginPath()
                        ctx.moveTo(cx, height * 0.94)
                        ctx.lineTo(cx, cy + r)
                        // A U-turn returns down the entry side; explicitly draw a full circle.
                        var sweepEnd = Math.abs(Number(turnIcon.guidance.roundaboutExitBearing)) >= 179.9
                                     ? start + (clockwise ? 2 : -2) * Math.PI : end
                        ctx.arc(cx, cy, r, start, sweepEnd, !clockwise)
                        var tipX = cx + Math.cos(end) * width * 0.42
                        var tipY = cy + Math.sin(end) * height * 0.42
                        ctx.lineTo(tipX, tipY)
                        ctx.stroke()
                        var arrow = width * 0.13
                        ctx.beginPath()
                        ctx.moveTo(tipX - Math.cos(end - 0.55) * arrow, tipY - Math.sin(end - 0.55) * arrow)
                        ctx.lineTo(tipX, tipY)
                        ctx.lineTo(tipX - Math.cos(end + 0.55) * arrow, tipY - Math.sin(end + 0.55) * arrow)
                        ctx.stroke()
                    }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.64
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: "#ffffff"
                    border.width: Math.max(2, parent.width * 0.065)
                    visible: turnIcon.numberedFallback
                }
                MText {
                    font.family: M.navigationFontFamily
                    anchors.centerIn: parent
                    visible: (turnIcon.schematic || turnIcon.numberedFallback) && (turnIcon.guidance.roundaboutExit || 0) > 0
                    font.pixelSize: parent.width * (turnIcon.numberedFallback ? 0.32 : 0.22)
                    color: "#ffffff"
                    text: turnIcon.guidance.roundaboutExit || ""
                }
            }
            MText {
                font.family: M.navigationFontFamily
                id: turnDistance
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: root.driving ? turnIcon.top : turnIcon.bottom
                anchors.margins: turnContent.pad
                anchors.leftMargin: root.driving ? turnIcon.width + 2 * turnContent.pad : turnContent.pad
                anchors.topMargin: root.driving ? turnIcon.height * 0.20 : 0
                anchors.rightMargin: root.driving && Navigator.hasThen ? thenChip.width + 2 * turnContent.pad : turnContent.pad
                font.pixelSize: root.driving ? root.drivingText : root.cardSide * 0.17
                font.weight: M.weightSemiBold
                color: "#ffffff"
                text: Fmt.distance(Navigator.distanceToManeuver, AppSettings.units)
            }
            Column {
                id: instructionColumn
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: root.driving ? turnIcon.bottom : turnDistance.bottom
                anchors.margins: turnContent.pad
                anchors.topMargin: 0
                spacing: 1
                MText {
                    font.family: M.navigationFontFamily
                    visible: (root.driving || root.motorway) && (root.roadSign.ref !== "" || root.roadSign.exitNo !== "" || root.roadSign.junctionName !== "")
                             || (Navigator.junctionGuidance.roundaboutExit || 0) > 0
                    width: parent.width
                    font.pixelSize: root.driving ? root.drivingText : root.cardSide * 0.115
                    font.weight: M.weightSemiBold
                    color: "#ffffff"
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    text: (Navigator.junctionGuidance.roundaboutExit || 0) > 0
                          ? qsTr("Exit %1").arg(Navigator.junctionGuidance.roundaboutExit) + (root.roadSign.ref ? " · " + root.roadSign.ref : "")
                          : (root.roadSign.exitNo !== "" ? qsTr("Exit %1").arg(root.roadSign.exitNo) : "")
                          + (root.roadSign.exitNo !== "" && root.roadSign.ref !== "" ? " · " : "")
                          + root.roadSign.ref
                          + (root.roadSign.junctionName && root.roadSign.junctionName !== root.roadSign.ref
                             ? ((root.roadSign.exitNo || root.roadSign.ref) ? " · " : "") + root.roadSign.junctionName : "")
                }
                MText {
                    font.family: M.navigationFontFamily
                    width: parent.width
                    font.pixelSize: root.driving ? root.drivingText : root.cardSide * 0.085
                    font.weight: root.driving ? M.weightSemiBold : M.weightRegular
                    color: "#ffffff"
                    wrapMode: Text.Wrap
                    maximumLineCount: root.driving ? 3 : (root.motorway && root.roadSign.ref !== "") || (Navigator.junctionGuidance.roundaboutExit || 0) > 0 ? 2 : 3
                    elide: Text.ElideRight
                    // First sentence only; the full instruction is still spoken.
                    text: Navigator.mode === "transit" && Navigator.hurry
                          ? qsTr("Hurry — %1 departs in %2").arg(Navigator.lineName).arg(Fmt.duration(Navigator.secondsToDeparture))
                          : (root.roadSign.toward !== "" && (root.motorway || (root.roadSign.explicitSignDestinations && (Navigator.maneuverAction === "fork" || Navigator.maneuverAction === "rampProceed" || Navigator.maneuverAction === "exit")) || (Navigator.junctionGuidance.roundaboutExit || 0) > 0) ? root.roadSign.toward
                                                                         : (Navigator.instruction || "").split(". ")[0])
                }
            }
        }

        Column {
            id: thenChip
            visible: root.turnCard && Navigator.hasThen
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: root.cardSide * 0.08
            spacing: 0
            MText {
                font.family: M.navigationFontFamily
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !root.driving
                font.pixelSize: root.cardSide * 0.08
                color: Qt.rgba(1, 1, 1, 0.85)
                text: qsTr("Then")
            }
            Icon {
                id: thenIcon
                anchors.horizontalCenter: parent.horizontalCenter
                readonly property var symbol: Fmt.turnSymbol(Navigator.thenAction, Navigator.thenDirection)
                name: thenIcon.symbol.name
                transform: Scale { origin.x: thenIcon.width / 2; xScale: thenIcon.symbol.mirror ? -1 : 1 }
                size: root.driving ? root.drivingText * 1.25 : root.cardSide * 0.2
                color: "#ffffff"
            }
        }

        // --- Transit: waiting to board --------------------------------
        Row {
            visible: Navigator.mode === "transit" && Navigator.transitPhase === "wait" && !Navigator.missedConnection
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: M.spacingM
            spacing: M.spacingM

            LineBadge {
                anchors.verticalCenter: parent.verticalCenter
                label: Navigator.lineName || Fmt.transitLabel(Navigator.transportMode)
                iconName: Fmt.transitIcon(Navigator.transportMode)
                lineColor: Fmt.transitLegColors(Navigator.activeTransitLegs)[Navigator.legIndex] || "#687783"
                textColor: Fmt.contrastingText(Fmt.transitLegColors(Navigator.activeTransitLegs)[Navigator.legIndex] || "#687783")
            }
            Column {
                width: parent.width - 120 * M.dp
                spacing: 2 * M.dp
                MText {
                    font.family: M.navigationFontFamily
                    variant: "title"
                    color: "#ffffff"
                    text: qsTr("→ %1").arg(Navigator.headsign)
                }
                MText {
                    font.family: M.navigationFontFamily
                    variant: "caption"
                    color: Qt.rgba(1, 1, 1, 0.9)
                    text: (Navigator.platform ? qsTr("Platform %1 · ").arg(Navigator.platform) : "")
                          + qsTr("departs %1").arg(Navigator.departureText)
                          + (Navigator.departureDelay > 0 ? " (+" + Math.round(Navigator.departureDelay / 60) + ")" : "")
                }
                TextButton {
                    visible: Navigator.routingProvider === "Transitous"
                    text: qsTr("I have boarded")
                    color_: "#ffffff"
                    onClicked: Navigator.confirmTransitBoarding()
                }
            }
            MText {
                font.family: M.navigationFontFamily
                anchors.verticalCenter: parent.verticalCenter
                variant: "title"
                color: "#ffffff"
                text: Fmt.duration(Navigator.secondsToDeparture)
            }
        }

        // --- Transit: missed connection --------------------------------
        Column {
            visible: Navigator.mode === "transit" && Navigator.missedConnection
            anchors.centerIn: parent
            spacing: M.spacingS
            MText { font.family: M.navigationFontFamily; anchors.horizontalCenter: parent.horizontalCenter; variant: "subtitle"; color: "#ffffff"; text: qsTr("Missed %1?").arg(Navigator.lineName) }
            TextButton {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Find next connection")
                color_: "#ffffff"
                onClicked: Navigator.replanTransit()
            }
            TextButton {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: Navigator.routingProvider === "Transitous"
                text: qsTr("I have boarded")
                color_: "#ffffff"
                onClicked: Navigator.confirmTransitBoarding()
            }
        }

        // --- Transit: riding / about to alight --------------------------
        Row {
            visible: Navigator.mode === "transit" && (Navigator.transitPhase === "ride" || Navigator.transitPhase === "alight")
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: M.spacingM
            spacing: M.spacingM

            LineBadge {
                anchors.verticalCenter: parent.verticalCenter
                label: Navigator.lineName || Fmt.transitLabel(Navigator.transportMode)
                iconName: Fmt.transitIcon(Navigator.transportMode)
                lineColor: Fmt.transitLegColors(Navigator.activeTransitLegs)[Navigator.legIndex] || "#687783"
                textColor: Fmt.contrastingText(Fmt.transitLegColors(Navigator.activeTransitLegs)[Navigator.legIndex] || "#687783")
            }
            Column {
                width: parent.width - 60 * M.dp
                spacing: 2 * M.dp
                MText {
                    font.family: M.navigationFontFamily
                    variant: "title"
                    color: "#ffffff"
                    text: Navigator.stayOnVehicle && Navigator.stopsRemaining <= 1
                          ? qsTr("Stay on board")
                          : Navigator.transitPhase === "alight"
                          ? qsTr("Get off at the next stop")
                          : (Navigator.stopsRemaining === 1 ? qsTr("1 stop to %1").arg(Navigator.alightStopName)
                                                             : qsTr("%1 stops to %2").arg(Navigator.stopsRemaining).arg(Navigator.alightStopName))
                }
                MText {
                    font.family: M.navigationFontFamily
                    variant: "caption"
                    visible: Navigator.transitPhase === "ride" && Navigator.nextStopName.length > 0
                    color: Qt.rgba(1, 1, 1, 0.9)
                    text: qsTr("Next: %1").arg(Navigator.nextStopName)
                }
            }
        }

        Column {
            visible: Navigator.state === "waitingForGps"
            anchors.centerIn: parent
            spacing: M.spacingXs
            MText { font.family: M.navigationFontFamily; anchors.horizontalCenter: parent.horizontalCenter; variant: "subtitle"; color: "#ffffff"; text: qsTr("Waiting for GPS…") }
            MText {
                font.family: M.navigationFontFamily
                anchors.horizontalCenter: parent.horizontalCenter
                variant: "caption"
                color: Qt.rgba(1, 1, 1, 0.85)
                text: root.gpsStale ? qsTr("GPS signal lost — waiting for a fix")
                                           : root.gpsAccuracy < 0 ? qsTr("No location yet")
                                           : qsTr("Accuracy %1 m, too rough").arg(Math.round(root.gpsAccuracy))
            }
        }

        Column {
            // `rerouting` is a separate bool, not a state value: Navigator
            // stays in "guiding" the whole time a reroute request is out.
            visible: root.onFootOrWheels && Navigator.state === "guiding" && Navigator.rerouting
            anchors.centerIn: parent
            spacing: M.spacingXs
            MText { font.family: M.navigationFontFamily; anchors.horizontalCenter: parent.horizontalCenter; variant: "subtitle"; color: "#ffffff"; text: qsTr("Recalculating…") }
        }

        Column {
            visible: root.onFootOrWheels && Navigator.state === "guiding" && Navigator.offRoute && !Navigator.rerouting
            anchors.centerIn: parent
            MText { font.family: M.navigationFontFamily; variant: "subtitle"; color: "#ffffff"; text: Navigator.routeRetryPending ? qsTr("Route unavailable — retrying…") : qsTr("Off route — checking…") }
        }

        Column {
            visible: Navigator.state === "error"
            anchors.centerIn: parent
            spacing: M.spacingXs
            MText { font.family: M.navigationFontFamily; anchors.horizontalCenter: parent.horizontalCenter; variant: "subtitle"; color: "#ffffff"; text: qsTr("Couldn't start navigation") }
        }
    }

    RoundIconButton {
        id: muteButton
        anchors.left: parent.left
        anchors.top: banner.bottom
        anchors.margins: M.spacingM
        iconName: root.muted ? "volume_off" : "volume_up"
        onClicked: root.muted = !root.muted
    }

    RoundIconButton {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: M.spacingM
        iconName: root.following ? "fullscreen" : "navigation"
        onClicked: {
            root.following = !root.following
            root.followToggled(root.following)
        }
    }

    // Stop / give-way sign or speed camera ahead (RoadAlerts). Right of the
    // turn card when there is room before the follow button, else under the
    // mute button.
    RoadAlertChip {
        id: alertChip
        readonly property real room: root.width - (banner.x + banner.width) - M.spacingS
                                     - (44 * M.dp + 2 * M.spacingM)
        readonly property bool beside: room >= 124 * M.dp
        compact: root.driving || room < 230 * M.dp
        minimumTextSize: root.driving ? root.drivingText : 0
        x: beside ? banner.x + banner.width + M.spacingS : M.spacingM
        y: beside ? banner.y : muteButton.y + muteButton.height + M.spacingS
        z: 5
        visible: Navigator.mode === "car" && Navigator.state !== "arrived" && RoadAlerts.kind !== ""
    }

    // Rolling 50-mile traffic preview, with a fixed final-mile arrival scale.
    // The bottom bar remains the authoritative
    // ETA/duration/distance display; this narrow card adds traffic context.
    Card {
        id: journeyBar
        z: 6
        anchors.right: parent.right
        anchors.rightMargin: M.spacingS
        y: Math.max(banner.y + banner.height + M.spacingS, 64 * M.dp)
        width: 38 * M.dp
        height: Math.max(0, bottomBar.y - y - M.spacingS)
        visible: (AppSettings.journeyBar || root.incidentPreview) && root.driving && root.following && !povSlider.visible
                 && Navigator.state === "guiding" && !Navigator.offRoute && !Navigator.rerouting
                 && height >= 160 * M.dp && root.width >= 280 * M.dp
        Column {
            anchors.fill: parent
            anchors.margins: 3 * M.dp
            spacing: 3 * M.dp
            Item {
                id: track
                width: parent.width
                height: Math.max(0, parent.height - (nextDelay.visible ? nextDelay.height + parent.spacing : 0))
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 10 * M.dp
                    height: parent.height
                    radius: width / 2
                    color: M.good // No reported congestion on the remaining journey
                    clip: true
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: parent.height * Navigator.journeyBarProgress
                        color: M.outline
                    }
                    Repeater {
                        model: journeyBar.visible ? Navigator.journeyBarTraffic : []
                        delegate: Rectangle {
                            width: parent.width
                            y: parent.height * (1 - modelData.end)
                            height: parent.height * (modelData.end - modelData.start)
                            color: modelData.level >= 2 ? "#e5251b" : "#ff9500"
                        }
                    }
                }
                Repeater {
                    id: incidentMarkers
                    model: journeyBar.visible ? root.clusterIncidents(root.displayedIncidents, track.height) : []
                    onCountChanged: console.info("Traffic incidents: journey bar clusters=" + count)
                    delegate: Rectangle {
                        z: 2 // Keep incident symbols above traffic and position indicator.
                        width: 32 * M.dp
                        height: width
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: modelData.y
                        radius: width / 2
                        color: modelData.items[0].type === "sm_roadworks" ? (modelData.items[0].planned ? "#8168b4" : "#d17b19") : modelData.items[0].approximate ? "#676767" : modelData.items[0].type === "closure" || modelData.items[0].type === "accident" ? "#b82020" : "#b65c00"
                        border.color: "#ffffff"
                        border.width: 1
                        Icon {
                            anchors.centerIn: parent
                            name: root.incidentIcon(modelData.items[0].type)
                            color: "#ffffff"
                            size: 23 * M.dp
                            visible: !incidentSpeed.visible
                        }
                        MText {
                            id: incidentSpeed
                            anchors.centerIn: parent
                            readonly property real limit: Number(modelData.items[0].type === "nh_signal" ? (modelData.items[0].mandatory_mph || modelData.items[0].advisory_mph) : modelData.items[0].speed_mph)
                            visible: root.isSpeedReport(modelData.items[0]) && limit > 0
                            text: visible ? String(limit) : ""
                            color: "#ffffff"
                            font.pixelSize: 14 * M.dp
                            font.bold: true
                        }
                        Rectangle {
                            visible: modelData.items.length > 1
                            anchors.right: parent.right
                            anchors.top: parent.top
                            width: 15 * M.dp; height: width; radius: width / 2
                            color: "#ffffff"
                            Text { anchors.centerIn: parent; text: modelData.items.length > 9 ? "9+" : String(modelData.items.length); color: "#222222"; font.pixelSize: 9 * M.dp }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                root.selectedIncidentGroup = modelData.items
                                root.selectedIncidentIndex = 0
                                incidentTimeout.restart()
                            }
                        }
                    }
                }
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Math.max(0, Math.min(parent.height - height, parent.height * (1 - Navigator.journeyBarProgress) - height / 2))
                    width: 16 * M.dp
                    height: width
                    radius: width / 2
                    color: "#3578d3"
                    border.color: "#ffffff"
                    border.width: 2 * M.dp
                }
            }
            MText {
                font.family: M.navigationFontFamily
                id: nextDelay
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                visible: root.incidentPreview || (Navigator.nextCongestionDistance >= 0
                         && Navigator.nextCongestionDistance <= Navigator.journeyBarLookAhead)
                wrapMode: Text.Wrap
                variant: "caption"
                font.pixelSize: 10 * M.dp
                color: M.traffic
                readonly property bool imperial: AppSettings.units === "imperial"
                readonly property real distanceInUnits: Math.max(0, Navigator.nextCongestionDistance) / (imperial ? 1609.344 : 1000)
                readonly property string distanceText: (distanceInUnits < 10 ? distanceInUnits.toFixed(1) : Math.round(distanceInUnits).toString())
                text: root.incidentPreview ? "TEST" : qsTr("Traffic in %1 %2").arg(distanceText).arg(imperial ? qsTr("mi") : qsTr("km"))
            }
        }
    }

    // Closer/further slider for the 3D driving view (top = closer).
    Rectangle {
        id: povSlider
        visible: root.povControls && root.following
        anchors.right: parent.right
        anchors.rightMargin: M.spacingM
        anchors.verticalCenter: parent.verticalCenter
        width: 52 * M.dp
        height: 260 * M.dp
        radius: width / 2
        color: M.surfaceVariant
        opacity: 0.92

        readonly property real pad: 36 * M.dp
        readonly property real trackH: height - pad * 2
        readonly property real frac: (root.povZoom - root.povZoomMin) / (root.povZoomMax - root.povZoomMin)

        Icon { anchors.horizontalCenter: parent.horizontalCenter; y: 8 * M.dp; name: "add"; size: 20 * M.dp; color: M.inkMuted }
        Icon { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height - 28 * M.dp; name: "remove"; size: 20 * M.dp; color: M.inkMuted }

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: povSlider.pad
            width: 4 * M.dp
            height: povSlider.trackH
            radius: 2 * M.dp
            color: M.outline
        }
        Rectangle {
            width: 28 * M.dp
            height: width
            radius: width / 2
            color: M.primary
            anchors.horizontalCenter: parent.horizontalCenter
            y: povSlider.pad + (1 - povSlider.frac) * povSlider.trackH - height / 2
        }

        MouseArea {
            anchors.fill: parent
            function setFrom(my) {
                var f = 1 - Math.max(0, Math.min(1, (my - povSlider.pad) / povSlider.trackH))
                root.povZoom = root.povZoomMin + f * (root.povZoomMax - root.povZoomMin)
            }
            onPressed: setFrom(mouse.y)
            onPositionChanged: if (pressed) setFrom(mouse.y)
        }
    }

    // "Add this place as a stop?" card, shown after tapping the map while
    // walking or cycling.
    Card {
        id: stopCard
        visible: root.stopCandidate !== null && Navigator.state === "guiding"
                 && (Navigator.mode === "pedestrian" || Navigator.mode === "bicycle")
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: bottomBar.top
        anchors.margins: M.spacingM
        height: 88 * M.dp
        radius: M.radiusCard

        Icon { id: stopIcon; x: M.spacingM; anchors.verticalCenter: parent.verticalCenter; name: "place"; size: 26 * M.dp; color: M.bad }
        Column {
            anchors.left: stopIcon.right
            anchors.leftMargin: M.spacingS
            anchors.right: stopButtons.left
            anchors.rightMargin: M.spacingS
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2 * M.dp
            MText {
                font.family: M.navigationFontFamily
                width: parent.width
                elide: Text.ElideRight
                variant: "subtitle"
                text: root.stopCandidate ? (root.stopCandidate.title || "") : ""
            }
            MText {
                font.family: M.navigationFontFamily
                width: parent.width
                elide: Text.ElideRight
                variant: "caption"
                color: M.inkMuted
                text: root.stopCandidate && root.stopCandidate.address ? root.stopCandidate.address : qsTr("Add this place as a stop?")
            }
        }
        Row {
            id: stopButtons
            anchors.right: parent.right
            anchors.rightMargin: M.spacingS
            anchors.verticalCenter: parent.verticalCenter
            spacing: M.spacingXs
            RoundIconButton {
                iconName: "add"
                bg: M.buttonFill
                iconColor: M.buttonInk
                onClicked: root.addStopRequested()
            }
            RoundIconButton {
                iconName: "close"
                elevation: 0
                onClicked: root.stopCandidateDismissed()
            }
        }
    }

    Rectangle {
        id: currentRoadPanel
        z: 7
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: bottomBar.top
        anchors.bottomMargin: M.spacingS
        width: Math.min(roadLabel.implicitWidth + 2 * M.spacingM, parent.width - 2 * (44 * M.dp + M.spacingS))
        height: roadLabel.implicitHeight + 2 * M.spacingS
        radius: M.radiusPill
        color: M.surface
        border.color: M.outline
        border.width: 1
        visible: AppSettings.currentRoadPanel && root.driving && root.following
                 && !root.gpsStale && bottomBar.visible && root.currentRoadText !== ""
                 && Navigator.state === "guiding" && !Navigator.rerouting && width > 0
                 && y > banner.y + banner.height + M.spacingS
        MText {
            id: roadLabel
            anchors.centerIn: parent
            width: Math.max(0, parent.width - 2 * M.spacingM)
            horizontalAlignment: Text.AlignHCenter
            font.family: M.navigationFontFamily
            variant: "subtitle"
            text: root.currentRoadText
        }
    }

    // Informational depiction of a single last-observed signal, not
    // a reconstruction of a gantry or a recommendation of an open lane.
    Component {
        id: observedSignalGraphic
        Column {
            id: signalGraphic
            property var report: parent ? parent.report : null
            readonly property bool hasSignal: !!report && report.type === "nh_signal"
            readonly property var speeds: {
                var result = []
                if (!hasSignal) return result
                if (report.mandatory_mph) result.push({value: report.mandatory_mph, advisory: false})
                if (report.advisory_mph) result.push({value: report.advisory_mph, advisory: true})
                return result
            }
            readonly property var closedNumbers: hasSignal && report.closedLanes ? report.closedLanes : []
            spacing: M.spacingXs
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: M.spacingS
                visible: signalGraphic.speeds.length > 0
                Repeater {
                    model: signalGraphic.speeds
                    delegate: Column {
                        spacing: M.spacingXs
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 48 * M.dp
                            height: width
                            radius: modelData.advisory ? 5 * M.dp : width / 2
                            color: "#20252c"
                            border.color: modelData.advisory ? "#e2aa50" : "#d85c55"
                            border.width: 2 * M.dp
                            Text {
                                anchors.centerIn: parent
                                color: "#ffffff"
                                font.pixelSize: 23 * M.dp
                                font.bold: true
                                text: modelData.value
                            }
                        }
                        MText {
                            anchors.horizontalCenter: parent.horizontalCenter
                            variant: "caption"
                            text: modelData.advisory ? qsTr("Advisory mph") : qsTr("Reported mph")
                        }
                    }
                }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: M.spacingXs
                visible: signalGraphic.closedNumbers.length > 0
                Repeater {
                    // Only render explicitly reported closed lane numbers.
                    // Do not draw unreported lanes as open or infer left/right.
                    model: signalGraphic.closedNumbers
                    delegate: Rectangle {
                        width: 42 * M.dp
                        height: 44 * M.dp
                        radius: 4 * M.dp
                        color: "#20252c"
                        border.color: "#6b7178"
                        Column {
                            anchors.centerIn: parent
                            spacing: 0
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "×"
                                color: "#ef7770"
                                font.pixelSize: 24 * M.dp
                                font.bold: true
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTr("Lane %1").arg(modelData)
                                font.pixelSize: 11 * M.dp
                                color: "#ffffff"
                            }
                        }
                    }
                }
            }
            MText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: signalGraphic.closedNumbers.length > 0
                text: qsTr("Reported lane numbers only — position unverified")
            }
            MText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: signalGraphic.hasSignal && !!signalGraphic.report.laneClosed && !signalGraphic.closedNumbers.length
                text: qsTr("Closure reported — lane number unknown")
            }
        }
    }

    Card {
        id: nhApproachInfo
        z: 8
        anchors.left: parent.left
        anchors.right: journeyBar.left
        anchors.bottom: currentRoadPanel.visible ? currentRoadPanel.top : bottomBar.top
        anchors.margins: M.spacingS
        height: nhApproachColumn.implicitHeight + 2 * M.spacingS
        visible: !!root.approachingNh && !incidentDetails.visible
                 && y > banner.y + banner.height + M.spacingM
        Column {
            id: nhApproachColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: M.spacingS
            spacing: M.spacingXs
            MText {
                width: parent.width
                variant: "subtitle"
                maximumLineCount: 1
                elide: Text.ElideRight
                text: root.approachingNh ? root.nhPreviewText(root.approachingNh) : ""
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                text: root.approachingNh
                    ? qsTr("Approx. %1 ahead · National Highways").arg(Fmt.distance(root.approachingNh.distance, AppSettings.units)) : ""
            }
            Loader {
                width: parent.width
                property var report: root.approachingNh
                active: !!report && report.type === "nh_signal"
                visible: active
                sourceComponent: observedSignalGraphic
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                text: qsTr("Information only — follow roadside signs")
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                text: root.approachingNh ? root.approachingNh.attribution || "" : ""
            }
        }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (!root.approachingNh) return
                root.selectedIncidentGroup = [root.approachingNh]
                root.selectedIncidentIndex = 0
                incidentTimeout.restart()
            }
        }
    }

    Card {
        id: incidentDetails
        z: 9
        property var incident: root.selectedIncidentGroup.length > root.selectedIncidentIndex
                               ? root.selectedIncidentGroup[root.selectedIncidentIndex] : null
        anchors.left: parent.left
        anchors.right: journeyBar.left
        anchors.bottom: currentRoadPanel.visible ? currentRoadPanel.top : bottomBar.top
        anchors.margins: M.spacingS
        height: detailsColumn.implicitHeight + 2 * M.spacingS
        visible: !!incident && journeyBar.visible && !root.gpsStale
                 && y > banner.y + banner.height + M.spacingM
        Column {
            id: detailsColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: M.spacingS
            spacing: M.spacingXs
            Row {
                width: parent.width
                spacing: M.spacingXs
                Icon { name: incidentDetails.incident ? root.incidentIcon(incidentDetails.incident.type) : ""; color: M.bad }
                MText {
                    width: parent.width - 76 * M.dp
                    variant: "subtitle"
                    elide: Text.ElideRight
                    text: root.incidentTitle(incidentDetails.incident)
                }
                RoundIconButton { iconName: "close"; onClicked: root.selectedIncidentGroup = [] }
            }
            MText {
                width: parent.width
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: root.incidentDescription(incidentDetails.incident)
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                text: incidentDetails.incident ? qsTr("Approximate location · %1 · %2").arg(Fmt.distance(incidentDetails.incident.distance, AppSettings.units)).arg(incidentDetails.incident.attribution || "") : ""
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: !!incidentDetails.incident && incidentDetails.incident.type === "sm_roadworks"
                text: qsTr("Reported works near route. Restriction and direction not verified. Follow roadside signs.")
            }
            Loader {
                width: parent.width
                property var report: incidentDetails.incident
                active: !!report && report.type === "nh_signal"
                visible: active
                sourceComponent: observedSignalGraphic
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: !!incidentDetails.incident && incidentDetails.incident.type === "nh_signal"
                text: qsTr("Last observed signal only. Carriageway and lane position not verified. Follow roadside signs.")
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: !!incidentDetails.incident && !!incidentDetails.incident.corroboratingRestrictions
                         && incidentDetails.incident.corroboratingRestrictions.length > 0
                text: qsTr("Matching National Highways REST restriction reported separately — not independently verified.")
            }
            MText {
                width: parent.width
                variant: "caption"
                wrapMode: Text.WordWrap
                visible: !!incidentDetails.incident && !!incidentDetails.incident.possibleClosureOverlaps
                         && incidentDetails.incident.possibleClosureOverlaps.length > 0
                text: qsTr("Possible overlap with a National Highways closure report. Same event and direction not established.")
            }
            TextButton {
                visible: root.selectedIncidentGroup.length > 1
                text: qsTr("Next item (%1/%2)").arg(root.selectedIncidentIndex+1).arg(root.selectedIncidentGroup.length)
                onClicked: {
                    root.selectedIncidentIndex = (root.selectedIncidentIndex+1) % root.selectedIncidentGroup.length
                    incidentTimeout.restart()
                }
            }
        }
    }

    // --- Bottom bar -----------------------------------------------------
    Card {
        id: bottomBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.driving ? drivingSummary.implicitHeight + 2 * M.spacingS + (root.showLanes ? laneRow.height + M.spacingS : 0) : 96 * M.dp
        radius: M.radiusSheet
        visible: Navigator.state !== "arrived" && Navigator.state !== "error"

        Row {
            id: laneRow
            visible: root.showLanes
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: M.spacingS
            height: Math.max(44 * M.dp, root.drivingText * 1.5)
            spacing: 3 * M.dp
            Repeater {
                model: root.showLanes ? root.laneData : []
                delegate: Rectangle {
                    id: laneCell
                    property bool recommended: !!modelData.follow
                    property var arrows: modelData.directions
                    property string followedDirection: modelData.follow || ""
                    property string compatibleDirection: modelData.validDirection || ""
                    property bool compatible: !recommended && compatibleDirection !== ""
                                              && arrows.indexOf(compatibleDirection) >= 0
                    width: (laneRow.width - Math.max(0, root.laneData.length - 1) * laneRow.spacing) / Math.max(1, root.laneData.length)
                    height: laneRow.height
                    radius: 5 * M.dp
                    color: recommended ? "#00549f" : compatible ? "#18334b" : M.surfaceVariant
                    border.width: compatible ? Math.max(2, 2 * M.dp) : 0
                    border.color: "#71b7ff"
                    Row {
                        anchors.centerIn: parent
                        spacing: 1 * M.dp
                        Repeater {
                            model: laneCell.arrows
                            delegate: MText {
                                font.family: M.navigationFontFamily
                                text: root.laneArrow(modelData)
                                font.pixelSize: Math.min(root.drivingText * 1.4, laneCell.width / Math.max(1, laneCell.arrows.length) * 0.85)
                                font.bold: modelData === laneCell.followedDirection
                                color: laneCell.recommended ? (modelData === laneCell.followedDirection ? "#ffffff" : "#a3bed7") : (laneCell.compatible && modelData === laneCell.compatibleDirection ? "#ffffff" : M.inkMuted)
                            }
                        }
                    }
                }
            }
        }

        Column {
            id: drivingSummary
            visible: root.driving
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: M.spacingM
            anchors.rightMargin: M.spacingM
            anchors.topMargin: M.spacingS + (root.showLanes ? laneRow.height + M.spacingS : 0)
            spacing: M.spacingS
            Row {
                width: parent.width
                spacing: M.spacingS
                MText {
                    font.family: M.navigationFontFamily
                    width: (parent.width - parent.spacing) * 0.55
                    font.pixelSize: root.drivingText
                    font.bold: true
                    wrapMode: Text.WordWrap
                    text: Fmt.duration(Navigator.remainingSeconds)
                }
                MText {
                    font.family: M.navigationFontFamily
                    width: (parent.width - parent.spacing) * 0.45
                    font.pixelSize: root.drivingText
                    font.bold: true
                    horizontalAlignment: Text.AlignRight
                    text: Fmt.distance(Navigator.remainingDistance, AppSettings.units)
                }
            }
            MText {
                font.family: M.navigationFontFamily
                width: parent.width
                font.pixelSize: root.drivingText
                font.bold: true
                text: qsTr("Arrive %1").arg(Navigator.arrivalText)
            }
            Item {
                width: parent.width
                height: 44 * M.dp
                visible: Navigator.state === "guiding"
                MText {
                    anchors.left: parent.left
                    anchors.right: manageJourney.left
                    anchors.rightMargin: M.spacingS
                    anchors.verticalCenter: parent.verticalCenter
                    variant: "caption"
                    color: M.inkMuted
                    text: Navigator.stopCount > 0 ? qsTr("Next: %1").arg(Navigator.stops[0].title || qsTr("Intermediate stop")) : ""
                }
                TextButton {
                    id: manageJourney
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Manage stops")
                    opacity: Navigator.journeyEditAvailable && !root.gpsStale ? 1 : 0.45
                    onClicked: root.manageJourneyRequested()
                }
            }
            Row {
                width: parent.width
                spacing: M.spacingS
                SpeedLimitSign {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(64 * M.dp, root.drivingText / 0.30)
                }
                MText {
                    font.family: M.navigationFontFamily
                    id: speedValue
                    anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: root.drivingText
                    font.bold: true
                    text: Navigator.state === "guiding" && Navigator.currentSpeed >= 0
                        ? Math.round(Navigator.currentSpeed * (AppSettings.units === "imperial" ? 2.236936 : 3.6))
                          + (AppSettings.units === "imperial" ? " mph" : " km/h") : "—"
                }
                Item { width: Math.max(0, parent.width - (RoadAlerts.speedLimit > 0 && AppSettings.speedLimitSign ? Math.max(64 * M.dp, root.drivingText / 0.30) + parent.spacing : 0) - speedClose.width - speedValue.width - 2 * parent.spacing); height: 1 }
                RoundIconButton {
                    id: speedClose
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "close"
                    bg: M.bad
                    iconColor: "#ffffff"
                    onClicked: root.closed()
                }
            }
            MText {
                font.family: M.navigationFontFamily
                visible: Navigator.currentTrafficDelay > 0
                width: parent.width
                font.pixelSize: root.drivingText
                font.bold: true
                wrapMode: Text.WordWrap
                text: qsTr("Current delay +%1").arg(Fmt.duration(Navigator.currentTrafficDelay))
            }
        }

        Row {
            visible: !root.driving
            anchors.fill: parent
            anchors.topMargin: 0
            anchors.leftMargin: M.spacingM
            anchors.rightMargin: M.spacingM

            Column {
                width: parent.width - 44 * M.dp - M.spacingM
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2 * M.dp
                MText {
                    font.family: M.navigationFontFamily
                    variant: "title"
                    // remainingDistance isn't tracked across transit legs (only
                    // remainingSeconds, from each leg's own scheduled times is);
                    // showing a stale/leftover distance would be worse than
                    // just leaving it out for this mode.
                    text: Navigator.mode === "transit" ? Fmt.duration(Navigator.remainingSeconds)
                          : Fmt.duration(Navigator.remainingSeconds) + "  ·  " + Fmt.distance(Navigator.remainingDistance, AppSettings.units)
                }
                MText {
                    font.family: M.navigationFontFamily
                    variant: "caption"
                    color: M.inkMuted
                    text: (Navigator.mode === "transit" ? qsTr("Leg %1 of %2 · ").arg(Navigator.legIndex + 1).arg(Navigator.legCount) : "")
                          + (Navigator.stopCount > 0 ? qsTr("Via %1 · ").arg(Navigator.stops[0].title || qsTr("stop")) : "")
                          + qsTr("Arrive ") + Navigator.arrivalText
                }

            }

            RoundIconButton {
                anchors.verticalCenter: parent.verticalCenter
                iconName: "close"
                bg: M.bad
                iconColor: "#ffffff"
                onClicked: root.closed()
            }
        }
    }

    // --- Arrival ---------------------------------------------------
    property int arrivalSeconds: 10
    property bool arrivalConfirmed: false
    function confirmArrival() {
        if (arrivalConfirmed || Navigator.state !== "arrived") return
        arrivalConfirmed = true
        arrivalTimer.stop()
        root.closed()
    }

    Timer {
        id: arrivalTimer
        interval: 1000
        repeat: true
        running: Navigator.state === "arrived" && !root.arrivalConfirmed
        onTriggered: {
            root.arrivalSeconds = Math.max(0, root.arrivalSeconds - 1)
            if (root.arrivalSeconds === 0) root.confirmArrival()
        }
    }

    Card {
        anchors.centerIn: parent
        width: parent.width * 0.8
        height: 180 * M.dp
        visible: Navigator.state === "arrived"

        Column {
            anchors.centerIn: parent
            spacing: M.spacingM
            Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "flag"; size: 36 * M.dp; color: M.good }
            MText { anchors.horizontalCenter: parent.horizontalCenter; variant: "subtitle"; text: qsTr("You have arrived") }
            PrimaryButton { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("OK (%1)").arg(root.arrivalSeconds); onClicked: root.confirmArrival() }
        }
    }
}
