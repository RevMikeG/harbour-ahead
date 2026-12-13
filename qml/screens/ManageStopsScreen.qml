import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root
    signal closed()
    signal addRequested()
    signal destinationRequested()
    signal editRejected()
    property bool freshFix: false
    readonly property bool editable: freshFix && Navigator.canEditJourney
    Rectangle { anchors.fill: parent; color: M.bg }
    Column {
        anchors.fill: parent
        Item { width: 1; height: M.topInset }
        Item {
            width: parent.width
            height: 56*M.dp
            RoundIconButton {
                id: back
                anchors.left: parent.left
                anchors.leftMargin: M.spacingM
                anchors.verticalCenter: parent.verticalCenter
                iconName: "arrow_back"; elevation: 0
                onClicked: root.closed()
            }
            MText {
                anchors.left: back.right
                anchors.right: parent.right
                anchors.margins: M.spacingM
                anchors.verticalCenter: parent.verticalCenter
                variant: "title"
                text: qsTr("Manage stops")
            }
        }
        Flickable {
            width: parent.width
            height: Math.max(0,parent.height-M.topInset-56*M.dp)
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
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: Navigator.rerouting ? qsTr("Updating journey…") :
                          root.editable ? qsTr("Remaining destinations in visiting order.") :
                          qsTr("Stop safely with a reliable GPS fix to change your journey.")
                }
                Rectangle {
                    width: parent.width
                    height: points.height+2*M.spacingS
                    radius: M.radiusCard
                    color: M.surface
                    border.color: M.outline
                    border.width: 1
                    Column {
                        id: points
                        x: M.spacingS; y: M.spacingS
                        width: parent.width-2*M.spacingS
                        Repeater {
                            model: Navigator.stops
                            delegate: Item {
                                width: points.width
                                height: 52*M.dp
                                Rectangle {
                                    x: 4*M.dp
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 24*M.dp; height: width
                                    radius: width/2; color: M.primary
                                    MText { anchors.centerIn: parent; color: "white"; variant: "caption"; text: String(index+1) }
                                }
                                Column {
                                    anchors.left: parent.left
                                    anchors.leftMargin: 38*M.dp
                                    anchors.right: controls.left
                                    anchors.rightMargin: M.spacingXs
                                    anchors.verticalCenter: parent.verticalCenter
                                    MText { width: parent.width; variant: "caption"; color: M.inkMuted; text: index===0 ? qsTr("Next stop") : qsTr("Via %1").arg(index+1) }
                                    MText { width: parent.width; text: modelData.title || qsTr("Intermediate stop") }
                                }
                                Row {
                                    id: controls
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    RoundIconButton {
                                        width: 40*M.dp; height: width; elevation: 0
                                        iconName: "expand_less"
                                        enabled: root.editable && index>0
                                        opacity: enabled ? 1 : 0.3
                                        onClicked: if (!Navigator.moveDrivingStop(index,index-1)) root.editRejected()
                                    }
                                    RoundIconButton {
                                        width: 40*M.dp; height: width; elevation: 0
                                        iconName: "expand_more"
                                        enabled: root.editable && index+1<Navigator.stopCount
                                        opacity: enabled ? 1 : 0.3
                                        onClicked: if (!Navigator.moveDrivingStop(index,index+1)) root.editRejected()
                                    }
                                    RoundIconButton {
                                        width: 40*M.dp; height: width; elevation: 0
                                        iconName: "close"
                                        enabled: root.editable
                                        opacity: enabled ? 1 : 0.3
                                        onClicked: if (!Navigator.removeDrivingStop(index)) root.editRejected()
                                    }
                                }
                            }
                        }
                        Item {
                            width: parent.width; height: 52*M.dp
                            Icon { x: 4*M.dp; anchors.verticalCenter: parent.verticalCenter; size: 24*M.dp; name: "place"; color: M.bad }
                            Column {
                                anchors.left: parent.left; anchors.leftMargin: 38*M.dp
                                anchors.right: arrow.left; anchors.rightMargin: M.spacingS
                                anchors.verticalCenter: parent.verticalCenter
                                MText { width: parent.width; variant: "caption"; color: M.inkMuted; text: qsTr("Destination") }
                                MText { width: parent.width; text: Navigator.destination.title || qsTr("Destination") }
                            }
                            Icon { id: arrow; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; size: 20*M.dp; name: "chevron_right"; color: M.inkMuted }
                            MouseArea { anchors.fill: parent; enabled: root.editable; onClicked: root.destinationRequested() }
                        }
                    }
                }
                PrimaryButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: Navigator.stopCount<5
                    enabled: root.editable
                    text: qsTr("Add via point")
                    onClicked: root.addRequested()
                }
                Item {
                    width: parent.width
                    height: visible ? 44*M.dp : 0
                    visible: Navigator.stopCount>0
                    TextButton {
                        anchors.centerIn: parent
                        text: qsTr("Skip next stop")
                        enabled: root.editable
                        opacity: enabled ? 1 : 0.3
                        onClicked: if (!Navigator.removeDrivingStop(0)) root.editRejected()
                    }
                }
            }
        }
    }
}
