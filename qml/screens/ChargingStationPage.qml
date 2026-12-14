import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Item {
    id: root
    property var station: null
    signal closed()
    Rectangle { anchors.fill: parent; color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"; MouseArea { anchors.fill: parent } }
    Item {
        id: header
        y: M.topInset
        width: parent.width; height: 56*M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            iconName: "arrow_back"
            elevation: 0
            bg: "transparent"
            iconColor: Silica.Theme.primaryColor
            onClicked: root.closed()
        }
        Silica.Label {
            anchors.left: back.right; anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            font.pixelSize: Silica.Theme.fontSizeLarge
            text: qsTr("Charging station details")
        }
    }
    Silica.SilicaFlickable {
        Silica.VerticalScrollDecorator {}
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        width: parent.width
        contentWidth: width
        contentHeight: body.height+2*Silica.Theme.horizontalPageMargin
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: body
            x: Silica.Theme.horizontalPageMargin; y: Silica.Theme.horizontalPageMargin
            width: parent.width-2*Silica.Theme.horizontalPageMargin
            spacing: Silica.Theme.paddingSmall
            Silica.Label {
                width: parent.width; font.pixelSize: Silica.Theme.fontSizeLarge; wrapMode: Text.Wrap
                text: root.station ? root.station.title || "" : ""
            }
            Silica.Label {
                width: parent.width; wrapMode: Text.Wrap
                text: root.station ? root.station.address || "" : ""
                visible: text.length>0
            }
            ChargingDetails { width: parent.width; station: root.station }

        }
    }
}
