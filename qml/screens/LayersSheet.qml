import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root
    signal closed()

    Rectangle { anchors.fill: parent; color: M.bg }

    Column {
        anchors.fill: parent

        Item {
            width: parent.width
            height: 56 * M.dp
            RoundIconButton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: M.spacingM
                iconName: "arrow_back"
                elevation: 0
                onClicked: root.closed()
            }
            MText {
                anchors.centerIn: parent
                variant: "subtitle"
                text: qsTr("Map appearance")
            }
        }
        Divider { width: parent.width }

        Item { width: 1; height: M.spacingM }

        ListRow {
            width: parent.width
            iconName: "traffic"
            title: qsTr("Traffic map overlay")
            showDivider: false
            SwitchM {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.rightMargin: M.spacingM
                checked: AppSettings.traffic
                onToggled: AppSettings.traffic = checked
            }
            onClicked: AppSettings.traffic = !AppSettings.traffic
        }

        ListRow {
            width: parent.width
            iconName: "bolt"
            title: qsTr("EV charging map layer")
            showDivider: false
            SwitchM {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.rightMargin: M.spacingM
                checked: AppSettings.chargingLayer
                onToggled: AppSettings.chargingLayer = checked
            }
            onClicked: AppSettings.chargingLayer = !AppSettings.chargingLayer
        }
        MText {
            x: M.spacingM
            width: parent.width - 2 * M.spacingM
            variant: "caption"
            color: M.inkMuted
            wrapMode: Text.WordWrap
            visible: AppSettings.chargingLayer
            text: AppSettings.chargingApiKey.length === 0 ?
                qsTr("Add your Open Charge Map API key in Settings.") :
                qsTr("Zoom in to see charging stations.")
        }

        Item { width: 1; height: M.spacingM }
        Divider { width: parent.width }

        ListRow {
            width: parent.width
            iconName: "place"
            title: qsTr("Public transport stops")
            showDivider: false
            SwitchM {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.rightMargin: M.spacingM
                checked: AppSettings.transitStopLayer
                onToggled: AppSettings.transitStopLayer = checked
            }
            onClicked: AppSettings.transitStopLayer = !AppSettings.transitStopLayer
        }
        MText {
            x: M.spacingM
            width: parent.width - 2*M.spacingM
            variant: "caption"
            color: M.inkMuted
            wrapMode: Text.WordWrap
            visible: AppSettings.transitStopLayer
            text: qsTr("Zoom in and tap a stop to see departures and arrivals.")
        }
        Divider { width: parent.width }
        MText { x: M.spacingM; variant: "caption"; color: M.inkMuted; text: qsTr("Theme") }
        Row {
            x: M.spacingM
            spacing: M.spacingS
            Chip { iconName: "brightness_auto"; label: qsTr("Auto"); filled: AppSettings.theme === "auto"; onClicked: AppSettings.theme = "auto" }
            Chip { iconName: "light_mode"; label: qsTr("Day"); filled: AppSettings.theme === "light"; onClicked: AppSettings.theme = "light" }
            Chip { iconName: "dark_mode"; label: qsTr("Night"); filled: AppSettings.theme === "dark"; onClicked: AppSettings.theme = "dark" }
        }
    }
}
