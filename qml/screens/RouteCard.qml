import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

// Car / walk / bike summary card: big duration, traffic delay in orange, distance + arrival.
Item {
    id: root
    property var itinerary: ({})
    property bool selected: false
    signal clicked()
    signal goClicked()

    width: parent ? parent.width : 320
    implicitHeight: row.height + Silica.Theme.paddingMedium * 2
    height: implicitHeight


    Row {
        id: row
        x: Silica.Theme.paddingMedium
        y: Silica.Theme.paddingMedium
        width: parent.width - Silica.Theme.paddingMedium * 2
        spacing: Silica.Theme.paddingMedium
        z: 2

        Column {
            width: Math.max(0, parent.width - goButton.width - parent.spacing)
            spacing: 2 * M.dp

            // Label the cycling route variant.
            Silica.Label {
                visible: root.itinerary.variant === "short" || root.itinerary.variant === "fast"
                width: parent.width
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.highlightColor
                text: root.itinerary.variant === "short" ? qsTr("Shortest")
                      : root.itinerary.variant === "fast" ? qsTr("Fastest") : ""
            }

            Flow {
                width: parent.width
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    id: durationText
                    width: Math.min(implicitWidth, parent.width)
                    font.pixelSize: Silica.Theme.fontSizeLarge
                    color: root.selected ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                    text: Fmt.duration(root.itinerary.duration)
                }
                Silica.Label {
                    visible: (root.itinerary.trafficDelay || 0) >= 60
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    color: M.traffic
                    width: Math.min(implicitWidth, parent.width)
                    wrapMode: Text.Wrap
                    elide: Text.ElideNone
                    text: qsTr("+%1 min traffic").arg(Math.round((root.itinerary.trafficDelay || 0) / 60))
                }
            }

            Silica.Label {
                width: parent.width
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                font.pixelSize: Silica.Theme.fontSizeSmall
                color: Silica.Theme.secondaryColor
                text: Fmt.distance(root.itinerary.length || 0, AppSettings.units) + " · " + qsTr("arrive ") + (root.itinerary.arrivalText || "")
            }
        }

        Silica.Button {
            id: goButton
            width: parent.width * 0.36
            text: qsTr("Details")
            onClicked: root.goClicked()
        }
    }

    Silica.BackgroundItem {
        anchors.fill: parent
        anchors.rightMargin: goButton.width + 2*Silica.Theme.paddingMedium
        z: 3
        onClicked: root.clicked()
    }
}
