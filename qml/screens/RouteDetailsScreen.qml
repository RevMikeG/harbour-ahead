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
    readonly property bool provisional: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"

    // Keep the shared map stack intact until its preview lifecycle is migrated.
    Rectangle {
        anchors.fill: parent
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }

    Silica.SilicaListView {
        id: list
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        clip: true
        model: root.itinerary.actions || []
        Silica.VerticalScrollDecorator {}
        header: Column {
            width: list.width
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader { id: heading; title: qsTr("Your journey") }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "arrow_back"
                    bg: "transparent"
                    iconColor: Silica.Theme.primaryColor
                    elevation: 0
                    onClicked: root.closed()
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeLarge
                text: Fmt.duration(root.itinerary.duration)
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: Silica.Theme.secondaryHighlightColor
                text: Fmt.distance(root.itinerary.length || 0, AppSettings.units) + " · " + qsTr("arrive ") + (root.itinerary.arrivalText || "")
            }
            Silica.Label {
                visible: root.itinerary.mode === "car"
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryHighlightColor
                text: root.itinerary.provider === "tomtom" ? "TomTom" : "HERE"
            }
            Item { width: 1; height: Silica.Theme.paddingLarge }
        }
        delegate: Item {
            width: list.width
            height: Math.max(Silica.Theme.itemSizeMedium, instruction.height + 2*Silica.Theme.paddingMedium)
            Icon {
                id: turn
                anchors.left: parent.left
                anchors.leftMargin: Silica.Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                size: Silica.Theme.iconSizeMedium
                name: Fmt.turnIcon(modelData.action, modelData.direction)
                color: Silica.Theme.primaryColor
            }
            Column {
                id: instruction
                anchors.left: turn.right
                anchors.leftMargin: Silica.Theme.paddingMedium
                anchors.right: parent.right
                anchors.rightMargin: Silica.Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: modelData.instruction || ""
                }
                Silica.Label {
                    width: parent.width
                    visible: modelData.length > 0
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryHighlightColor
                    text: modelData.length > 0 ? Fmt.distance(modelData.length, AppSettings.units) : ""
                }
            }
        }
    }
    Column {
        id: footer
        anchors.bottom: parent.bottom
        width: parent.width
        spacing: Silica.Theme.paddingSmall
        Silica.Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("View on map")
            enabled: (root.itinerary.coordinates || []).length >= 2
            onClicked: root.previewRequested()
        }
        Silica.Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.provisional ? qsTr("Waiting for GPS") : qsTr("Start navigation")
            enabled: !root.provisional
            onClicked: root.startNavigation()
        }
        Item { width: 1; height: Silica.Theme.paddingMedium }
    }
}
