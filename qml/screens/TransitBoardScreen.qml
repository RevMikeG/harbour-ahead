import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal serviceChosen(var service)
    signal journeyRequested(var stop, string field)
    property bool foreground: false
    property bool closing: false
    onForegroundChanged: {
        TransitBoard.setBoardForeground(foreground && !closing)
        if (foreground && !closing) TransitBoard.refreshBoardIfStale()
    }
    Timer {
        interval: 60000
        repeat: true
        running: root.foreground && !root.closing && TransitBoard.currentPage
        onTriggered: TransitBoard.refreshBoardIfStale()
    }
    function statusText(service) {
        switch (service.status) {
        case "cancelled": return qsTr("Cancelled")
        case "delayed": return qsTr("Expected %1 · %2 min late").arg(service.expectedText).arg(Math.floor(service.delaySeconds/60))
        case "early": return qsTr("Expected %1 · %2 min early").arg(service.expectedText).arg(Math.floor(-service.delaySeconds/60))
        case "onTime": return qsTr("On time")
        case "live": return qsTr("Expected %1").arg(service.expectedText)
        default: return qsTr("Scheduled")
        }
    }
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
            onClicked: { root.closing=true; TransitBoard.setBoardForeground(false); root.closed() }
        }
        MText {
            anchors.left: back.right; anchors.right: refresh.left
            anchors.verticalCenter: parent.verticalCenter
            variant: "title"
            text: qsTr("Public transport")
        }
        TextButton {
            id: refresh
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            enabled: !TransitBoard.boardBusy
            opacity: enabled ? 1 : 0.45
            text: qsTr("Refresh")
            onClicked: TransitBoard.refreshBoard()
        }
    }
    Column {
        id: controls
        anchors.top: header.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        spacing: M.spacingS
        MText {
            width: parent.width; variant: "title"; wrapMode: Text.WordWrap
            text: TransitBoard.selectedStop.name || TransitBoard.selectedStop.title || ""
        }
        MText {
            width: parent.width; variant: "caption"; color: M.inkMuted
            wrapMode: Text.WordWrap
            text: TransitBoard.selectedStop.locality || ""
            visible: text.length > 0
        }
        TextButton {
            text: TransitBoard.selectedFavourite ? qsTr("Remove favourite") : qsTr("Add to favourites")
            enabled: !!TransitBoard.selectedStop.stopId
            onClicked: TransitBoard.toggleFavourite(TransitBoard.selectedStop)
        }
        Row {
            spacing:M.spacingS
            visible:typeof TransitBoard.selectedStop.lat==="number" && typeof TransitBoard.selectedStop.lng==="number"
            TextButton { text:qsTr("Travel to"); onClicked:root.journeyRequested(TransitBoard.selectedStop,"to") }
            TextButton { text:qsTr("Travel from"); onClicked:root.journeyRequested(TransitBoard.selectedStop,"from") }
        }
        Row {
            spacing: M.spacingS
            Chip {
                label: qsTr("Departures"); filled: !TransitBoard.arrivals
                enabled: !TransitBoard.boardBusy
                onClicked: if (TransitBoard.arrivals) TransitBoard.openBoard(TransitBoard.selectedStop,false)
            }
            Chip {
                label: qsTr("Arrivals"); filled: TransitBoard.arrivals
                enabled: !TransitBoard.boardBusy
                onClicked: if (!TransitBoard.arrivals) TransitBoard.openBoard(TransitBoard.selectedStop,true)
            }
        }
        MText {
            width: parent.width; variant: "caption"; color: M.inkMuted
            wrapMode: Text.WordWrap
            text: TransitBoard.boardBusy ? qsTr("Updating timetable…") :
                !TransitBoard.currentPage ? qsTr("Browsing timetable · Automatic refresh paused") :
                TransitBoard.updatedText.length ? qsTr("Last updated %1").arg(TransitBoard.updatedText) : ""
            visible: text.length > 0
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            visible: TransitBoard.boardError.length > 0
            text: TransitBoard.boardError + (TransitBoard.rows.length ? "\n" + qsTr("Showing previously fetched times.") : "")
        }
    }
    ListView {
        id: services
        anchors.top: controls.bottom
        anchors.topMargin: M.spacingS
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: pagination.top
        clip: true
        model: TransitBoard.rows
        boundsBehavior: Flickable.StopAtBounds
        delegate: Item {
            id: serviceRow
            property var service: modelData
            width: services.width
            height: Math.max(details.height,times.height) + 2*M.spacingM + 1
            Column {
                id: times
                x: M.spacingM; y: M.spacingM
                width: 76*M.dp
                spacing: M.spacingXs
                MText {
                    width: parent.width; variant: "caption"; color: M.inkMuted
                    visible: !!serviceRow.service.localDate
                    text: serviceRow.service.localDate ? Qt.formatDate(new Date(serviceRow.service.localDate+"T12:00:00"),"ddd d MMM") : ""
                }
                MText {
                    width: parent.width; variant: "title"
                    text: serviceRow.service.scheduledText || serviceRow.service.timeText || "—"
                    font.strikeout: serviceRow.service.cancelled
                }
                MText {
                    width: parent.width; variant: "caption"
                    color: M.inkMuted
                    visible: serviceRow.service.realTime && !serviceRow.service.cancelled &&
                        serviceRow.service.expectedText !== serviceRow.service.scheduledText
                    text: serviceRow.service.expectedText || ""
                }
            }
            Column {
                id: details
                anchors.left: times.right; anchors.right: parent.right
                anchors.leftMargin: M.spacingS; anchors.rightMargin: M.spacingM + (serviceRow.service.tripId ? 22*M.dp : 0)
                y: M.spacingM
                spacing: M.spacingXs
                MText {
                    width: parent.width; variant: "subtitle"; wrapMode: Text.WordWrap
                    text: serviceRow.service.headsign || serviceRow.service.lineName || Fmt.transitLabel(serviceRow.service.transportMode)
                }
                LineBadge {
                    label: serviceRow.service.lineName || Fmt.transitLabel(serviceRow.service.transportMode)
                    iconName: Fmt.transitIcon(serviceRow.service.transportMode)
                    lineColor: Fmt.hexColor(serviceRow.service.lineColor, "#225c9b")
                    textColor: Fmt.hexColor(serviceRow.service.lineTextColor, "#ffffff")
                    visible: width <= details.width
                }
                MText {
                    width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: [serviceRow.service.agency || "",
                        serviceRow.service.platform ? qsTr("Platform %1").arg(serviceRow.service.platform) : ""].filter(function(s){return s.length>0}).join(" · ")
                    visible: text.length > 0
                }
                MText {
                    width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                    visible: serviceRow.service.scheduledPlatform && serviceRow.service.platform &&
                        serviceRow.service.scheduledPlatform !== serviceRow.service.platform
                    text: qsTr("Previously platform %1").arg(serviceRow.service.scheduledPlatform)
                }
                MText {
                    width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                    text: root.statusText(serviceRow.service)
                    font.weight: M.weightSemiBold
                    color: serviceRow.service.status === "scheduled" ? M.inkMuted : M.ink
                }
            }
            Icon {
                anchors.right: parent.right; anchors.rightMargin: M.spacingS
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron_right"; size: 20*M.dp; color: M.inkMuted
                visible: !!serviceRow.service.tripId
            }
            Divider { anchors.bottom: parent.bottom; width: parent.width }
            Ripple {
                enabled: !!serviceRow.service.tripId
                rippleColor: Qt.rgba(0,0,0,0.06)
                onClicked: root.serviceChosen(serviceRow.service)
            }
        }
    }
    MText {
        anchors.centerIn: services
        width: services.width-2*M.spacingM
        horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
        visible: !TransitBoard.boardBusy && !TransitBoard.boardError.length && TransitBoard.rows.length === 0
        text: TransitBoard.currentPage ? (TransitBoard.arrivals ? qsTr("No upcoming arrivals found.") : qsTr("No upcoming departures found.")) : qsTr("No services on this page.")
    }
    Item {
        id: pagination
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: attribution.top
        height: 44*M.dp
        Row {
            anchors.centerIn: parent
            spacing: M.spacingS
            TextButton {
                text: qsTr("Earlier")
                enabled: TransitBoard.hasEarlier && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.earlierBoard()
            }
            TextButton {
                text: qsTr("Now")
                enabled: !TransitBoard.currentPage && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.currentBoard()
            }
            TextButton {
                text: qsTr("Later")
                enabled: TransitBoard.hasLater && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.laterBoard()
            }
        }
    }
    MText {
        id: attribution
        anchors.bottom: parent.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        variant: "caption"; color: M.inkMuted; wrapMode: Text.WordWrap
        text: qsTr("Transitous · Real-time information where available")
    }
    Component.onDestruction: { if (!root.closing) TransitBoard.closeBoard() }
}
