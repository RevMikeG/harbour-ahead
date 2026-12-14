import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

// Car / walk / bike summary card: big duration, traffic delay in orange, distance + arrival.
Rectangle {
    id: root
    property var itinerary: ({})
    property bool selected: false
    signal clicked()
    signal goClicked()

    width: parent ? parent.width : 320
    height: row.height + Silica.Theme.paddingMedium * 2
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

        RoundIconButton {
            id: goButton
            iconName: "navigation"
            bg: Silica.Theme.highlightBackgroundColor
            iconColor: Silica.Theme.primaryColor
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.goClicked()
        }
    }

    Ripple {
        z: 1
        rippleColor: Qt.rgba(0, 0, 0, 0.05)
        onClicked: root.clicked()
    }
}
