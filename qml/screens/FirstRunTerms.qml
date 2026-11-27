import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root

    Rectangle { anchors.fill: parent; color: M.bg }

    Column {
        anchors.centerIn: parent
        width: parent.width - M.spacingL * 2
        spacing: M.spacingM

        Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "directions"; size: 44 * M.dp; color: M.primary }

        MText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            variant: "title"
            text: qsTr("Welcome to Ahead")
        }

        MText {
            width: parent.width
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: M.inkMuted
            text: qsTr("Ahead uses OpenFreeMap and optional HERE and TomTom services. HERE's terms and privacy policy apply when using your HERE key; TomTom's terms apply when using your TomTom key.")
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: M.spacingM
            TextButton {
                text: qsTr("HERE Terms")
                onClicked: Qt.openUrlExternally("https://legal.here.com/en-gb/terms")
            }
            TextButton {
                text: qsTr("Privacy Policy")
                onClicked: Qt.openUrlExternally("https://legal.here.com/en-gb/privacy")
            }
        }

        PrimaryButton {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Continue")
            onClicked: AppSettings.termsAccepted = true
        }
    }
}
