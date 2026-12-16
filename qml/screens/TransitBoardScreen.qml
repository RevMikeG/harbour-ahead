import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    property bool preserveForMap: false
    signal closed()
    signal serviceChosen(var service)
    signal journeyRequested(var stop, string field)
    property bool foreground: root.status === Silica.PageStatus.Active && Qt.application.state === Qt.ApplicationActive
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
        if (service.darwinStatus === "departed") {
            return TransitBoard.arrivals
                ? qsTr("Arrived %1").arg(service.expectedText)
                : qsTr("Departed %1").arg(service.expectedText)
        }

        switch (service.status) {
        case "cancelled": return qsTr("Cancelled")
        case "delayed": return qsTr("Expected %1 · %2 min late").arg(service.expectedText).arg(Math.floor(service.delaySeconds/60))
        case "early": return qsTr("Expected %1 · %2 min early").arg(service.expectedText).arg(Math.floor(-service.delaySeconds/60))
        case "onTime": return qsTr("On time")
        case "live": return qsTr("Expected %1").arg(service.expectedText)
        default: return qsTr("Scheduled")
        }
    }
    Silica.SilicaListView {
        id: services
        anchors.top: parent.top
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: pagination.top
        clip: true
        Silica.VerticalScrollDecorator {}
        // Permit pulley overscroll, including short or empty lists.
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.PullDownMenu {
            flickable: services
            Silica.MenuItem {
                text: qsTr("Refresh")
                enabled: !TransitBoard.boardBusy
                onClicked: TransitBoard.refreshBoard()
            }
            Silica.MenuItem {
                text: TransitBoard.selectedFavourite ? qsTr("Remove favourite") : qsTr("Add to favourites")
                enabled: !!TransitBoard.selectedStop.stopId
                onClicked: TransitBoard.toggleFavourite(TransitBoard.selectedStop)
            }
            Silica.MenuItem {
                text: qsTr("Travel to")
                visible: typeof TransitBoard.selectedStop.lat === "number" && typeof TransitBoard.selectedStop.lng === "number"
                onClicked: root.journeyRequested(TransitBoard.selectedStop, "to")
            }
            Silica.MenuItem {
                text: qsTr("Travel from")
                visible: typeof TransitBoard.selectedStop.lat === "number" && typeof TransitBoard.selectedStop.lng === "number"
                onClicked: root.journeyRequested(TransitBoard.selectedStop, "from")
            }
        }
        header: Column {
            width: services.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Public transport") }
            Column {
                x: Silica.Theme.horizontalPageMargin
                width: Math.max(0, parent.width - 2*x)
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeLarge; wrapMode: Text.Wrap
                    text: TransitBoard.selectedStop.name || TransitBoard.selectedStop.title || ""
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                    wrapMode: Text.Wrap
                    text: TransitBoard.selectedStop.locality || ""
                    visible: text.length > 0
                }
                Silica.ComboBox {
                    width: parent.width
                    label: qsTr("Public transport")
                    currentIndex: TransitBoard.arrivals ? 1 : 0
                    enabled: !TransitBoard.boardBusy
                    menu: Silica.ContextMenu {
                        Silica.MenuItem {
                            text: qsTr("Departures")
                            onClicked: if (TransitBoard.arrivals) TransitBoard.openBoard(TransitBoard.selectedStop, false)
                        }
                        Silica.MenuItem {
                            text: qsTr("Arrivals")
                            onClicked: if (!TransitBoard.arrivals) TransitBoard.openBoard(TransitBoard.selectedStop, true)
                        }
                    }
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                    wrapMode: Text.Wrap
                    text: TransitBoard.boardBusy ? qsTr("Updating timetable…") :
                        !TransitBoard.currentPage ? qsTr("Browsing timetable · Automatic refresh paused") :
                        TransitBoard.updatedText.length ? qsTr("Last updated %1").arg(TransitBoard.updatedText) : ""
                    visible: text.length > 0
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    font.weight: M.weightSemiBold
                    color: Silica.Theme.highlightColor
                    visible: TransitBoard.rows.some(function(service) {
                        return service.darwinSynthetic === true ||
                               service.developmentReplay === true
                    })
                    text: qsTr("Development test data — not actual train running information")
                }
                Silica.Label {
                    width: parent.width; wrapMode: Text.Wrap
                    visible: TransitBoard.boardError.length > 0
                    text: TransitBoard.boardError + (TransitBoard.rows.length ? "\n" + qsTr("Showing previously fetched times.") : "")
                }

            }
        }
        model: TransitBoard.rows
        delegate: Silica.BackgroundItem {
            id: serviceRow
            readonly property bool selectable:
                !!serviceRow.service.tripId ||
                (serviceRow.service.provider === "darwin" &&
                 !!serviceRow.service.darwinServiceId)

            onClicked: if (selectable) root.serviceChosen(serviceRow.service)
            property var service: modelData
            width: services.width
            height: Math.max(details.height,times.height) + 2*Silica.Theme.horizontalPageMargin + 1
            Column {
                id: times
                x: Silica.Theme.horizontalPageMargin; y: Silica.Theme.horizontalPageMargin
                width: Math.max(0, Math.min(services.width * 0.27, 3 * Silica.Theme.iconSizeMedium))
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                    visible: !!serviceRow.service.localDate
                    text: serviceRow.service.localDate ? Qt.formatDate(new Date(serviceRow.service.localDate+"T12:00:00"),"ddd d MMM") : ""
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeLarge
                    text: serviceRow.service.scheduledText || serviceRow.service.timeText || "—"
                    font.strikeout: serviceRow.service.cancelled
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    visible: serviceRow.service.realTime && !serviceRow.service.cancelled &&
                        serviceRow.service.expectedText !== serviceRow.service.scheduledText
                    text: serviceRow.service.expectedText || ""
                }
            }
            Column {
                id: details
                anchors.left: times.right; anchors.right: parent.right
                anchors.leftMargin: Silica.Theme.paddingMedium; anchors.rightMargin: Silica.Theme.horizontalPageMargin + (serviceRow.selectable ? 22*M.dp : 0)
                y: Silica.Theme.horizontalPageMargin
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeMedium; wrapMode: Text.Wrap
                    text: serviceRow.service.headsign || serviceRow.service.lineName || Fmt.transitLabel(serviceRow.service.transportMode)
                }
                LineBadge {
                    label: serviceRow.service.lineName || Fmt.transitLabel(serviceRow.service.transportMode)
                    iconName: Fmt.transitIcon(serviceRow.service.transportMode)
                    lineColor: Fmt.transitServiceColor(serviceRow.service)
                    textColor: Fmt.contrastingText(Fmt.transitServiceColor(serviceRow.service))
                    visible: width <= details.width
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    color: Silica.Theme.secondaryColor
                    text: [serviceRow.service.agency || "",
                        serviceRow.service.platform ? qsTr("Platform %1").arg(serviceRow.service.platform) : ""].filter(function(s){return s.length>0}).join(" · ")
                    visible: text.length > 0
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    visible: serviceRow.service.scheduledPlatform && serviceRow.service.platform &&
                        serviceRow.service.scheduledPlatform !== serviceRow.service.platform
                    text: qsTr("Previously platform %1").arg(serviceRow.service.scheduledPlatform)
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    visible: !!serviceRow.service.railwayTrackingTrainId && !serviceRow.service.cancelled
                    color: Silica.Theme.highlightColor
                    text: qsTr("Train tracking available")
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    visible: serviceRow.service.railwayTimetableOnly === true
                    color: Silica.Theme.secondaryColor
                    text: qsTr("Timetable only — Darwin not yet available")
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    text: root.statusText(serviceRow.service)
                    font.weight: M.weightSemiBold
                    color: serviceRow.service.status === "scheduled" ? Silica.Theme.secondaryColor : Silica.Theme.primaryColor
                }
                Silica.Label {
                    width: parent.width
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    wrapMode: Text.Wrap
                    color: Silica.Theme.secondaryColor
                    text: serviceRow.service.cancelled
                        ? (serviceRow.service.cancellationReason || "")
                        : (serviceRow.service.delayReason || "")
                    visible: text.length > 0
                }
                Silica.Label {
                    width: parent.width
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    wrapMode: Text.Wrap
                    color: Silica.Theme.highlightColor
                    visible: serviceRow.service.liveProvider === "darwin"
                    text: serviceRow.service.darwinSynthetic
                        ? qsTr("Synthetic test data")
                        : qsTr("National Rail Darwin")
                }
            }
            Icon {
                anchors.right: parent.right; anchors.rightMargin: Silica.Theme.paddingMedium
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron_right"; size: 20*M.dp; color: Silica.Theme.secondaryColor
                visible: serviceRow.selectable
            }
            Divider { anchors.bottom: parent.bottom; width: parent.width }

        }
        footer: Item {
            width: services.width
            height: emptyLabel.visible ? emptyLabel.height + 2 * Silica.Theme.paddingLarge : 0
            Silica.Label {
                id: emptyLabel
                x: Silica.Theme.horizontalPageMargin
                y: Silica.Theme.paddingLarge
                width: parent.width - 2*x
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                visible: !TransitBoard.boardBusy && !TransitBoard.boardError.length && TransitBoard.rows.length === 0
                text: TransitBoard.currentPage ? (TransitBoard.arrivals ? qsTr("No upcoming arrivals found.") : qsTr("No upcoming departures found.")) : qsTr("No services on this page.")
            }
        }
    }
    Item {
        id: pagination
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: attribution.top
        height: paginationRow.height + 2 * Silica.Theme.paddingSmall
        Row {
            id: paginationRow
            anchors.centerIn: parent
            width: Math.max(0, parent.width - 2 * Silica.Theme.horizontalPageMargin)
            spacing: Silica.Theme.paddingSmall
            Silica.Button {
                width: (paginationRow.width - 2 * paginationRow.spacing) / 3
                text: qsTr("Earlier")
                enabled: TransitBoard.hasEarlier && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.earlierBoard()
            }
            Silica.Button {
                width: (paginationRow.width - 2 * paginationRow.spacing) / 3
                text: qsTr("Now")
                enabled: !TransitBoard.currentPage && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.currentBoard()
            }
            Silica.Button {
                width: (paginationRow.width - 2 * paginationRow.spacing) / 3
                text: qsTr("Later")
                enabled: TransitBoard.hasLater && !TransitBoard.boardBusy
                opacity: enabled ? 1 : 0.45
                onClicked: TransitBoard.laterBoard()
            }
        }
    }
    Silica.Label {
        id: attribution
        anchors.bottom: parent.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: Silica.Theme.horizontalPageMargin
        font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor; wrapMode: Text.Wrap
        text: TransitBoard.railwayEnriched
            ? TransitBoard.boardAttribution
            : qsTr("Transitous · Real-time information where available")
    }
    Component.onDestruction: if (!root.preserveForMap) TransitBoard.closeBoard()
}
