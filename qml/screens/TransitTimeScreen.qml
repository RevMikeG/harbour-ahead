import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Item {
    id: root
    signal closed()
    property int timing: 0
    property var chosen: new Date(Date.now()+3600000)
    property string errorText: ""
    Component.onCompleted: {
        var saved=TripPlanner.transitTime
        if (TripPlanner.transitTimeSet) {
            chosen=new Date(saved)
            timing=TripPlanner.transitArriveBy ? 2 : 1
        }
    }
    function pickDate() {
        var dialog=pageStack.push("Sailfish.Silica.DatePickerDialog", {date:chosen})
        dialog.accepted.connect(function() {
            chosen=new Date(dialog.date.getFullYear(),dialog.date.getMonth(),dialog.date.getDate(),chosen.getHours(),chosen.getMinutes())
            errorText=""
        })
    }
    function pickTime() {
        var dialog=pageStack.push("Sailfish.Silica.TimePickerDialog", {hour:chosen.getHours(),minute:chosen.getMinutes(),hourMode:Silica.DateTime.TwentyFourHours})
        dialog.accepted.connect(function() {
            chosen=new Date(chosen.getFullYear(),chosen.getMonth(),chosen.getDate(),dialog.hour,dialog.minute)
            errorText=""
        })
    }
    function apply() {
        if (timing===0) TripPlanner.resetTransitTime()
        else if (!TripPlanner.setTransitTime(chosen,timing===2)) {
            errorText=qsTr("Choose a date and time in the future.")
            return
        }
        root.closed()
    }
    Rectangle { anchors.fill:parent; color:M.surface; MouseArea { anchors.fill:parent } }
    Item {
        id:header
        y:M.topInset; width:parent.width; height:56*M.dp
        RoundIconButton {
            id:back
            anchors.left:parent.left; anchors.verticalCenter:parent.verticalCenter
            iconName:"arrow_back"; onClicked:root.closed()
        }
        MText {
            anchors.left:back.right; anchors.right:parent.right
            anchors.verticalCenter:parent.verticalCenter
            variant:"title"; text:qsTr("Journey time")
        }
    }
    Flickable {
        anchors.top:header.bottom; anchors.bottom:footer.top
        anchors.left:parent.left; anchors.right:parent.right
        contentWidth:width; contentHeight:options.height; clip:true
        boundsBehavior:Flickable.StopAtBounds
        Column {
            id:options
            width:parent.width; spacing:M.spacingS
            Repeater {
                model:[qsTr("Leave now"),qsTr("Depart at"),qsTr("Arrive by")]
                delegate:ListRow {
                    width:options.width
                    title:modelData
                    iconName:root.timing===index ? "check" : ""
                    onClicked:{ root.timing=index; root.errorText="" }
                }
            }
            ListRow {
                width:parent.width; visible:root.timing!==0
                title:qsTr("Date"); subtitle:Qt.formatDate(root.chosen,Qt.DefaultLocaleLongDate)
                showChevron:true; onClicked:root.pickDate()
            }
            ListRow {
                width:parent.width; visible:root.timing!==0
                title:qsTr("Time"); subtitle:Qt.formatTime(root.chosen,"HH:mm")
                showChevron:true; onClicked:root.pickTime()
            }
            MText {
                x:M.spacingM; width:parent.width-2*M.spacingM
                visible:root.timing!==0; color:M.inkMuted; wrapMode:Text.WordWrap
                text:qsTr("Times are entered in your device's local time zone.")
            }
            MText {
                x:M.spacingM; width:parent.width-2*M.spacingM
                visible:root.errorText.length>0; color:M.bad; wrapMode:Text.WordWrap
                text:root.errorText
            }
        }
    }
    Item {
        id:footer
        anchors.bottom:parent.bottom; width:parent.width; height:72*M.dp
        PrimaryButton {
            anchors.centerIn:parent; text:qsTr("Apply and recalculate")
            onClicked:root.apply()
        }
    }
}
