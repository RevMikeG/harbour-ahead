import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../components"

Item {
    id: root

    // This screen stays in the map-connected stack until native page-stack
    // integration. Its surface must obscure the map beneath the consent gate.
    Rectangle {
        anchors.fill: parent
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }

    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: Math.max(height, body.height + Silica.Theme.paddingLarge)
        flickableDirection: Flickable.VerticalFlick
        Silica.VerticalScrollDecorator {}

        Column {
            id: body
            width: flick.width
            spacing: Silica.Theme.paddingLarge

            Silica.PageHeader { title: qsTr("Welcome to Ahead") }
            Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: "directions"
                size: Silica.Theme.iconSizeExtraLarge
                color: Silica.Theme.highlightColor
            }

            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                text: qsTr("Ahead uses OpenFreeMap and optional HERE and TomTom services. HERE's terms and privacy policy apply when using your HERE key; TomTom's terms apply when using your TomTom key.")
            }

            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2*Silica.Theme.horizontalPageMargin
                text: qsTr("HERE Terms")
                onClicked: Qt.openUrlExternally("https://legal.here.com/en-gb/terms")
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2*Silica.Theme.horizontalPageMargin
                text: qsTr("Privacy Policy")
                onClicked: Qt.openUrlExternally("https://legal.here.com/en-gb/privacy")
            }

            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Continue")
                onClicked: AppSettings.termsAccepted = true
            }
        }
    }
}
