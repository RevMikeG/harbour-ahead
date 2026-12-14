import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    property var itinerary: ({})
    property bool selected: false
    readonly property var legColors: Fmt.transitLegColors(itinerary.legs || [])
    signal clicked()
    signal goClicked()

    width: parent ? parent.width : 320
    implicitHeight: col.height + Silica.Theme.paddingMedium * 2
    height: implicitHeight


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
                    color: root.selected ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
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
            Silica.Button {
                id: goButton
                width: parent.width * 0.36
                text: qsTr("Details")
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

    Silica.BackgroundItem {
        anchors.fill: parent
        anchors.rightMargin: goButton.width + 2*Silica.Theme.paddingMedium
        z: 3
        onClicked: root.clicked()
    }
}
