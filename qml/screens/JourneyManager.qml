import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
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
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }
    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.height + Silica.Theme.paddingLarge
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Column {
            id: body
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader { id: heading; title: qsTr("Manage journey") }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "arrow_back"
                    elevation: 0
                    bg: "transparent"
                    iconColor: Silica.Theme.primaryColor
                    onClicked: root.closed()
                }
            }
            Silica.Label {
                id: feedback
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                visible: text.length > 0
                color: Silica.Theme.highlightColor
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                visible: !root.editable && !root.needsPassenger
                text: Navigator.rerouting ? qsTr("Updating your journey…") :
                      qsTr("A reliable GPS fix is required to change your journey.")
                color: Silica.Theme.secondaryColor
            }
            Column {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingMedium
                visible: root.needsPassenger
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeLarge
                    text: qsTr("Are you a passenger?")
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("For your safety, only a passenger should make changes to the journey while the vehicle is moving.")
                }
                Silica.Button {
                    width: parent.width
                    text: qsTr("Yes, I am a passenger")
                    enabled: root.needsPassenger
                    onClicked: root.report(Navigator.confirmJourneyPassenger())
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Cancel")
                    onClicked: root.closed()
                }
            }
            Column {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingSmall
                visible: root.editable && root.selectedPlace !== null
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeLarge
                    text: root.selectedPlace ? (root.selectedPlace.title || qsTr("Dropped pin")) : ""
                }
                ChargingDetails {
                    width: parent.width
                    visible: !!root.selectedPlace && !!root.selectedPlace.ocmId
                    station: visible ? root.selectedPlace : null
                }
                Silica.Button {
                    width: parent.width
                    text: qsTr("Add selected location as via point")
                    enabled: root.editable && !!root.selectedPlace && Navigator.stopCount < 5
                    onClicked: {
                        if (!enabled) return
                        var ok = Navigator.appendDrivingStop(root.selectedPlace)
                        root.report(ok)
                        if (ok) root.selectedPlace = null
                    }
                }
                Silica.Button {
                    width: parent.width
                    text: qsTr("Set selected location as destination")
                    enabled: root.editable && !!root.selectedPlace
                    onClicked: {
                        if (!enabled) return
                        var ok = Navigator.changeDrivingDestination(root.selectedPlace)
                        root.report(ok)
                        if (ok) root.selectedPlace = null
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: root.editable || Navigator.rerouting
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.Wrap
                color: Silica.Theme.highlightColor
                text: qsTr("Remaining stops")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !root.needsPassenger && Navigator.stopCount === 0
                wrapMode: Text.Wrap
                text: qsTr("No intermediate stops")
                color: Silica.Theme.secondaryColor
            }
            Repeater {
                model: root.needsPassenger ? [] : Navigator.stops
                delegate: Silica.ListItem {
                    id: stopRow
                    property int stopIndex: index
                    width: body.width
                    contentHeight: Math.max(Silica.Theme.itemSizeMedium, stopLabels.height + 2*Silica.Theme.paddingMedium)
                    enabled: root.editable
                    menu: Silica.ContextMenu {
                        Silica.MenuItem {
                            text: qsTr("Move up")
                            enabled: root.editable && stopRow.stopIndex > 0
                            onClicked: if (root.editable && stopRow.stopIndex > 0) root.report(Navigator.moveDrivingStop(stopRow.stopIndex, stopRow.stopIndex - 1))
                        }
                        Silica.MenuItem {
                            text: qsTr("Move down")
                            enabled: root.editable && stopRow.stopIndex + 1 < Navigator.stopCount
                            onClicked: if (root.editable && stopRow.stopIndex + 1 < Navigator.stopCount) root.report(Navigator.moveDrivingStop(stopRow.stopIndex, stopRow.stopIndex + 1))
                        }
                        Silica.MenuItem {
                            text: qsTr("Remove")
                            enabled: root.editable
                            onClicked: if (root.editable) root.report(Navigator.removeDrivingStop(stopRow.stopIndex))
                        }
                    }
                    Column {
                        id: stopLabels
                        x: Silica.Theme.horizontalPageMargin
                        y: Silica.Theme.paddingMedium
                        width: stopRow.width - 2*x
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label {
                            width: parent.width
                            wrapMode: Text.Wrap
                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                            color: Silica.Theme.secondaryColor
                            text: stopRow.stopIndex === 0 ? qsTr("Next stop") :
                                  qsTr("Stop %1").arg(stopRow.stopIndex + 1)
                        }
                        Silica.Label {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: modelData.title || qsTr("Intermediate stop")
                        }
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                visible: root.editable && Navigator.stopCount > 0
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
                text: qsTr("Press and hold a stop to move or remove it.")
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Skip next stop")
                visible: !root.needsPassenger && Navigator.stopCount > 0
                enabled: root.editable
                onClicked: if (root.editable) root.report(Navigator.removeDrivingStop(0))
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Add via point")
                visible: !root.needsPassenger
                enabled: root.editable && Navigator.stopCount < 5
                onClicked: if (root.editable && Navigator.stopCount < 5) root.choosePlace("via")
            }
            Silica.BackgroundItem {
                id: destinationRow
                width: parent.width
                visible: !root.needsPassenger
                height: visible ? Math.max(Silica.Theme.itemSizeMedium, destinationLabels.height + 2*Silica.Theme.paddingMedium) : 0
                enabled: root.editable
                onClicked: if (root.editable) root.choosePlace("to")
                Column {
                    id: destinationLabels
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Silica.Theme.paddingSmall
                    Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: qsTr("Final destination") }
                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        color: Silica.Theme.secondaryHighlightColor
                        text: Navigator.destination.title || qsTr("Destination")
                    }
                }
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Return to navigation")
                visible: !root.needsPassenger
                onClicked: root.closed()
            }
        }
    }
}
