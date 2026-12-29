import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    signal openDetails()
    signal transitPreferencesRequested()
    signal transitTimeRequested()
    signal closed()
    signal editField(string field)
    signal mapRequested()
    signal routePoisRequested()
    signal dismissed()
    property bool preserveJourney: false
    property bool showRoutingPreferences: false
    property real savedScroll: 0
    property alias scrollPosition: flick.contentY
    Component.onDestruction: if (!preserveJourney) dismissed()
    Component.onCompleted: if (savedScroll !== 0) restoreScroll.start()
    Timer {
        id: restoreScroll
        interval: 200
        onTriggered: flick.contentY = Math.max(0, Math.min(root.savedScroll, flick.contentHeight - flick.height))
    }
    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.height + Silica.Theme.paddingLarge
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            flickable: flick
            Silica.MenuItem { text: qsTr("Swap start and destination"); onClicked: TripPlanner.swap() }
            Silica.MenuItem {
                text: root.showRoutingPreferences ? qsTr("Hide routing preferences") : qsTr("Routing preferences")
                visible: TripPlanner.selectedMode === "car" && AppSettings.drivingProvider === "valhalla"
                onClicked: root.showRoutingPreferences = !root.showRoutingPreferences
            }
            Silica.MenuItem { text: qsTr("Travel time"); visible: TripPlanner.selectedMode === "transit"; onClicked: root.transitTimeRequested() }
            Silica.MenuItem { text: qsTr("Transport preferences"); visible: TripPlanner.selectedMode === "transit"; onClicked: root.transitPreferencesRequested() }
        }
        Column {
            id: body
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Your journey") }
            Repeater {
                model: {
                    var points = [{kind:"from",place:TripPlanner.from}]
                    for (var i=0;i<TripPlanner.vias.length;i++) points.push({kind:"via",place:TripPlanner.vias[i],viaIndex:i})
                    points.push({kind:"to",place:TripPlanner.to})
                    return points
                }
                delegate: Silica.ListItem {
                    id: point
                    width: body.width
                    property bool via: modelData.kind === "via"
                    property int stopIndex: via ? modelData.viaIndex : -1
                    contentHeight: Math.max(Silica.Theme.itemSizeMedium, labels.height + 2*Silica.Theme.paddingMedium)
                    onClicked: if (!via) root.editField(modelData.kind)
                    menu: via ? stopMenu : null
                    Component {
                        id: stopMenu
                        Silica.ContextMenu {
                            Silica.MenuItem { text: qsTr("Move up"); enabled: point.stopIndex > 0; onClicked: TripPlanner.moveVia(point.stopIndex,point.stopIndex-1) }
                            Silica.MenuItem { text: qsTr("Move down"); enabled: point.stopIndex+1 < TripPlanner.vias.length; onClicked: TripPlanner.moveVia(point.stopIndex,point.stopIndex+1) }
                            Silica.MenuItem { text: qsTr("Remove"); onClicked: TripPlanner.removeVia(point.stopIndex) }
                        }
                    }
                    Column {
                        id: labels
                        x: Silica.Theme.horizontalPageMargin
                        y: Silica.Theme.paddingMedium
                        width: point.width-2*x
                        Silica.Label { width: parent.width; color: Silica.Theme.secondaryColor; font.pixelSize: Silica.Theme.fontSizeExtraSmall; text: point.via ? qsTr("Via %1").arg(point.stopIndex+1) : modelData.kind === "from" ? qsTr("Start") : qsTr("Destination") }
                        Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: modelData.place.title || qsTr("Choose location") }
                    }
                }
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: TripPlanner.selectedMode === "car" && TripPlanner.vias.length < 5
                text: qsTr("Add via point")
                onClicked: root.editField("via")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                wrapMode: Text.Wrap; color: Silica.Theme.secondaryColor
                visible: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"
                text: qsTr("Provisional route from saved location. Updating when GPS is ready.")
            }
            Column {
                width: body.width
                visible: root.showRoutingPreferences && TripPlanner.selectedMode === "car" && AppSettings.drivingProvider === "valhalla"
                Silica.SectionHeader { text: qsTr("Offline routing preferences") }
                Repeater {
                    model: [
                        {key: "highways", label: qsTr("Prefer fewer motorways and major roads")},
                        {key: "tolls", label: qsTr("Avoid toll roads where possible")},
                        {key: "ferries", label: qsTr("Avoid ferries where possible")},
                        {key: "unpaved", label: qsTr("Avoid unpaved roads")}
                    ]
                    delegate: Silica.TextSwitch {
                        width: body.width
                        text: modelData.label
                        checked: AppSettings.valhallaAvoidances.indexOf(modelData.key) >= 0
                        onClicked: AppSettings.setValhallaAvoidance(modelData.key, checked)
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    wrapMode: Text.WordWrap
                    text: qsTr("Preferences depend on downloaded map data and may not be possible on every journey.")
                }
            }
            Row {
                id: modeRow
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingSmall
                Repeater {
                    model: ["car","transit","pedestrian","bicycle"]
                    delegate: Silica.BackgroundItem {
                        id: modeButton
                        width: (modeRow.width - 3*modeRow.spacing)/4
                        height: Math.max(Silica.Theme.itemSizeLarge, modeContent.height + 2*Silica.Theme.paddingSmall)
                        property bool selected: TripPlanner.selectedMode === modelData
                        onClicked: TripPlanner.selectedMode = modelData
                        Rectangle {
                            anchors.fill: parent
                            radius: Silica.Theme.paddingSmall
                            color: Silica.Theme.highlightBackgroundColor
                            opacity: modeButton.selected ? 0.28 : 0
                        }
                        Column {
                            id: modeContent
                            anchors.centerIn: parent
                            width: parent.width
                            spacing: Silica.Theme.paddingSmall
                            Icon {
                                anchors.horizontalCenter: parent.horizontalCenter
                                name: Fmt.modeIcon(modelData)
                                size: Silica.Theme.iconSizeMedium
                                color: modeButton.selected || modeButton.highlighted ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                            }
                            Silica.Label {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                color: modeButton.selected || modeButton.highlighted ? Silica.Theme.highlightColor : Silica.Theme.secondaryColor
                                text: TripPlanner.status[modelData] === "loading" ? qsTr("…") :
                                      (TripPlanner.results[modelData] || []).length ? Fmt.duration(TripPlanner.results[modelData][0].duration) : Fmt.modeLabel(modelData)
                            }
                        }
                    }
                }
            }
            Silica.BackgroundItem {
                width: parent.width; visible: TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous"
                height: visible ? Silica.Theme.itemSizeMedium : 0
                onClicked: root.transitPreferencesRequested()
                Silica.Label { x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Transport modes") + " · " + (TripPlanner.transitModes.length ? qsTr("Custom") : qsTr("All")); wrapMode: Text.Wrap }
            }
            Silica.BackgroundItem {
                width: parent.width; visible: TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous"
                height: visible ? Silica.Theme.itemSizeMedium : 0
                onClicked: root.transitTimeRequested()
                Silica.Label { x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; anchors.verticalCenter: parent.verticalCenter; wrapMode: Text.Wrap; text: !TripPlanner.transitTimeSet ? qsTr("Leave now") : (TripPlanner.transitArriveBy ? qsTr("Arrive by") : qsTr("Depart at")) + " · " + Qt.formatDateTime(TripPlanner.transitTime,"ddd d MMM · HH:mm") }
            }
            Row {
                width: parent.width-2*Silica.Theme.horizontalPageMargin
                x: Silica.Theme.horizontalPageMargin
                spacing: Silica.Theme.paddingSmall
                visible: TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous" && (TripPlanner.earlierJourneysAvailable || TripPlanner.laterJourneysAvailable || TripPlanner.browsingJourneys)
                Silica.Button { width: (parent.width-2*parent.spacing)/3; text: qsTr("Earlier"); enabled: TripPlanner.earlierJourneysAvailable && TripPlanner.status.transit !== "loading"; onClicked: TripPlanner.earlierJourneys() }
                Silica.Button { width: (parent.width-2*parent.spacing)/3; text: qsTr("Original"); enabled: TripPlanner.browsingJourneys && TripPlanner.status.transit !== "loading"; onClicked: TripPlanner.originalJourneys() }
                Silica.Button { width: (parent.width-2*parent.spacing)/3; text: qsTr("Later"); enabled: TripPlanner.laterJourneysAvailable && TripPlanner.status.transit !== "loading"; onClicked: TripPlanner.laterJourneys() }
            }
            Repeater {
                model: TripPlanner.selectedMode === "car" ? TripPlanner.tollCountries : []
                delegate: Silica.TextSwitch {
                    width: body.width
                    text: qsTr("Avoid tolls in %1").arg(Fmt.countryName(modelData.code))
                    checked: modelData.avoid
                    onClicked: TripPlanner.setAvoidToll(modelData.code,checked)
                }
            }
            Silica.Label {
                property var countries: ((TripPlanner.results[TripPlanner.selectedMode] || [])[0] || {}).tollsNotAvoided || []
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; wrapMode: Text.Wrap
                visible: TripPlanner.selectedMode === "car" && countries.length > 0
                text: qsTr("Couldn't avoid all tolls in %1.").arg(countries.map(function(c){return Fmt.countryName(c)}).join(", "))
                color: Silica.Theme.highlightColor
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; wrapMode: Text.Wrap
                visible: TripPlanner.status[TripPlanner.selectedMode] !== "ok"
                text: TripPlanner.status[TripPlanner.selectedMode] === "loading" ? qsTr("Planning…") : TripPlanner.errors[TripPlanner.selectedMode] || qsTr("No routes found.")
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: TripPlanner.status[TripPlanner.selectedMode] === "error" || TripPlanner.status[TripPlanner.selectedMode] === "empty"
                text: qsTr("Retry"); onClicked: TripPlanner.retrySelected()
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: TripPlanner.selectedMode === "car" && TripPlanner.selected.provider === "valhalla"
                    && TripPlanner.status.car === "ok"
                text: qsTr("Places along route")
                onClicked: root.routePoisRequested()
            }
            Repeater {
                model: TripPlanner.status[TripPlanner.selectedMode] === "ok" ? TripPlanner.results[TripPlanner.selectedMode] || [] : []
                delegate: Column {
                    id: result
                    width: body.width
                    property int routeIndex: index
                    property var routeData: modelData
                    Loader {
                        id: routeLoader
                        width: parent.width
                        height: item ? item.implicitHeight : 0
                        sourceComponent: TripPlanner.selectedMode === "transit" ? transitCard : roadCard
                    }
                    Binding { target: routeLoader.item; property: "itinerary"; value: result.routeData; when: routeLoader.status === Loader.Ready }
                    Binding { target: routeLoader.item; property: "selected"; value: result.routeIndex === TripPlanner.selectedIndex; when: routeLoader.status === Loader.Ready }
                    Connections {
                        target: routeLoader.item
                        ignoreUnknownSignals: true
                        onClicked: {
                            TripPlanner.selectedIndex = result.routeIndex
                            root.mapRequested()
                        }
                        onGoClicked: {
                            TripPlanner.selectedIndex = result.routeIndex
                            root.openDetails()
                        }
                    }
                }
            }
        }
    }
    Component { id: roadCard; RouteCard {} }
    Component { id: transitCard; TransitRouteCard {} }
}
