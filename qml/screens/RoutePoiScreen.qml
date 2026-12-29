import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    property var routeCoordinates: []
    property bool routeChanged: false
    property int categoryIndex: 0
    readonly property var categories: [
        {key:"amenity_fuel", label:qsTr("Petrol stations")},
        {key:"amenity_parking", label:qsTr("Parking")},
        {key:"amenity_cafe", label:qsTr("Cafés")},
        {key:"amenity_restaurant", label:qsTr("Restaurants")},
        {key:"shop_supermarket", label:qsTr("Supermarkets")},
        {key:"amenity_pharmacy", label:qsTr("Pharmacies")},
        {key:"amenity_charging_station", label:qsTr("EV charging stations (OSM)")},
        {key:"amenity_toilets", label:qsTr("Toilets")},
        {key:"tourism_hotel", label:qsTr("Hotels")},
        {key:"shop_convenience", label:qsTr("Convenience stores")},
        {key:"amenity_pub", label:qsTr("Pubs")},
        {key:"amenity_hospital", label:qsTr("Hospitals")},
        {key:"tourism_attraction", label:qsTr("Attractions")}
    ]
    signal placeChosen(var place)
    function search(start) {
        if (routeChanged) return
        RoutePois.search(routeCoordinates, categories[categoryIndex].key, start)
        results.positionViewAtBeginning()
    }
    function invalidate() {
        if (!routeChanged) {
            routeChanged = true
            RoutePois.cancel()
        }
    }
    Component.onCompleted: search(0)
    Component.onDestruction: RoutePois.cancel()
    Connections {
        target: TripPlanner
        onSelectionChanged: root.invalidate()
        onResultsChanged: root.invalidate()
    }

    Silica.SilicaListView {
        id: results
        anchors.fill: parent
        model: root.routeChanged ? [] : RoutePois.results
        clip: true
        Silica.VerticalScrollDecorator {}
        header: Column {
            width: results.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Along the route") }
            Silica.ComboBox {
                width: parent.width
                enabled: !root.routeChanged
                label: qsTr("Find")
                currentIndex: root.categoryIndex
                menu: Silica.ContextMenu {
                    Repeater {
                        model: root.categories
                        Silica.MenuItem {
                            text: modelData.label
                            onClicked: {
                                root.categoryIndex = index
                                root.search(RoutePois.sectionStart)
                            }
                        }
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !root.routeChanged && RoutePois.routeLength > 0
                wrapMode: Text.Wrap
                text: qsTr("Route section: %1 – %2 of %3")
                    .arg(Fmt.distance(RoutePois.sectionStart,AppSettings.units))
                    .arg(Fmt.distance(RoutePois.sectionEnd,AppSettings.units))
                    .arg(Fmt.distance(RoutePois.routeLength,AppSettings.units))
            }
            Row {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingSmall
                visible: !root.routeChanged && RoutePois.routeLength > 0
                Silica.Button {
                    width: (parent.width-parent.spacing)/2
                    text: qsTr("Previous section")
                    enabled: !RoutePois.busy && RoutePois.sectionStart > 0
                    onClicked: root.search(Math.max(0, RoutePois.sectionStart-48000))
                }
                Silica.Button {
                    width: (parent.width-parent.spacing)/2
                    text: qsTr("Next section")
                    enabled: !RoutePois.busy && RoutePois.sectionEnd < RoutePois.routeLength
                    onClicked: root.search(RoutePois.sectionEnd)
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                font.pixelSize: Silica.Theme.fontSizeSmall
                color: Silica.Theme.secondaryColor
                wrapMode: Text.WordWrap
                visible: !root.routeChanged
                text: qsTr("Searches downloaded places within %1 of the selected route. Distances from the route are straight-line distances, not driving detours. Tap a place for details and journey options.").arg(Fmt.distance(1500,AppSettings.units))
            }
            Silica.BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: !root.routeChanged && RoutePois.busy
                visible: running
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                visible: root.routeChanged || RoutePois.busy || RoutePois.message.length > 0
                text: root.routeChanged ? qsTr("The selected route changed. Return to the planner to search again.")
                    : RoutePois.busy ? qsTr("Searching downloaded places…") : RoutePois.message
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !root.routeChanged && !RoutePois.busy && RoutePois.message.length > 0
                text: qsTr("Search again")
                onClicked: root.search(RoutePois.sectionStart)
            }
        }
        delegate: Silica.BackgroundItem {
            width: results.width
            height: Math.max(Silica.Theme.itemSizeLarge, row.height + 2*Silica.Theme.paddingMedium)
            onClicked: if (!root.routeChanged && !RoutePois.busy) root.placeChosen(modelData)
            Column {
                id: row
                x: Silica.Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    text: modelData.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                }
                Silica.Label {
                    width: parent.width
                    text: qsTr("%1 along route · %2 from route")
                        .arg(Fmt.distance(modelData.routeDistance,AppSettings.units))
                        .arg(Fmt.distance(modelData.offRouteDistance,AppSettings.units))
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    wrapMode: Text.WordWrap
                }
                Silica.Label {
                    width: parent.width
                    visible: text.length > 0
                    text: modelData.address || ""
                    textFormat: Text.PlainText
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
