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
    Rectangle {
        anchors.fill: parent
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }
    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentHeight: options.height + Silica.Theme.paddingLarge
        Silica.VerticalScrollDecorator {}
        Column {
            id: options
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader { id: heading; title: qsTr("Journey time") }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "arrow_back"
                    bg: "transparent"
                    iconColor: Silica.Theme.primaryColor
                    elevation: 0
                    onClicked: root.closed()
                }
            }
            Silica.ComboBox {
                width: parent.width
                label: qsTr("Journey time")
                currentIndex: root.timing
                menu: Silica.ContextMenu {
                    Silica.MenuItem { text: qsTr("Leave now"); onClicked: { root.timing = 0; root.errorText = "" } }
                    Silica.MenuItem { text: qsTr("Depart at"); onClicked: { root.timing = 1; root.errorText = "" } }
                    Silica.MenuItem { text: qsTr("Arrive by"); onClicked: { root.timing = 2; root.errorText = "" } }
                }
            }
            Repeater {
                model: [qsTr("Date"), qsTr("Time")]
                delegate: Silica.BackgroundItem {
                    width: options.width
                    visible: root.timing !== 0
                    height: visible ? Math.max(Silica.Theme.itemSizeMedium, valueLabels.height + 2*Silica.Theme.paddingMedium) : 0
                    onClicked: if (index === 0) root.pickDate(); else root.pickTime()
                    Column {
                        id: valueLabels
                        x: Silica.Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label { width: parent.width; text: modelData }
                        Silica.Label {
                            width: parent.width
                            wrapMode: Text.Wrap
                            color: Silica.Theme.secondaryHighlightColor
                            text: index === 0 ? Qt.formatDate(root.chosen, Qt.DefaultLocaleLongDate) : Qt.formatTime(root.chosen, "HH:mm")
                        }
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: root.timing !== 0
                color: Silica.Theme.secondaryColor
                wrapMode: Text.Wrap
                text: qsTr("Times are entered in your device's local time zone.")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: root.errorText.length > 0
                color: Silica.Theme.highlightColor
                wrapMode: Text.Wrap
                text: root.errorText
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Apply and recalculate")
                onClicked: root.apply()
            }
        }
    }
}
