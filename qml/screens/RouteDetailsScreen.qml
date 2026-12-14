import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    property real savedScroll: 0
    property alias scrollPosition: list.contentY
    Component.onCompleted: if (savedScroll !== 0) restoreScroll.start()
    Timer { id: restoreScroll; interval: 200; onTriggered: list.contentY = Math.max(list.originY, Math.min(root.savedScroll, list.originY + list.contentHeight - list.height)) }
    signal closed()
    signal startNavigation()
    signal previewRequested()
    readonly property var itinerary: TripPlanner.selected
    readonly property bool provisional: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"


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
            Silica.PageHeader { title: qsTr("Your journey") }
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
