import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root
    property bool gpsReady: false
    property var selectedPlace: null
    readonly property bool editable: gpsReady && Navigator.canEditJourney && !Navigator.rerouting && Navigator.state === "guiding"
    readonly property bool needsPassenger: gpsReady && Navigator.journeyEditAvailable && !Navigator.canEditJourney && !Navigator.rerouting
    onGpsReadyChanged: if (!gpsReady) Navigator.clearJourneyPassenger()
    Component.onDestruction: Navigator.clearJourneyPassenger()
    signal closed()
    signal choosePlace(string field)
    property bool foreground: true
    Timer {
        interval: 10000
        repeat: false
        running: root.foreground && root.needsPassenger
        onTriggered: {
            Navigator.clearJourneyPassenger()
            root.closed()
        }
    }
    function report(ok) {
        if (!ok) feedback.text = qsTr("Journey unchanged. Check your GPS fix and passenger confirmation.")
        else feedback.text = ""
    }

    Rectangle {
        anchors.fill: parent
        color: M.surface
        MouseArea { anchors.fill: parent }
    }
    Item {
        id: header
        width: parent.width
        height: 56 * M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            iconName: "arrow_back"
            onClicked: root.closed()
        }
        MText {
            anchors.left: back.right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            variant: "title"
            text: qsTr("Manage journey")
        }
    }
    Flickable {
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        width: parent.width
        contentWidth: width
        contentHeight: body.height + 2 * M.spacingM
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: body
            x: M.spacingM
            y: M.spacingM
            width: parent.width - 2 * M.spacingM
            spacing: M.spacingS
            MText {
                id: feedback
                width: parent.width
                wrapMode: Text.WordWrap
                visible: text.length > 0
                color: M.inkMuted
            }
            MText {
                width: parent.width
                wrapMode: Text.WordWrap
                visible: !root.editable && !root.needsPassenger
                text: Navigator.rerouting ? qsTr("Updating your journey…") :
                      qsTr("A reliable GPS fix is required to change your journey.")
                color: M.inkMuted
            }
            Column {
                width: parent.width
                spacing: M.spacingS
                visible: root.needsPassenger
                MText {
                    width: parent.width
                    variant: "title"
                    text: qsTr("Are you a passenger?")
                }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: qsTr("For your safety, only a passenger should make changes to the journey while the vehicle is moving.")
                }
                PrimaryButton {
                    text: qsTr("Yes, I am a passenger")
                    onClicked: root.report(Navigator.confirmJourneyPassenger())
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: root.closed()
                }
            }
            Column {
                width: parent.width
                visible: root.editable && root.selectedPlace !== null
                MText {
                    width: parent.width
                    variant: "subtitle"
                    text: root.selectedPlace ? (root.selectedPlace.title || qsTr("Dropped pin")) : ""
                }
                ChargingDetails {
                    width: parent.width
                    visible: !!root.selectedPlace && !!root.selectedPlace.ocmId
                    station: visible ? root.selectedPlace : null
                }
                ListRow {
                    iconName: "place"
                    title: qsTr("Add selected location as via point")
                    enabled: root.editable && Navigator.stopCount < 5
                    opacity: enabled ? 1 : 0.35
                    onClicked: {
                        var ok=Navigator.appendDrivingStop(root.selectedPlace)
                        root.report(ok)
                        if (ok) root.selectedPlace=null
                    }
                }
                ListRow {
                    iconName: "place"
                    title: qsTr("Set selected location as destination")
                    enabled: root.editable
                    onClicked: {
                        var ok=Navigator.changeDrivingDestination(root.selectedPlace)
                        root.report(ok)
                        if (ok) root.selectedPlace=null
                    }
                }
            }
            MText {
                visible: root.editable || Navigator.rerouting
                width: parent.width
                variant: "subtitle"
                text: qsTr("Remaining stops")
            }
            MText {
                visible: !root.needsPassenger && Navigator.stopCount === 0
                width: parent.width
                text: qsTr("No intermediate stops")
                color: M.inkMuted
            }
            Repeater {
                model: root.needsPassenger ? [] : Navigator.stops
                delegate: Item {
                    id: stopRow
                    property int stopIndex: index
                    width: body.width
                    height: 64 * M.dp
                    Column {
                        anchors.left: parent.left
                        anchors.right: controls.left
                        anchors.rightMargin: M.spacingXs
                        anchors.verticalCenter: parent.verticalCenter
                        MText {
                            width: parent.width
                            variant: "caption"
                            color: M.inkMuted
                            text: stopRow.stopIndex === 0 ? qsTr("Next stop") :
                                  qsTr("Stop %1").arg(stopRow.stopIndex + 1)
                        }
                        MText {
                            width: parent.width
                            text: modelData.title || qsTr("Intermediate stop")
                        }
                    }
                    Row {
                        id: controls
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        RoundIconButton {
                            width: 44 * M.dp; height: width
                            iconName: "expand_less"
                            enabled: root.editable && stopRow.stopIndex > 0
                            opacity: enabled ? 1 : 0.35
                            onClicked: root.report(Navigator.moveDrivingStop(stopRow.stopIndex, stopRow.stopIndex - 1))
                        }
                        RoundIconButton {
                            width: 44 * M.dp; height: width
                            iconName: "expand_more"
                            enabled: root.editable && stopRow.stopIndex + 1 < Navigator.stopCount
                            opacity: enabled ? 1 : 0.35
                            onClicked: root.report(Navigator.moveDrivingStop(stopRow.stopIndex, stopRow.stopIndex + 1))
                        }
                        RoundIconButton {
                            width: 44 * M.dp; height: width
                            iconName: "close"
                            enabled: root.editable
                            opacity: enabled ? 1 : 0.35
                            onClicked: root.report(Navigator.removeDrivingStop(stopRow.stopIndex))
                        }
                    }
                }
            }
            ListRow {
                iconName: "close"
                title: qsTr("Skip next stop")
                visible: !root.needsPassenger && Navigator.stopCount > 0
                height: visible ? 52 * M.dp : 0
                enabled: root.editable
                opacity: enabled ? 1 : 0.35
                onClicked: root.report(Navigator.removeDrivingStop(0))
            }
            ListRow {
                iconName: "place"
                title: qsTr("Add via point")
                visible: !root.needsPassenger
                height: visible ? 52 * M.dp : 0
                enabled: root.editable && Navigator.stopCount < 5
                opacity: enabled ? 1 : 0.35
                onClicked: root.choosePlace("via")
            }
            ListRow {
                iconName: "place"
                title: qsTr("Final destination")
                visible: !root.needsPassenger
                height: visible ? 64 * M.dp : 0
                subtitle: Navigator.destination.title || qsTr("Destination")
                showChevron: true
                enabled: root.editable
                opacity: enabled ? 1 : 0.35
                onClicked: root.choosePlace("to")
            }
            PrimaryButton {
                text: qsTr("Return to navigation")
                visible: !root.needsPassenger
                onClicked: root.closed()
            }
        }
    }
}
