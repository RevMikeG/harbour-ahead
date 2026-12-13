import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    property bool viaPreview: false
    property bool activeJourney: false
    property var currentOrigin: null
    property bool closing: false
    readonly property bool previewAllowed: viaPreview && !!selected &&
        (activeJourney ? Navigator.canEditJourney && !Navigator.rerouting && !Navigator.offRoute && Navigator.stopCount < 5 :
                         TripPlanner.selectedMode === "car" && TripPlanner.vias.length < 5)
    function previewDetour() {
        if (!previewAllowed) return
        var origin = activeJourney ? (currentOrigin ? currentOrigin() : null) : TripPlanner.from
        if (!origin) return
        ChargingDetour.preview(origin, activeJourney ? Navigator.destination : TripPlanner.to,
            activeJourney ? Navigator.stops : TripPlanner.vias, selected,
            activeJourney ? Navigator.routingProvider : (TripPlanner.selected.provider || AppSettings.drivingProvider),
            activeJourney ? Navigator.drivingAvoidSegments() : (TripPlanner.selected.avoidSegments || []))
    }
    onSelectedChanged: ChargingDetour.clear()
    Connections {
        target: Navigator
        onStopsChanged: if (root.activeJourney) ChargingDetour.clear()
        onStateChanged: if (root.activeJourney && (Navigator.rerouting || Navigator.offRoute || Navigator.state !== "guiding")) ChargingDetour.clear()
    }
    onPreviewAllowedChanged: {
        if (!previewAllowed) ChargingDetour.clear()
    }
    Component.onDestruction: { if (!closing) { ChargingDetour.clear(); ChargingStations.clear() } }
    function finish(place) {
        if (closing) return
        closing=true
        ChargingDetour.clear()
        if (place) placeChosen(place)
        else closed()
    }
    property var nearPlace: null
    property var destination: null
    property var routeCoordinates: []
    property bool alongRoute: false
    property var selected: null
    property var searchOrigin: nearPlace
    property int radiusKm: 25
    property int networkId: 0
    property bool choosingNetwork: false
    readonly property var networks: {
        var result=[{id:0,title:qsTr("All charging networks")}], seen={}
        for(var i=0;i<ChargingStations.stations.length;i++) {
            var p=ChargingStations.stations[i]
            if(p.operatorId>0 && p.operator && !seen[p.operatorId]) {
                seen[p.operatorId]=true
                result.push({id:p.operatorId,title:p.operator})
            }
        }
        return result
    }
    readonly property var filteredStations: ChargingStations.stations.filter(function(p) {
        return root.networkId===0 || p.operatorId===root.networkId
    })
    function networkTitle() {
        for(var i=0;i<networks.length;i++) if(networks[i].id===networkId) return networks[i].title
        return qsTr("All charging networks")
    }
    signal closed()
    signal placeChosen(var place)
    function refresh() {
        selected = null
        networkId = 0
        choosingNetwork = false
        if (alongRoute) {
            ChargingStations.searchRoute(AppSettings.chargingApiKey,routeCoordinates,5,
                AppSettings.chargingConnector > 0 ? [AppSettings.chargingConnector] : [], AppSettings.chargingMinPower)
            return
        }
        if (!searchOrigin || searchOrigin.lat === undefined || searchOrigin.lng === undefined) { ChargingStations.clear(); return }
        ChargingStations.search(AppSettings.chargingApiKey, searchOrigin.lat, searchOrigin.lng,
            radiusKm, AppSettings.chargingConnector > 0 ? [AppSettings.chargingConnector] : [],
            AppSettings.chargingMinPower, 0)
    }
    Component.onCompleted: refresh()
    Rectangle { anchors.fill: parent; color: M.surface; MouseArea { anchors.fill: parent } }
    Column {
        anchors.fill: parent
        Item { width: 1; height: M.topInset }
        Item {
            width: parent.width; height: 56*M.dp
            RoundIconButton {
                id: back
                iconName: "arrow_back"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                onClicked: { if(root.choosingNetwork) root.choosingNetwork=false; else if(root.selected) root.selected=null; else root.finish(null) }
            }
            MText {
                anchors.left: back.right; anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                variant: "title"; text: qsTr("EV charging")
            }
        }
        Row {
            id: scopes
            width: parent.width
            visible: !root.selected && !root.choosingNetwork
            height: visible ? 48*M.dp : 0
            TextButton { width: parent.width/(root.routeCoordinates.length>1?3:2); text: root.nearPlace && root.nearPlace.title === qsTr("Map centre") ? qsTr("Map centre") : qsTr("Near me"); onClicked: { root.alongRoute=false; root.searchOrigin=root.nearPlace; root.refresh() } }
            TextButton { width: parent.width/(root.routeCoordinates.length>1?3:2); text: qsTr("Near destination"); enabled: !!root.destination; opacity: enabled ? 1 : 0.4
                onClicked: { root.alongRoute=false; root.searchOrigin=root.destination; root.refresh() } }
            TextButton { visible: root.routeCoordinates.length>1; width: parent.width/3; text: qsTr("Along route"); onClicked: { root.alongRoute=true; root.refresh() } }
        }
        Row {
            id: radii
            width: parent.width
            visible: !root.selected && !root.choosingNetwork && !root.alongRoute
            height: visible ? 44*M.dp : 0
            Repeater {
                model: [10,25,50,100]
                TextButton {
                    width: radii.width/4
                    color_: root.radiusKm===modelData ? M.primary : M.inkMuted
                    text: qsTr("%1 km").arg(modelData)
                    onClicked: { root.radiusKm=modelData; root.refresh() }
                }
            }
        }
        ListRow {
            id: networkRow
            width: parent.width
            visible: !root.selected && !root.choosingNetwork
            height: visible ? 64*M.dp : 0
            title: qsTr("Charging network")
            subtitle: root.networkTitle()
            showChevron: true
            onClicked: root.choosingNetwork=true
        }
        MText {
            id: status
            width: parent.width-2*M.spacingM; x: M.spacingM
            wrapMode: Text.WordWrap
            visible: !root.selected && !root.choosingNetwork
            text: AppSettings.chargingApiKey.length===0 ? qsTr("Add your Open Charge Map API key in Settings.") :
                !root.searchOrigin && !root.alongRoute ? qsTr("No search location available.") :
                ChargingStations.busy ? qsTr("Finding charging stations…") :
                ChargingStations.error.length ? ChargingStations.error :
                qsTr("%1 charging stations · %2").arg(root.filteredStations.length).arg(root.alongRoute ? qsTr("Along route") : (root.searchOrigin.title || qsTr("Selected location")))
        }
        ListView {
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-scopes.height-radii.height-networkRow.height-(status.visible?status.height:0)-attribution.height)
            visible: !root.selected && !root.choosingNetwork
            clip: true
            model: root.filteredStations
            delegate: ListRow {
                width: ListView.view.width
                iconName: "place"
                title: modelData.title
                subtitle: (modelData.operator || "") + (modelData.maxPowerKw>0 ? " · "+qsTr("%1 kW").arg(modelData.maxPowerKw) : "")
                trailingText: root.alongRoute ? Fmt.distance(modelData.distanceAlongRoute,AppSettings.units) : ""
                showChevron: true
                onClicked: { root.selected=modelData; if(root.previewAllowed) root.previewDetour() }
            }
        }
        ListView {
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-attribution.height)
            visible: root.choosingNetwork
            clip: true
            model: root.networks
            delegate: ListRow {
                title: modelData.title
                trailingText: root.networkId===modelData.id ? qsTr("Selected") : ""
                onClicked: { root.networkId=modelData.id; root.choosingNetwork=false }
            }
        }
        Flickable {
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-attribution.height)
            visible: !!root.selected
            contentWidth: width; contentHeight: details.height+2*M.spacingM
            clip: true
            Column {
                id: details
                x: M.spacingM; y: M.spacingM
                width: parent.width-2*M.spacingM
                spacing: M.spacingS
                MText { width: parent.width; variant: "title"; wrapMode: Text.WordWrap; text: root.selected ? root.selected.title : "" }
                MText { width: parent.width; wrapMode: Text.WordWrap; text: root.selected ? root.selected.address : "" }
                MText { width: parent.width; wrapMode: Text.WordWrap; visible: root.alongRoute && !!root.selected; text: visible ? qsTr("%1 from route (straight-line distance)").arg(Fmt.distance(root.selected.distanceFromRoute,AppSettings.units)) : "" }
                ChargingDetails { width: parent.width; station: root.selected }
                Column {
                    width: parent.width
                    visible: root.viaPreview
                    spacing: M.spacingXs
                    MText {
                        width: parent.width
                        variant: "subtitle"
                        text: qsTr("Driving detour")
                    }
                    MText {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: !root.previewAllowed ? qsTr("Detour preview unavailable.") :
                            ChargingDetour.busy ? qsTr("Calculating driving detour…") :
                            ChargingDetour.error.length ? ChargingDetour.error :
                            ChargingDetour.result.extraMetres === undefined ? qsTr("No detour estimate available.") :
                            qsTr("Distance change: %1%2").arg(ChargingDetour.result.extraMetres < 0 ? "−" : "+").arg(Fmt.distance(Math.abs(ChargingDetour.result.extraMetres),AppSettings.units))
                    }
                    MText {
                        width: parent.width
                        visible: root.previewAllowed && ChargingDetour.result.extraSeconds !== undefined
                        text: visible ? qsTr("Driving time change: %1 min").arg((ChargingDetour.result.extraSeconds >= 0 ? "+" : "−") + Math.round(Math.abs(ChargingDetour.result.extraSeconds)/60)) : ""
                    }
                    MText {
                        width: parent.width; wrapMode: Text.WordWrap
                        visible: root.previewAllowed && !!ChargingDetour.result.arrivalTime
                        text: visible ? qsTr("Estimated arrival: %1 (excluding charging time)").arg(Qt.formatDateTime(new Date(ChargingDetour.result.arrivalTime),Qt.DefaultLocaleShortDate)) : ""
                    }
                    TextButton {
                        visible: root.previewAllowed && !ChargingDetour.busy
                        text: qsTr("Calculate detour")
                        onClicked: root.previewDetour()
                    }
                    MText {
                        width: parent.width; wrapMode: Text.WordWrap
                        variant: "caption"
                        text: qsTr("Estimate compares fresh routes with the charger after existing stops. Traffic and route choice may change.")
                    }
                }
                PrimaryButton {
                    text: root.viaPreview ? qsTr("Add charging stop") : qsTr("Use this charging station")
                    enabled: !!root.selected && (!root.activeJourney || Navigator.canEditJourney) &&
                        (!root.viaPreview || (root.activeJourney ? Navigator.stopCount < 5 : TripPlanner.vias.length < 5))
                    onClicked: if(root.selected) root.finish(root.selected)
                }
            }
        }
        MText {
            id: attribution
            width: parent.width-2*M.spacingM; x: M.spacingM
            variant: "caption"; wrapMode: Text.WordWrap; color: M.inkMuted
            text: qsTr("Open Charge Map and its data contributors. Availability is not guaranteed.")
        }
    }
}
