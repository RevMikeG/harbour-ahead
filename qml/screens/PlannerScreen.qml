import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal openDetails()
    signal transitPreferencesRequested()
    signal transitTimeRequested()
    signal closed()
    signal editField(string field)
    // The expanded card's map window, in window coordinates. AppRoot frames
    // the (shared, full-screen) map so the route fits inside it.
    signal previewFrame(real x, real y, real w, real h)

    // Index of the card showing its route map, or -1.
    property int previewIndex: -1
    property Item holeItem: null
    // False in wide windows: the route is then shown on the big map beside
    // the list instead of in a map window inside the card.
    property bool inlineMap: true
    // Opaque surfaces are necessary around the shared map preview hole.
    readonly property color pageSurface: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"

    function emitFrame() {
        if (previewIndex < 0)
            return
        if (!inlineMap) {
            previewFrame(0, 0, 0, 0)
            return
        }
        if (!holeItem || holeItem.height < 40)
            return
        var p = holeItem.mapToItem(null, 0, 0)
        var viewport = routeList.mapToItem(null, 0, 0)
        var top = Math.max(p.y, viewport.y)
        var bottom = Math.min(p.y + holeItem.height, viewport.y + routeList.height)
        if (bottom - top < 40) return
        previewFrame(p.x, top, holeItem.width, bottom - top)
    }

    Timer { id: frameTimer; interval: 320; onTriggered: root.emitFrame() }
    onPreviewIndexChanged: frameTimer.restart()
    onHoleItemChanged: frameTimer.restart()
    onInlineMapChanged: frameTimer.restart()

    Connections {
        target: TripPlanner
        onSelectionChanged: root.previewIndex = -1
        onResultsChanged: root.previewIndex = -1
    }

    Component.onCompleted: if (AppTools.devScreen === "plannerpreview") previewIndex = 0

    // Single viewport for the journey editor, mode controls and route cards.
    // Each opaque section paints itself; do not place a solid backdrop behind
    // the full content because expanded route cards expose the shared map.
    Silica.SilicaFlickable {
        id: routeList
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.height + filler.height
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.PullDownMenu {
            flickable: routeList
            Silica.MenuItem { text: qsTr("Swap start and destination"); onClicked: TripPlanner.swap() }
            Silica.MenuItem { text: qsTr("Travel time"); visible: TripPlanner.selectedMode === "transit"; onClicked: root.transitTimeRequested() }
            Silica.MenuItem { text: qsTr("Transport preferences"); visible: TripPlanner.selectedMode === "transit"; onClicked: root.transitPreferencesRequested() }
        }
        Silica.VerticalScrollDecorator {}
        onMovementEnded: root.emitFrame()
        onContentYChanged: frameTimer.restart()
        onHeightChanged: frameTimer.restart()
        onWidthChanged: frameTimer.restart()

        Column {
            id: contentColumn
            width: routeList.width

            Item {
                width: routeList.width
                height: header.height
                Rectangle { anchors.fill: parent; color: root.pageSurface }
                Column {
                    id: header
                    width: routeList.width

                    Item { width: 1; height: M.topInset }

                    // The journey editor scrolls with all route results.
                    Item {
                        width: parent.width
                        height: journeyCard.height + 2 * Silica.Theme.paddingSmall
                            Rectangle {
                                id: journeyCard
                                x: Silica.Theme.horizontalPageMargin
                                y: Silica.Theme.paddingSmall
                                width: Math.max(0, parent.width - 2 * Silica.Theme.horizontalPageMargin)
                                height: journeyColumn.height + 2 * Silica.Theme.paddingSmall
                                radius: 0
                                color: root.pageSurface
                                border.width: 0

                                Column {
                                    id: journeyColumn
                                    x: Silica.Theme.paddingSmall
                                    y: Silica.Theme.paddingSmall
                                    width: Math.max(0, journeyCard.width - 2 * Silica.Theme.paddingSmall)

                                    Item {
                                        width: parent.width
                                        height: Silica.Theme.itemSizeSmall
                                        RoundIconButton {
                                            id: back
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: Silica.Theme.itemSizeSmall
                                            height: width
                                            iconName: "arrow_back"
                                            elevation: 0
                                            bg: root.pageSurface
                                                    iconColor: Silica.Theme.primaryColor
                                            onClicked: root.closed()
                                        }
                                        Silica.Label {
                                            anchors.left: back.right
                                            anchors.right: swap.left
                                            anchors.margins: Silica.Theme.paddingSmall
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Your journey")
                                            font.pixelSize: Silica.Theme.fontSizeMedium
                                        }
                                        RoundIconButton {
                                            id: swap
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: Silica.Theme.itemSizeSmall
                                            height: width
                                            iconName: "swap_vert"
                                            elevation: 0
                                            bg: root.pageSurface
                                                    iconColor: Silica.Theme.primaryColor
                                            onClicked: TripPlanner.swap()
                                        }
                                    }

                                    Repeater {
                                        model: {
                                            var points = [{kind: "from", place: TripPlanner.from}]
                                            for (var i = 0; i < TripPlanner.vias.length; ++i)
                                                points.push({kind: "via", place: TripPlanner.vias[i], viaIndex: i})
                                            points.push({kind: "to", place: TripPlanner.to})
                                            return points
                                        }
                                        delegate: Item {
                                            id: pointRow
                                            width: journeyColumn.width
                                            height: Math.max(Silica.Theme.itemSizeMedium, placeText.height + 2 * Silica.Theme.paddingSmall)
                                            readonly property bool via: modelData.kind === "via"
                                            readonly property bool first: modelData.kind === "from"
                                            readonly property bool last: modelData.kind === "to"
                                            readonly property int stopIndex: via ? modelData.viaIndex : -1

                                            Rectangle {
                                                x: 15 * M.dp
                                                width: Math.max(1, 2 * M.dp)
                                                y: pointRow.first ? parent.height / 2 : 0
                                                height: pointRow.first || pointRow.last ? parent.height / 2 : parent.height
                                                color: Silica.Theme.secondaryColor
                                            }
                                            Rectangle {
                                                x: 4 * M.dp
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: 24 * M.dp
                                                height: width
                                                radius: width / 2
                                                color: pointRow.first ? M.location : pointRow.last ? M.bad : M.primary
                                                Icon {
                                                    anchors.centerIn: parent
                                                    visible: !pointRow.via
                                                    name: pointRow.first ? "my_location" : "place"
                                                    size: 15 * M.dp
                                                    color: "white"
                                                }
                                                Silica.Label {
                                                    anchors.centerIn: parent
                                                    visible: pointRow.via
                                                    text: String(pointRow.stopIndex + 1)
                                                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                                    color: "white"
                                                }
                                            }

                                            Column {
                                                id: placeText
                                                anchors.left: parent.left
                                                anchors.leftMargin: 38 * M.dp
                                                anchors.right: pointRow.via ? actions.left : editArrow.left
                                                anchors.rightMargin: Silica.Theme.paddingSmall
                                                anchors.verticalCenter: parent.verticalCenter
                                                Silica.Label {
                                                    width: parent.width
                                                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                                    color: Silica.Theme.secondaryColor
                                                    text: pointRow.first ? qsTr("Start") : pointRow.last ? qsTr("Destination") : qsTr("Via %1").arg(pointRow.stopIndex + 1)
                                                }
                                                Silica.Label {
                                                    width: parent.width
                                                    wrapMode: Text.Wrap
                                                    text: modelData.place.title || (pointRow.first ? qsTr("Your location") : pointRow.last ? qsTr("Choose destination") : qsTr("Intermediate stop"))
                                                }
                                            }
                                            Icon {
                                                id: editArrow
                                                anchors.right: parent.right
                                                anchors.rightMargin: Silica.Theme.paddingSmall
                                                anchors.verticalCenter: parent.verticalCenter
                                                visible: !pointRow.via
                                                name: "chevron_right"
                                                size: 20 * M.dp
                                                color: Silica.Theme.secondaryColor
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                enabled: !pointRow.via
                                                onClicked: root.editField(modelData.kind)
                                            }
                                            Row {
                                                id: actions
                                                anchors.right: parent.right
                                                anchors.verticalCenter: parent.verticalCenter
                                                visible: pointRow.via
                                                spacing: 0
                                                RoundIconButton {
                                                    width: Silica.Theme.itemSizeSmall; height: width
                                                    elevation: 0; bg: root.pageSurface
                                                    iconColor: Silica.Theme.primaryColor
                                                    iconName: "expand_less"
                                                    enabled: pointRow.stopIndex > 0
                                                    opacity: enabled ? 1 : 0.3
                                                    onClicked: TripPlanner.moveVia(pointRow.stopIndex, pointRow.stopIndex - 1)
                                                }
                                                RoundIconButton {
                                                    width: Silica.Theme.itemSizeSmall; height: width
                                                    elevation: 0; bg: root.pageSurface
                                                    iconColor: Silica.Theme.primaryColor
                                                    iconName: "expand_more"
                                                    enabled: pointRow.stopIndex + 1 < TripPlanner.vias.length
                                                    opacity: enabled ? 1 : 0.3
                                                    onClicked: TripPlanner.moveVia(pointRow.stopIndex, pointRow.stopIndex + 1)
                                                }
                                                RoundIconButton {
                                                    width: Silica.Theme.itemSizeSmall; height: width
                                                    elevation: 0; bg: root.pageSurface
                                                    iconColor: Silica.Theme.primaryColor
                                                    iconName: "close"
                                                    onClicked: TripPlanner.removeVia(pointRow.stopIndex)
                                                }
                                            }
                                        }
                                    }
                                    Item {
                                        width: parent.width
                                        height: visible ? 44 * M.dp : 0
                                        visible: TripPlanner.selectedMode === "car" && TripPlanner.vias.length < 5
                                        TextButton {
                                            anchors.centerIn: parent
                                            text: "+ " + qsTr("Add via point")
                                            onClicked: root.editField("via")
                                        }
                                    }
                                }
                            }
                    }

                    Silica.Label {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: Silica.Theme.secondaryColor
                        visible: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"
                        text: qsTr("Provisional route from saved location. Updating when GPS is ready.")
                    }

                    ModeTabs {
                        width: parent.width
                        selectedMode: TripPlanner.selectedMode
                        results: TripPlanner.results
                        status: TripPlanner.status
                        onModeSelected: TripPlanner.selectedMode = mode
                    }
                    Item {
                        width:parent.width
                        visible:TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous"
                        height:visible ? 44*M.dp : 0
                        ListRow {
                            anchors.fill:parent
                            title:qsTr("Transport modes")
                            trailingText:TripPlanner.transitModes.length ? qsTr("Custom") : qsTr("All")
                            showChevron:true
                            onClicked:root.transitPreferencesRequested()
                        }
                    }
                    Item {
                        width:parent.width
                        visible:TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous"
                        height:visible ? 64*M.dp : 0
                        ListRow {
                            anchors.fill:parent
                            title:!TripPlanner.transitTimeSet ? qsTr("Leave now") : TripPlanner.transitArriveBy ? qsTr("Arrive by") : qsTr("Depart at")
                            subtitle:TripPlanner.transitTimeSet ? Qt.formatDateTime(TripPlanner.transitTime,"ddd d MMM · HH:mm") : qsTr("Journey time")
                            showChevron:true
                            onClicked:root.transitTimeRequested()
                        }
                    }
                    Item {
                        width: parent.width
                        visible: TripPlanner.selectedMode === "transit" && AppSettings.transitProvider === "transitous" &&
                                 (TripPlanner.earlierJourneysAvailable || TripPlanner.laterJourneysAvailable || TripPlanner.browsingJourneys)
                        height: visible ? 44*M.dp : 0
                        Row {
                            anchors.centerIn: parent
                            spacing: Silica.Theme.paddingSmall
                            TextButton {
                                text: qsTr("Earlier")
                                enabled: TripPlanner.earlierJourneysAvailable && TripPlanner.status.transit !== "loading"
                                onClicked: TripPlanner.earlierJourneys()
                            }
                            TextButton {
                                text: qsTr("Original")
                                enabled: TripPlanner.browsingJourneys && TripPlanner.status.transit !== "loading"
                                onClicked: TripPlanner.originalJourneys()
                            }
                            TextButton {
                                text: qsTr("Later")
                                enabled: TripPlanner.laterJourneysAvailable && TripPlanner.status.transit !== "loading"
                                onClicked: TripPlanner.laterJourneys()
                            }
                        }
                    }
                    Divider { width: parent.width }
                }


            }

            Item {
                id: listArea
                width: routeList.width
                height: resultContent.height
                readonly property var list_: TripPlanner.results[TripPlanner.selectedMode] || []
                readonly property string status_: TripPlanner.status[TripPlanner.selectedMode] || ""

                Column {
                    id: resultContent
                    width: routeList.width
                    // Which countries' toll roads to avoid (car routes only).
                    Item {
                        id: tollCard
                        width: routeList.width
                        visible: TripPlanner.selectedMode === "car" && TripPlanner.tollCountries.length > 0
                        height: visible ? tollColumn.height + Silica.Theme.paddingSmall * 2 : 0
                        readonly property var notAvoided: (listArea.list_[0] || {}).tollsNotAvoided || []

                        Rectangle { anchors.fill: parent; color: root.pageSurface }

                        Column {
                            id: tollColumn
                            x: Silica.Theme.horizontalPageMargin
                            y: Silica.Theme.paddingSmall
                            width: parent.width - Silica.Theme.horizontalPageMargin * 2

                            Silica.Label { font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor; text: qsTr("Toll roads on this route") }

                            Repeater {
                                model: TripPlanner.tollCountries
                                delegate: Item {
                                    width: tollColumn.width
                                    height: 44 * M.dp
                                    Silica.Label {
                                        anchors.left: parent.left
                                        anchors.right: tollSwitch.left
                                        anchors.rightMargin: Silica.Theme.paddingSmall
                                        anchors.verticalCenter: parent.verticalCenter
                                        elide: Text.ElideRight
                                        text: qsTr("Avoid tolls in %1").arg(Fmt.countryName(modelData.code))
                                    }
                                    SwitchM {
                                        id: tollSwitch
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        checked: modelData.avoid
                                        onToggled: TripPlanner.setAvoidToll(modelData.code, checked)
                                    }
                                }
                            }

                            Silica.Label {
                                visible: tollCard.notAvoided.length > 0
                                width: parent.width
                                wrapMode: Text.WordWrap
                                color: M.bad
                                text: {
                                    var names = []
                                    for (var i = 0; i < tollCard.notAvoided.length; i++)
                                        names.push(Fmt.countryName(tollCard.notAvoided[i]))
                                    return qsTr("Couldn't avoid all tolls in %1.").arg(names.join(", "))
                                }
                            }
                        }
                    }


                    Item {
                        width: routeList.width
                        visible: listArea.status_ !== "ok"
                        height: visible ? statusColumn.height + 2 * Silica.Theme.paddingLarge : 0
                        Rectangle { anchors.fill: parent; color: root.pageSurface }
                        Column {
                            id: statusColumn
                            width: routeList.width
                            y: Silica.Theme.paddingLarge
                            Column {
                                visible: listArea.status_ === "loading"
                                x: Silica.Theme.horizontalPageMargin
                                width: Math.max(0, routeList.width - 2*x)
                                spacing: Silica.Theme.paddingSmall
                                Silica.Label { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Planning…"); color: Silica.Theme.secondaryColor }
                            }

                            Column {
                                visible: listArea.status_ === "error" || listArea.status_ === "empty"
                                x: Silica.Theme.horizontalPageMargin
                                width: Math.max(0, routeList.width - 2*x)
                                spacing: Silica.Theme.paddingSmall
                                Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "error"; size: 32 * M.dp; color: Silica.Theme.secondaryColor }
                                Silica.Label {
                                    width: parent.width
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.WordWrap
                                    color: Silica.Theme.secondaryColor
                                    text: listArea.status_ === "error" ? (TripPlanner.errors[TripPlanner.selectedMode] || qsTr("Couldn't plan this route."))
                                                                      : qsTr("No routes found.")
                                }
                                Silica.Button {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("Retry")
                                    onClicked: TripPlanner.retrySelected()
                                }
                            }


                        }
                    }
                    Column {
                        id: rows
                        width: routeList.width
                        visible: listArea.status_ === "ok"

                        Repeater {
                            model: listArea.list_
                            delegate: Item {
                                id: delegateRoot
                                readonly property bool expanded: root.previewIndex === index
                                property real prog: expanded ? 1 : 0
                                Behavior on prog { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
                                readonly property real mapH: root.inlineMap ? 240 * M.dp : 0

                                width: rows.width
                                height: Silica.Theme.horizontalPageMargin + (cardLoader.item ? cardLoader.item.height : 0) + (mapH + Silica.Theme.horizontalPageMargin) * prog + Silica.Theme.horizontalPageMargin

                                // Background everywhere except the map window (hole).
                                Rectangle { x: 0; y: 0; width: parent.width; height: hole.y; color: root.pageSurface }
                                Rectangle { x: 0; y: hole.y; width: hole.x; height: hole.height; color: root.pageSurface }
                                Rectangle { x: hole.x + hole.width; y: hole.y; width: parent.width - x; height: hole.height; color: root.pageSurface }
                                Rectangle { x: 0; y: hole.y + hole.height; width: parent.width; height: parent.height - y; color: root.pageSurface }

                                Loader {
                                    id: cardLoader
                                    x: Silica.Theme.horizontalPageMargin
                                    y: Silica.Theme.horizontalPageMargin
                                    width: parent.width - Silica.Theme.horizontalPageMargin * 2
                                    sourceComponent: TripPlanner.selectedMode === "transit" ? transitCardComp : routeCardComp
                                    onLoaded: {
                                        item.itinerary = modelData
                                        item.selected = (index === TripPlanner.selectedIndex)
                                    }
                                }

                                // The map shows through here (see previewFrame).
                                Item {
                                    id: hole
                                    x: Silica.Theme.horizontalPageMargin
                                    y: Silica.Theme.horizontalPageMargin + (cardLoader.item ? cardLoader.item.height : 0) + Silica.Theme.horizontalPageMargin
                                    width: parent.width - Silica.Theme.horizontalPageMargin * 2
                                    height: delegateRoot.mapH * delegateRoot.prog
                                    visible: delegateRoot.prog > 0.01 && root.inlineMap
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: M.radiusCard
                                        color: "transparent"
                                        border.width: 2 * M.dp
                                        border.color: M.primary
                                    }
                                }

                                Binding { target: root; property: "holeItem"; value: hole; when: delegateRoot.expanded }

                                Connections {
                                    target: TripPlanner
                                    onSelectionChanged: if (cardLoader.item) cardLoader.item.selected = (index === TripPlanner.selectedIndex)
                                }

                                Connections {
                                    target: cardLoader.item
                                    ignoreUnknownSignals: true
                                    onClicked: {
                                        if (index === TripPlanner.selectedIndex)
                                            root.previewIndex = delegateRoot.expanded ? -1 : index
                                        else {
                                            TripPlanner.selectedIndex = index
                                            root.previewIndex = index
                                        }
                                    }
                                    onGoClicked: root.openDetails()
                                }
                            }
                        }
                    }


                }
            }
        }

        Rectangle {
            id: filler
            y: contentColumn.height
            width: routeList.width
            height: Math.max(0, routeList.height - contentColumn.height)
            color: root.pageSurface
        }
    }

    Component {
        id: routeCardComp
        RouteCard {}
    }
    Component {
        id: transitCardComp
        TransitRouteCard {}
    }
}
