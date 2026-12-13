import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal startNavigation()
    signal previewRequested()

    readonly property var itinerary: TripPlanner.selected

    Rectangle { anchors.fill: parent; color: M.bg }

    Column {
        anchors.fill: parent

        Item { width: 1; height: M.topInset }

        Item {
            width: parent.width
            height: (root.itinerary.mode === "car" ? 110 : 88) * M.dp

            RoundIconButton {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: M.spacingS
                iconName: "arrow_back"
                elevation: 0
                onClicked: root.closed()
            }

            Column {
                anchors.centerIn: parent
                spacing: 2 * M.dp
                MText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    variant: "title"
                    text: Fmt.duration(root.itinerary.duration)
                }
                MText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    variant: "body"
                    color: M.inkMuted
                    text: Fmt.distance(root.itinerary.length || 0, AppSettings.units) + " · " + qsTr("arrive ") + (root.itinerary.arrivalText || "")
                }
                MText {
                    visible: root.itinerary.mode === "car"
                    anchors.horizontalCenter: parent.horizontalCenter
                    variant: "caption"
                    color: M.inkMuted
                    text: root.itinerary.provider === "tomtom" ? "TomTom" : "HERE"
                }
            }
        }
        Divider { width: parent.width }

        ListView {
            width: parent.width
            height: parent.height - (root.itinerary.mode === "car" ? 110 : 88) * M.dp - 112 * M.dp - M.topInset - 1
            clip: true
            model: root.itinerary.actions || []
            delegate: ListRow {
                width: parent.width
                iconName: Fmt.turnIcon(modelData.action, modelData.direction)
                iconBg: M.surfaceVariant
                title: modelData.instruction || ""
                trailingText: modelData.length > 0 ? Fmt.distance(modelData.length, AppSettings.units) : ""
            }
        }

        Item {
            width: parent.width
            height: 112 * M.dp
            Column {
                anchors.centerIn: parent
                spacing: M.spacingS
                TextButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("View on map")
                    enabled: (root.itinerary.coordinates || []).length >= 2
                    onClicked: root.previewRequested()
                }
                PrimaryButton {
                anchors.horizontalCenter: parent.horizontalCenter
                readonly property bool provisional: TripPlanner.from.locationSource === "cached" || TripPlanner.to.locationSource === "cached"
                text: provisional ? qsTr("Waiting for GPS") : qsTr("Start navigation")
                enabled: !provisional
                iconName: "navigation"
                onClicked: root.startNavigation()
                }
            }
        }
    }
}
