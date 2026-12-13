import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root
    property var station: null
    signal closed()
    Rectangle { anchors.fill: parent; color: M.surface; MouseArea { anchors.fill: parent } }
    Item {
        id: header
        y: M.topInset
        width: parent.width; height: 56*M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            iconName: "arrow_back"
            onClicked: root.closed()
        }
        MText {
            anchors.left: back.right; anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            variant: "title"
            text: qsTr("Charging station details")
        }
    }
    Flickable {
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        width: parent.width
        contentWidth: width
        contentHeight: body.height+2*M.spacingM
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: body
            x: M.spacingM; y: M.spacingM
            width: parent.width-2*M.spacingM
            spacing: M.spacingS
            MText {
                width: parent.width; variant: "title"; wrapMode: Text.WordWrap
                text: root.station ? root.station.title || "" : ""
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap
                text: root.station ? root.station.address || "" : ""
                visible: text.length>0
            }
            ChargingDetails { width: parent.width; station: root.station }
            PrimaryButton { text: qsTr("Back"); onClicked: root.closed() }
        }
    }
}
