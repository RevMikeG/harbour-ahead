import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Rectangle {
    id: root
    property var itinerary: ({})
    property bool selected: false
    readonly property var legColors: Fmt.transitLegColors(itinerary.legs || [])
    signal clicked()
    signal goClicked()

    width: parent ? parent.width : 320
    height: col.height + Silica.Theme.paddingMedium * 2
    radius: 0
    color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: root.selected ? 2 * M.dp : 0
        border.color: Silica.Theme.highlightColor
        z: 5
    }

    Column {
        id: col
        x: Silica.Theme.paddingMedium
        y: Silica.Theme.paddingMedium
        width: parent.width - Silica.Theme.paddingMedium * 2
        spacing: Silica.Theme.paddingSmall
        z: 2

        Row {
            width: parent.width
            spacing: Silica.Theme.paddingSmall
            Column {
                width: Math.max(0, parent.width - goButton.width - Silica.Theme.paddingSmall)
                spacing: 2 * M.dp
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    elide: Text.ElideNone
                    font.pixelSize: Silica.Theme.fontSizeLarge
                    text: (root.itinerary.departureText || "") + "  →  " + (root.itinerary.arrivalText || "")
                }
                Silica.Label {
                    visible: !!root.itinerary.departureDate
                    width: parent.width; wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                    text: root.itinerary.departureDate ? Qt.formatDate(new Date(root.itinerary.departureDate+"T12:00:00"),"ddd d MMM") +
                        (root.itinerary.arrivalDate && root.itinerary.arrivalDate!==root.itinerary.departureDate ?
                        " → "+Qt.formatDate(new Date(root.itinerary.arrivalDate+"T12:00:00"),"ddd d MMM") : "") : ""
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    elide: Text.ElideNone
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    color: Silica.Theme.secondaryColor
                    text: Fmt.duration(root.itinerary.duration) + " · "
                          + (root.itinerary.transfers === 1 ? qsTr("1 transfer") : qsTr("%1 transfers").arg(root.itinerary.transfers || 0))
                          + (root.itinerary.walkDuration > 0 ? (" · " + Fmt.duration(root.itinerary.walkDuration) + " " + qsTr("walk")) : "")
                }
            }
            RoundIconButton {
                id: goButton
                iconName: "navigation"
                bg: Silica.Theme.highlightBackgroundColor
                iconColor: Silica.Theme.primaryColor
                onClicked: root.goClicked()
            }
        }

        Flow {
            width: parent.width
            spacing: Silica.Theme.paddingSmall
            Repeater {
                model: root.itinerary.legs || []
                delegate: Row {
                    spacing: 2 * M.dp
                    LineBadge {
                        visible: modelData.type === "transit"
                        label: modelData.lineName || Fmt.transitLabel(modelData.transportMode)
                        iconName: Fmt.transitIcon(modelData.transportMode)
                        lineColor: root.legColors[index] || "#687783"
                        textColor: Fmt.contrastingText(root.legColors[index] || "#687783")
                    }
                    Icon {
                        visible: modelData.type !== "transit"
                        name: "directions_walk"
                        size: 18 * M.dp
                        color: Silica.Theme.secondaryColor
                    }
                    Icon {
                        visible: index < (root.itinerary.legs.length - 1)
                        name: "chevron_right"
                        size: 16 * M.dp
                        color: Silica.Theme.secondaryColor
                    }
                }
            }
        }
    }

    Ripple {
        z: 1
        rippleColor: Qt.rgba(0, 0, 0, 0.05)
        onClicked: root.clicked()
    }
}
