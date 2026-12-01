import QtQuick 2.6
import "../theme"
import "../theme/Fmt.js" as Fmt

// Warning for the stop sign, give-way sign or speed camera ahead
// (RoadAlerts): a drawn road sign, what it is and how far away.
Card {
    id: root
    // "camera"
    property string kind: RoadAlerts.kind
    property int distance: RoadAlerts.distance
    // Speed limit in km/h shown beside a camera, 0 = unknown.
    property int maxspeed: RoadAlerts.maxspeed
    // Sign and distance only, for narrow spaces.
    property bool compact: false
    property real minimumTextSize: 0

    readonly property real s: 46 * M.dp
    readonly property string label: qsTr("Speed camera")
    readonly property int limit: AppSettings.units === "imperial" ? Math.round(maxspeed / 1.609) : maxspeed

    visible: kind === "camera"
    elevation: 2
    width: row.width + M.spacingS * 2
    height: s + M.spacingS * 2

    Row {
        id: row
        anchors.centerIn: parent
        spacing: M.spacingS

        // The road sign itself.
        Item {
            width: root.s
            height: root.s

            // Speed camera: dark square with a camera.
            Rectangle {
                anchors.fill: parent
                visible: root.kind === "camera"
                radius: M.restyled ? 0 : root.s * 0.14
                color: "#1c1c1e"
                Icon {
                    anchors.centerIn: parent
                    name: "photo_camera"
                    size: root.s * 0.6
                    color: "#ffffff"
                }
            }
        }

        // Speed limit roundel for cameras that have one.
        Rectangle {
            visible: root.kind === "camera" && root.maxspeed > 0
            anchors.verticalCenter: parent.verticalCenter
            width: root.s * 0.9
            height: width
            radius: width / 2
            color: "#ffffff"
            border.width: width * 0.14
            border.color: "#d32f2f"
            Text {
                anchors.centerIn: parent
                text: root.limit
                color: "#111111"
                font.family: M.navigationFontFamily
                font.bold: true
                font.pixelSize: parent.width * 0.38
            }
        }

        Column {
            visible: !root.compact
            anchors.verticalCenter: parent.verticalCenter
            MText { font.family: M.navigationFontFamily; variant: "subtitle"; text: root.label }
            MText { font.family: M.navigationFontFamily; variant: "caption"; color: M.inkMuted; text: Fmt.distance(root.distance, AppSettings.units) }
        }
        MText { font.family: M.navigationFontFamily;
            visible: root.compact
            anchors.verticalCenter: parent.verticalCenter
            variant: "subtitle"
            font.pixelSize: Math.max(M.sizeSubtitle, root.minimumTextSize)
            font.bold: root.minimumTextSize > 0
            text: Fmt.distance(root.distance, AppSettings.units)
        }
    }
}
