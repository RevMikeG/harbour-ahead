import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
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
    Rectangle { anchors.fill: parent; color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"; MouseArea { anchors.fill: parent } }
    Column {
        anchors.fill: parent
        Item { width: 1; height: M.topInset }
        Item {
            width: parent.width; height: 56*M.dp
            RoundIconButton {
                id: back
                elevation: 0
                bg: "transparent"
                iconColor: Silica.Theme.primaryColor
                iconName: "arrow_back"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                onClicked: { if(root.choosingNetwork) root.choosingNetwork=false; else if(root.selected) root.selected=null; else root.finish(null) }
            }
            Silica.Label {
                anchors.left: back.right; anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: Silica.Theme.fontSizeLarge; text: qsTr("EV charging")
            }
        }
        Silica.ComboBox {
            id: scopes
            width: parent.width
            visible: !root.selected && !root.choosingNetwork
            label: qsTr("Search")
            currentIndex: root.alongRoute ? 2 : root.destination && root.searchOrigin === root.destination ? 1 : 0
            menu: Silica.ContextMenu {
                Silica.MenuItem {
                    text: root.nearPlace && root.nearPlace.title === qsTr("Map centre") ? qsTr("Map centre") : qsTr("Near me")
                    onClicked: { root.alongRoute=false; root.searchOrigin=root.nearPlace; root.refresh() }
                }
                Silica.MenuItem {
                    text: qsTr("Near destination")
                    enabled: !!root.destination
                    onClicked: { root.alongRoute=false; root.searchOrigin=root.destination; root.refresh() }
                }
                Silica.MenuItem {
                    text: qsTr("Along route")
                    enabled: root.routeCoordinates.length>1
                    onClicked: { root.alongRoute=true; root.refresh() }
                }
            }
        }
        Silica.ComboBox {
            id: radii
            width: parent.width
            visible: !root.selected && !root.choosingNetwork && !root.alongRoute
            label: qsTr("Radius")
            currentIndex: [10,25,50,100].indexOf(root.radiusKm)
            menu: Silica.ContextMenu {
                Repeater {
                    model: [10,25,50,100]
                    delegate: Silica.MenuItem {
                        text: qsTr("%1 km").arg(modelData)
                        onClicked: { root.radiusKm=modelData; root.refresh() }
                    }
                }
            }
        }
        Silica.BackgroundItem {
            id: networkRow
            width: parent.width
            visible: !root.selected && !root.choosingNetwork
            height: visible ? Math.max(Silica.Theme.itemSizeMedium, networkLabels.height + 2*Silica.Theme.paddingSmall) : 0
            onClicked: root.choosingNetwork=true
            Column {
                id: networkLabels
                x: Silica.Theme.horizontalPageMargin
                width: parent.width-2*x
                anchors.verticalCenter: parent.verticalCenter
                Silica.Label { width: parent.width; text: qsTr("Charging network"); wrapMode: Text.Wrap }
                Silica.Label { width: parent.width; text: root.networkTitle(); wrapMode: Text.Wrap; color: Silica.Theme.secondaryHighlightColor }
            }
        }
        Silica.Label {
            id: status
            width: parent.width-2*Silica.Theme.horizontalPageMargin; x: Silica.Theme.horizontalPageMargin
            wrapMode: Text.Wrap
            visible: !root.selected && !root.choosingNetwork
            text: AppSettings.chargingApiKey.length===0 ? qsTr("Add your Open Charge Map API key in Settings.") :
                !root.searchOrigin && !root.alongRoute ? qsTr("No search location available.") :
                ChargingStations.busy ? qsTr("Finding charging stations…") :
                ChargingStations.error.length ? ChargingStations.error :
                qsTr("%1 charging stations · %2").arg(root.filteredStations.length).arg(root.alongRoute ? qsTr("Along route") : (root.searchOrigin.title || qsTr("Selected location")))
        }
        Silica.SilicaListView {
            Silica.VerticalScrollDecorator {}
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-(scopes.visible?scopes.height:0)-(radii.visible?radii.height:0)-networkRow.height-(status.visible?status.height:0)-attribution.height)
            visible: !root.selected && !root.choosingNetwork
            clip: true
            model: root.filteredStations
            delegate: Silica.BackgroundItem {
                width: ListView.view.width
                height: Math.max(Silica.Theme.itemSizeMedium, stationLabels.height + 2*Silica.Theme.paddingMedium)
                onClicked: { root.selected=modelData; if(root.previewAllowed) root.previewDetour() }
                Column {
                    id: stationLabels
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width-2*x
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Silica.Theme.paddingSmall
                    Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: modelData.title || "" }
                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        color: Silica.Theme.secondaryHighlightColor
                        text: [modelData.operator || "", modelData.maxPowerKw>0 ? qsTr("%1 kW").arg(modelData.maxPowerKw) : "", root.alongRoute ? Fmt.distance(modelData.distanceAlongRoute,AppSettings.units) : ""].filter(function(t){return t.length>0}).join(" · ")
                    }
                }
            }
        }
        Silica.SilicaListView {
            Silica.VerticalScrollDecorator {}
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-attribution.height)
            visible: root.choosingNetwork
            clip: true
            model: root.networks
            delegate: Silica.BackgroundItem {
                width: ListView.view.width
                height: Math.max(Silica.Theme.itemSizeMedium, networkName.height + 2*Silica.Theme.paddingMedium)
                onClicked: { root.networkId=modelData.id; root.choosingNetwork=false }
                Silica.Label {
                    id: networkName
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width-2*x
                    anchors.verticalCenter: parent.verticalCenter
                    wrapMode: Text.Wrap
                    color: root.networkId===modelData.id ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                    text: modelData.title + (root.networkId===modelData.id ? " ✓" : "")
                }
            }
        }
        Silica.SilicaFlickable {
            Silica.VerticalScrollDecorator {}
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp-attribution.height)
            visible: !!root.selected
            contentWidth: width; contentHeight: details.height+2*Silica.Theme.horizontalPageMargin
            clip: true
            Column {
                id: details
                x: Silica.Theme.horizontalPageMargin; y: Silica.Theme.horizontalPageMargin
                width: parent.width-2*Silica.Theme.horizontalPageMargin
                spacing: Silica.Theme.paddingSmall
                Silica.Label { width: parent.width; font.pixelSize: Silica.Theme.fontSizeLarge; wrapMode: Text.Wrap; text: root.selected ? root.selected.title : "" }
                Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: root.selected ? root.selected.address : "" }
                Silica.Label { width: parent.width; wrapMode: Text.Wrap; visible: root.alongRoute && !!root.selected; text: visible ? qsTr("%1 from route (straight-line distance)").arg(Fmt.distance(root.selected.distanceFromRoute,AppSettings.units)) : "" }
                ChargingDetails { width: parent.width; station: root.selected }
                Column {
                    width: parent.width
                    visible: root.viaPreview
                    spacing: Silica.Theme.paddingSmall
                    Silica.Label {
                        width: parent.width
                        font.pixelSize: Silica.Theme.fontSizeMedium
                        text: qsTr("Driving detour")
                    }
                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: !root.previewAllowed ? qsTr("Detour preview unavailable.") :
                            ChargingDetour.busy ? qsTr("Calculating driving detour…") :
                            ChargingDetour.error.length ? ChargingDetour.error :
                            ChargingDetour.result.extraMetres === undefined ? qsTr("No detour estimate available.") :
                            qsTr("Distance change: %1%2").arg(ChargingDetour.result.extraMetres < 0 ? "−" : "+").arg(Fmt.distance(Math.abs(ChargingDetour.result.extraMetres),AppSettings.units))
                    }
                    Silica.Label {
                        width: parent.width
                        visible: root.previewAllowed && ChargingDetour.result.extraSeconds !== undefined
                        text: visible ? qsTr("Driving time change: %1 min").arg((ChargingDetour.result.extraSeconds >= 0 ? "+" : "−") + Math.round(Math.abs(ChargingDetour.result.extraSeconds)/60)) : ""
                    }
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap
                        visible: root.previewAllowed && !!ChargingDetour.result.arrivalTime
                        text: visible ? qsTr("Estimated arrival: %1 (excluding charging time)").arg(Qt.formatDateTime(new Date(ChargingDetour.result.arrivalTime),Qt.DefaultLocaleShortDate)) : ""
                    }
                    Silica.Button {
                        width: parent.width
                        visible: root.previewAllowed && !ChargingDetour.busy
                        text: qsTr("Calculate detour")
                        onClicked: root.previewDetour()
                    }
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: qsTr("Estimate compares fresh routes with the charger after existing stops. Traffic and route choice may change.")
                    }
                }
                Silica.Button {
                    width: parent.width
                    text: root.viaPreview ? qsTr("Add charging stop") : qsTr("Use this charging station")
                    enabled: !!root.selected && (!root.activeJourney || Navigator.canEditJourney) &&
                        (!root.viaPreview || (root.activeJourney ? Navigator.stopCount < 5 : TripPlanner.vias.length < 5))
                    onClicked: if(root.selected) root.finish(root.selected)
                }
            }
        }
        Silica.Label {
            id: attribution
            width: parent.width-2*Silica.Theme.horizontalPageMargin; x: Silica.Theme.horizontalPageMargin
            font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap; color: Silica.Theme.secondaryColor
            text: qsTr("Open Charge Map and its data contributors. Availability is not guaranteed.")
        }
    }
}
