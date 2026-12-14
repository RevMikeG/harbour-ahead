import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal startNavigation()
    signal previewRequested()

    readonly property var itinerary: TripPlanner.selected
    property var expandedMap: ({})
    readonly property var legColors: Fmt.transitLegColors(itinerary.legs || [])

    function toggleExpand(i) {
        var m = {}
        for (var k in expandedMap) m[k] = expandedMap[k]
        m[i] = !m[i]
        expandedMap = m
    }

    function delayColor(delay) {
        if (delay === undefined || delay === null || delay < 0) return Silica.Theme.primaryColor
        return Fmt.isLate(delay) ? M.bad : M.good
    }

    Rectangle { anchors.fill: parent; color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"; MouseArea { anchors.fill: parent } }

    Column {
        anchors.fill: parent

        Item { width: 1; height: M.topInset }

        Item {
            width: parent.width
            id: summary
            height: Math.max(108 * M.dp, summaryLabels.height + 2*Silica.Theme.paddingMedium)
            RoundIconButton {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: Silica.Theme.paddingMedium
                iconName: "arrow_back"
                elevation: 0
                bg: "transparent"
                iconColor: Silica.Theme.primaryColor
                onClicked: root.closed()
            }
            Column {
                id: summaryLabels
                width: Math.max(0, parent.width - 2*Silica.Theme.itemSizeSmall)
                anchors.centerIn: parent
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeLarge
                    text: (root.itinerary.departureText || "") + "  →  " + (root.itinerary.arrivalText || "")
                }
                Silica.Label {
                    visible: !!root.itinerary.departureDate
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                    text: root.itinerary.departureDate ? Qt.formatDate(new Date(root.itinerary.departureDate+"T12:00:00"),"ddd d MMM") +
                        (root.itinerary.arrivalDate && root.itinerary.arrivalDate!==root.itinerary.departureDate ?
                        " → "+Qt.formatDate(new Date(root.itinerary.arrivalDate+"T12:00:00"),"ddd d MMM") : "") : ""
                }
                Silica.Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    color: Silica.Theme.secondaryColor
                    text: Fmt.duration(root.itinerary.duration) + " · "
                          + (root.itinerary.transfers === 1 ? qsTr("1 transfer") : qsTr("%1 transfers").arg(root.itinerary.transfers || 0))
                }
            }
        }
        Divider { width: parent.width }

        Silica.SilicaFlickable {
            width: parent.width
            height: Math.max(0, parent.height - summary.height - footer.height - M.topInset - 1)
            clip: true
            Silica.VerticalScrollDecorator {}
            contentHeight: timeline.y + timeline.height + Silica.Theme.paddingLarge

            Column {
                id: timeline
                x: Silica.Theme.horizontalPageMargin
                y: Silica.Theme.paddingMedium
                width: parent.width - Silica.Theme.horizontalPageMargin * 2

                Repeater {
                    model: root.itinerary.legs || []
                    delegate: Column {
                        id: legItem
                        readonly property color routeColor: root.legColors[index] || "#687783"
                        readonly property string routeHex: root.legColors[index] || "#687783"
                        width: timeline.width
                        spacing: Silica.Theme.paddingSmall

                        Row {
                            width: parent.width
                            spacing: Silica.Theme.paddingMedium
                            Rectangle {
                                width: 10 * M.dp; height: 10 * M.dp; radius: 5 * M.dp
                                color: legItem.routeColor
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Silica.Label {
                                text: modelData.from.timeText || ""
                                font.pixelSize: Silica.Theme.fontSizeSmall
                                color: root.delayColor(modelData.from.delay)
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Silica.Label {
                                text: modelData.from.name || ""
                                font.pixelSize: Silica.Theme.fontSizeSmall
                                color: Silica.Theme.secondaryColor
                                wrapMode: Text.Wrap
                                width: Math.max(0, parent.width - 100 * M.dp)
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Silica.Theme.paddingMedium
                            Rectangle {
                                width: 2 * M.dp
                                height: Math.max(32 * M.dp, segCol.height)
                                color: legItem.routeColor
                            }
                            Column {
                                id: segCol
                                width: parent.width - 20 * M.dp
                                spacing: Silica.Theme.paddingSmall

                                Item { width: 1; height: Silica.Theme.paddingSmall }

                                Flow {
                                    width: parent.width
                                    spacing: Silica.Theme.paddingSmall
                                    LineBadge {
                                        visible: modelData.type === "transit"
                                        label: modelData.lineName || Fmt.transitLabel(modelData.transportMode)
                                        iconName: Fmt.transitIcon(modelData.transportMode)
                                        lineColor: legItem.routeColor
                                        textColor: Fmt.contrastingText(legItem.routeHex)
                                    }
                                    Silica.Label {
                                        visible: modelData.type === "transit" && (modelData.headsign || "").length > 0
                                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                        color: Silica.Theme.secondaryColor
                                        width: Math.min(implicitWidth, segCol.width)
                                        wrapMode: Text.Wrap
                                        text: qsTr("→ %1").arg(modelData.headsign)
                                    }
                                    Icon { visible: modelData.type !== "transit"; name: "directions_walk"; size: 18 * M.dp; color: Silica.Theme.secondaryColor }
                                    Silica.Label {
                                        visible: modelData.type !== "transit"
                                        font.pixelSize: Silica.Theme.fontSizeSmall
                                        color: Silica.Theme.secondaryColor
                                        text: qsTr("Walk %1").arg(Fmt.duration(modelData.duration))
                                    }
                                }

                                Silica.Label {
                                    visible: modelData.type === "transit" && (modelData.agency || "").length > 0
                                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                    color: Silica.Theme.secondaryColor
                                    width: parent.width
                                    wrapMode: Text.Wrap
                                    text: modelData.agency || ""
                                }

                                Silica.Label {
                                    visible: root.itinerary.provider === "transitous" && modelData.type === "transit"
                                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                    color: Silica.Theme.secondaryColor
                                    width: parent.width
                                    wrapMode: Text.Wrap
                                    text: (modelData.realTime ? qsTr("Real-time at search") : qsTr("Scheduled"))
                                          + (modelData.from.platform ? " · " + qsTr("Platform %1").arg(modelData.from.platform) : "")
                                }

                                Item {
                                    // A MouseArea can't anchors.fill a Row/Column directly: the positioner's
                                    // implicit height depends on its children's heights, and an anchored
                                    // child's height depends right back on the positioner's - the resulting
                                    // circular binding is what was undersizing this row (and everything
                                    // below it in segCol). Sizing this wrapper Item from stopsRow explicitly
                                    // breaks that cycle.
                                    visible: modelData.type === "transit" && (modelData.stops || []).length > 0
                                    width: stopsRow.width
                                    height: stopsRow.height

                                    Row {
                                        id: stopsRow
                                        spacing: 2 * M.dp
                                        Icon {
                                            name: root.expandedMap[index] ? "expand_less" : "expand_more"
                                            size: 16 * M.dp
                                            color: Silica.Theme.highlightColor
                                        }
                                        Silica.Label {
                                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                                            color: Silica.Theme.highlightColor
                                            text: root.expandedMap[index] ? qsTr("Hide stops") : qsTr("%1 stops").arg((modelData.stops || []).length)
                                        }
                                    }

                                    MouseArea { anchors.fill: parent; onClicked: root.toggleExpand(index) }
                                }

                                Column {
                                    visible: root.expandedMap[index] === true
                                    width: parent.width
                                    spacing: 2 * M.dp
                                    Repeater {
                                        model: modelData.stops || []
                                        delegate: Row {
                                            width: segCol.width
                                            spacing: Silica.Theme.paddingSmall
                                            Silica.Label { id: stopTime; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor; text: modelData.timeText || "" }
                                            Silica.Label { width: Math.max(0, parent.width - stopTime.width - parent.spacing); wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor; text: modelData.name || "" }
                                        }
                                    }
                                }
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Silica.Theme.paddingMedium
                            visible: index === ((root.itinerary.legs || []).length - 1)
                            Rectangle {
                                width: 10 * M.dp; height: 10 * M.dp; radius: 5 * M.dp
                                color: M.bad
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Silica.Label {
                                text: modelData.to.timeText || ""
                                font.pixelSize: Silica.Theme.fontSizeSmall
                                color: root.delayColor(modelData.to.delay)
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Silica.Label {
                                text: modelData.to.name || ""
                                font.pixelSize: Silica.Theme.fontSizeSmall
                                color: Silica.Theme.secondaryColor
                                wrapMode: Text.Wrap
                                width: Math.max(0, parent.width - 100 * M.dp)
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }

                Item { width: 1; height: Silica.Theme.horizontalPageMargin }

                Repeater {
                    model: root.itinerary.attributions || []
                    delegate: Silica.Label {
                        width: timeline.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        color: Silica.Theme.secondaryColor
                        text: modelData.text || ""
                    }
                }
            }
        }

        Item {
            width: parent.width
            id: footer
            height: footerButtons.height + 2*Silica.Theme.paddingSmall
            Column {
                id: footerButtons
                anchors.centerIn: parent
                spacing: Silica.Theme.paddingMedium
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("View on map")
                    enabled: (root.itinerary.coordinates || []).length >= 2
                    onClicked: root.previewRequested()
                }
                Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                readonly property bool provisional: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"
                text: root.itinerary.previewOnly ? qsTr("Preview only") : provisional ? qsTr("Waiting for GPS") : qsTr("Start navigation")
                enabled: !provisional && !root.itinerary.previewOnly
                onClicked: root.startNavigation()
                }
            }
        }
    }
}
