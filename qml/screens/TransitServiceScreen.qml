import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    property bool preserveForMap: false
    signal closed()
    signal railwayTrackingRequested(string trainId, string operatingDate)
    signal journeyRequested(var stop, string field)
    signal mapRequested(var segments, var stops, string selectedId)
    readonly property var service: TransitBoard.service
    readonly property var trip: TransitBoard.serviceDetails
    readonly property bool darwinService:
        root.service.provider === "darwin"

    function darwinPointStatus(point) {
        switch (point.status) {
        case "cancelled":
            return qsTr("Cancelled")
        case "actual":
            return qsTr("Actual %1").arg(point.actual_text || "")
        case "on_time":
            return qsTr("On time")
        case "delayed":
            return qsTr("Expected %1").arg(point.expected_text || "")
        case "early":
            return qsTr("Expected %1").arg(point.expected_text || "")
        default:
            return point.expected_text || qsTr("Scheduled")
        }
    }

    property bool showTravelInfo: false
    property real savedScroll: 0
    property alias scrollPosition: stops.contentY
    Component.onCompleted: if (savedScroll !== 0) restoreScroll.start()
    Timer { id: restoreScroll; interval: 200; onTriggered: stops.contentY = Math.max(stops.originY, Math.min(root.savedScroll, stops.originY + stops.contentHeight - stops.height)) }
    Component.onDestruction: if (!root.preserveForMap) TransitBoard.closeService()
    function travelInfo(key) {
        switch (key) {
        case "accessible": return qsTr("Wheelchair access: reported accessible")
        case "notAccessible": return qsTr("Wheelchair access: reported not accessible")
        case "allowed": return qsTr("Bicycles: reported permitted")
        case "notAllowed": return qsTr("Bicycles: reported not permitted")
        case "none": return qsTr("Reservation: none indicated")
        case "required": return qsTr("Reservation: required")
        case "optional": return qsTr("Reservation: optional")
        default: return ""
        }
    }
    Silica.SilicaListView {
        id: stops
        anchors.top: parent.top
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: attribution.top
        clip: true
        Silica.VerticalScrollDecorator {}
        // Permit pulley overscroll, including short or empty lists.
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.PullDownMenu {
            flickable: stops
            Silica.MenuItem {
                text: qsTr("Refresh")
                enabled: !TransitBoard.serviceBusy
                onClicked: TransitBoard.refreshService()
            }
        }
        header: Column {
            width: stops.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Service details") }
            Column {
                id: info
                x: Silica.Theme.horizontalPageMargin
                width: Math.max(0, parent.width - 2*x)
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeLarge; wrapMode: Text.Wrap
                    text: root.trip.origin && root.trip.destination ?
                        qsTr("%1 → %2").arg(root.trip.origin).arg(root.trip.destination) : (root.service.headsign || "")
                }
                LineBadge {
                    label: root.service.lineName || Fmt.transitLabel(root.service.transportMode || "")
                    iconName: Fmt.transitIcon(root.service.transportMode || "")
                    lineColor: Fmt.transitServiceColor(root.service)
                    textColor: Fmt.contrastingText(Fmt.transitServiceColor(root.service))
                    visible: width <= info.width
                }
                Silica.Label {
                    width: parent.width; wrapMode: Text.Wrap
                    color: Silica.Theme.secondaryColor; text: root.trip.agency || root.service.agency || ""
                    visible: text.length > 0
                }
                Silica.Label {
                    width: parent.width; wrapMode: Text.Wrap
                    visible: !!root.service.cancelled
                    text: qsTr("Service cancelled")
                    font.weight: M.weightSemiBold
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    font.weight: M.weightSemiBold
                    color: Silica.Theme.highlightColor
                    visible: root.service.developmentReplay === true
                    text: qsTr("Development test data — not actual train running information")
                }
                Column {
                    width: parent.width
                    spacing: Silica.Theme.paddingSmall
                    visible: root.service.liveProvider === "darwin"

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeSmall
                        font.weight: M.weightSemiBold
                        text: root.service.darwinSynthetic
                            ? qsTr("Synthetic railway test data")
                            : qsTr("National Rail Darwin")
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        color: Silica.Theme.secondaryColor
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: root.service.stopName || ""
                        visible: text.length > 0
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        visible: !root.service.cancelled && !!root.service.expectedText
                        text: root.service.darwinStatus === "departed"
                            ? qsTr("Actual time: %1").arg(root.service.expectedText || "")
                            : qsTr("Expected time: %1").arg(root.service.expectedText || "")
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        visible: !!root.service.platform && !root.service.cancelled
                        text: qsTr("Platform %1").arg(root.service.platform || "")
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        visible: !!root.service.scheduledPlatform &&
                            !!root.service.platform &&
                            root.service.scheduledPlatform !== root.service.platform &&
                            !root.service.cancelled
                        text: qsTr("Previously platform %1").arg(root.service.scheduledPlatform || "")
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: root.service.cancelled
                            ? (root.service.cancellationReason || "")
                            : (root.service.delayReason || "")
                        visible: text.length > 0
                    }

                    Silica.Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        color: Silica.Theme.secondaryColor
                        text: root.service.darwinSynthetic
                            ? qsTr("Development test data — not actual train running information")
                            : root.darwinService
                                ? qsTr("Live railway information supplied by National Rail Darwin.")
                                : qsTr("Live update for the selected station. Other calling points are supplied through Transitous.")
                    }
                }
                Silica.Label {
                    width: parent.width; wrapMode: Text.Wrap
                    visible: TransitBoard.serviceBusy || TransitBoard.serviceError.length > 0
                    text: TransitBoard.serviceBusy ? qsTr("Loading calling points…") :
                        TransitBoard.serviceError + ((root.trip.stops || []).length ? "\n" + qsTr("Showing previously fetched details.") : "")
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    visible: root.darwinService && !root.service.cancelled && !root.service.railwayTrackingTrainId
                    text: TransitBoard.serviceBusy
                        ? qsTr("Finding train tracking…")
                        : qsTr("Train tracking is not currently available for this service.")
                }
                Silica.Button {
                    width: parent.width
                    visible: root.darwinService && !root.service.cancelled
                        && !!root.service.railwayTrackingTrainId
                        && !!root.service.railwayTrackingDate
                        && !!root.service.darwinGeneratedAt
                    text: qsTr("Track this train")
                    onClicked: root.railwayTrackingRequested(
                        root.service.railwayTrackingTrainId,
                        root.service.railwayTrackingDate)
                }
                Silica.BackgroundItem {
                    width: parent.width
                    visible: !!root.trip.tripId
                    height: visible ? Math.max(Silica.Theme.itemSizeSmall, travelLabel.height + 2*Silica.Theme.paddingSmall) : 0
                    onClicked: root.showTravelInfo = !root.showTravelInfo
                    Silica.Label {
                        id: travelLabel
                        width: parent.width
                        anchors.verticalCenter: parent.verticalCenter
                        wrapMode: Text.Wrap
                        color: Silica.Theme.highlightColor
                        text: root.showTravelInfo ? qsTr("Hide accessibility and travel information") : qsTr("Accessibility and travel information")
                    }
                }
                Column {
                    width: parent.width; spacing: Silica.Theme.paddingSmall
                    visible: root.showTravelInfo && !!root.trip.tripId
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: root.travelInfo(root.trip.wheelchairAccess) || qsTr("Wheelchair access: information unavailable")
                    }
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: root.travelInfo(root.trip.bicycleCarriage) || qsTr("Bicycle carriage: information unavailable")
                    }
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall
                        text: root.travelInfo(root.trip.reservationStatus) || qsTr("Reservation: information unavailable")
                    }
                    Silica.Label {
                        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                        text: qsTr("Data supplied through Transitous. Confirm access, carriage and booking requirements with the operator before travelling.")
                    }
                }
                Silica.Button {
                    width: parent.width
                    visible: (root.trip.segments || []).some(function(s) { return s.coordinates && s.coordinates.length >= 2 })
                    text: qsTr("Show route on map")
                    onClicked: root.mapRequested(root.trip.segments,root.trip.stops || [],root.service.stopId || "")
                }

                Column {
                    width: parent.width
                    spacing: Silica.Theme.paddingMedium
                    visible: root.darwinService

                    Repeater {
                        model: root.darwinService ? [
                            {
                                title: qsTr("Previous calling points"),
                                groups: root.trip.previous_calling_points || []
                            },
                            {
                                title: qsTr("Selected station"),
                                selected: true
                            },
                            {
                                title: qsTr("Subsequent calling points"),
                                groups: root.trip.subsequent_calling_points || []
                            }
                        ] : []

                        delegate: Column {
                            id: section
                            property var sectionData: modelData

                            width: parent.width
                            spacing: Silica.Theme.paddingSmall

                            Silica.SectionHeader {
                                text: section.sectionData.title
                            }

                            Column {
                                width: parent.width
                                visible: !!section.sectionData.selected
                                spacing: Silica.Theme.paddingSmall

                                Silica.Label {
                                    width: parent.width
                                    color: Silica.Theme.highlightColor
                                    font.weight: M.weightSemiBold
                                    wrapMode: Text.Wrap
                                    text: root.service.stopName || ""
                                }

                                Silica.Label {
                                    width: parent.width
                                    wrapMode: Text.Wrap
                                    text: root.service.scheduledText || ""
                                }
                            }

                            Repeater {
                                model: section.sectionData.groups || []

                                delegate: Column {
                                    id: group
                                    property var groupData: modelData

                                    width: parent.width
                                    spacing: Silica.Theme.paddingSmall

                                    Silica.Label {
                                        width: parent.width
                                        wrapMode: Text.Wrap
                                        color: Silica.Theme.highlightColor

                                        visible:
                                            group.groupData.service_change_required ||
                                            group.groupData.association_cancelled ||
                                            section.sectionData.groups.length > 1

                                        text: [
                                            section.sectionData.groups.length > 1
                                                ? qsTr("Service portion %1").arg(index + 1)
                                                : "",
                                            group.groupData.service_change_required
                                                ? qsTr("Change of service required")
                                                : "",
                                            group.groupData.association_cancelled
                                                ? qsTr("Service portion cancelled")
                                                : ""
                                        ].filter(function(value) {
                                            return value.length > 0
                                        }).join(" · ")
                                    }

                                    Repeater {
                                        model: group.groupData.calling_points || []

                                        delegate: Column {
                                            id: railwayPoint
                                            property var pointData: modelData

                                            width: parent.width
                                            spacing: Silica.Theme.paddingSmall

                                            Row {
                                                width: parent.width
                                                spacing: Silica.Theme.paddingMedium

                                                Silica.Label {
                                                    width: parent.width * 0.23
                                                    text: railwayPoint.pointData.scheduled_text || "—"
                                                    font.strikeout: railwayPoint.pointData.cancelled
                                                    color: Silica.Theme.secondaryColor
                                                }

                                                Column {
                                                    width: Math.max(0,
                                                        parent.width * 0.77 -
                                                        Silica.Theme.paddingMedium)

                                                    Silica.Label {
                                                        width: parent.width
                                                        wrapMode: Text.Wrap
                                                        text: railwayPoint.pointData.name || ""
                                                        font.strikeout:
                                                            railwayPoint.pointData.cancelled
                                                    }

                                                    Silica.Label {
                                                        width: parent.width
                                                        wrapMode: Text.Wrap
                                                        font.pixelSize:
                                                            Silica.Theme.fontSizeExtraSmall

                                                        color: Silica.Theme.secondaryColor

                                                        text: root.darwinPointStatus(
                                                            railwayPoint.pointData)
                                                    }

                                                    Silica.Label {
                                                        width: parent.width
                                                        wrapMode: Text.Wrap
                                                        font.pixelSize:
                                                            Silica.Theme.fontSizeExtraSmall

                                                        visible:
                                                            railwayPoint.pointData.affected_by_diversion

                                                        text: qsTr("Affected by diversion")
                                                    }
                                                }
                                            }

                                            Divider {
                                                width: parent.width
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Silica.Label {
                    width: parent.width
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    visible: !root.darwinService
                    text: qsTr("Calling points · Arrival / departure")
                }

            }
        }
        model: root.darwinService ? [] : (root.trip.stops || [])
        delegate: Item {
            id: point
            property var stop: modelData
            property bool actionsOpen: false
            property bool selected: !!stop.stopId && stop.stopId === root.service.stopId
            width: stops.width
            height: content.height + 2*Silica.Theme.horizontalPageMargin
            Rectangle {
                anchors.fill: parent
                visible: point.selected
                color: Silica.Theme.highlightColor; opacity: 0.10
            }
            Rectangle {
                x: Silica.Theme.horizontalPageMargin+6*M.dp; width: 2*M.dp
                anchors.top: parent.top; anchors.bottom: parent.bottom
                anchors.topMargin: index === 0 ? Silica.Theme.horizontalPageMargin+7*M.dp : 0
                anchors.bottomMargin: index === stops.count-1 ? parent.height-Silica.Theme.horizontalPageMargin-7*M.dp : 0
                color: Fmt.transitServiceColor(root.service)
            }
            Rectangle {
                x: Silica.Theme.horizontalPageMargin; y: Silica.Theme.horizontalPageMargin
                width: 14*M.dp; height: width; radius: width/2
                color: point.selected ? Silica.Theme.highlightColor : Silica.Theme.secondaryColor
                border.color: Fmt.transitServiceColor(root.service)
                border.width: 2*M.dp
            }
            Column {
                id: content
                x: 2*Silica.Theme.horizontalPageMargin+14*M.dp; y: Silica.Theme.horizontalPageMargin
                width: parent.width-x-Silica.Theme.horizontalPageMargin
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeMedium; wrapMode: Text.Wrap
                    text: point.stop.name || ""
                    font.weight: point.selected ? M.weightSemiBold : M.weightMedium
                    font.strikeout: !!point.stop.cancelled
                }
                Silica.Button {
                    width: parent.width
                    visible: typeof point.stop.lat === "number" && typeof point.stop.lng === "number"
                    height: visible ? implicitHeight : 0
                    text: point.actionsOpen ? qsTr("Hide journey options") : qsTr("Journey options")
                    onClicked: point.actionsOpen = !point.actionsOpen
                }
                Column {
                    width: parent.width
                    visible: point.actionsOpen
                    spacing: Silica.Theme.paddingSmall
                    Silica.Button { width: parent.width; text: qsTr("Travel to"); onClicked: root.journeyRequested(point.stop, "to") }
                    Silica.Button { width: parent.width; text: qsTr("Travel from"); onClicked: root.journeyRequested(point.stop, "from") }
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.highlightColor
                    visible: point.selected
                    text: qsTr("Selected stop")
                }
                Row {
                    width: parent.width; spacing: Silica.Theme.paddingMedium
                    Repeater {
                        model: ["arrival","departure"]
                        delegate: Column {
                            width: (content.width-Silica.Theme.paddingMedium)/2
                            Silica.Label {
                                width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                                text: modelData === "arrival" ? qsTr("Arrival") : qsTr("Departure")
                            }
                            Silica.Label {
                                width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor
                                visible: !!point.stop[modelData+"Date"]
                                text: point.stop[modelData+"Date"] ? Qt.formatDate(new Date(point.stop[modelData+"Date"]+"T12:00:00"),"ddd d MMM") : ""
                            }
                            Silica.Label {
                                width: parent.width
                                text: point.stop[modelData+"Scheduled"] || point.stop[modelData+"Text"] || "—"
                                font.strikeout: !!point.stop.cancelled
                            }
                            Silica.Label {
                                width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                                visible: !!point.stop[modelData+"Live"] && !point.stop.cancelled
                                text: qsTr("Expected %1").arg(point.stop[modelData+"Expected"] || "")
                            }
                        }
                    }
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    visible: !!point.stop.platform
                    text: qsTr("Platform %1").arg(point.stop.platform || "")
                }
                Silica.Label {
                    width: parent.width; font.pixelSize: Silica.Theme.fontSizeExtraSmall; wrapMode: Text.Wrap
                    visible: point.stop.cancelled || !point.stop.pickupAllowed || !point.stop.dropoffAllowed
                    text: point.stop.cancelled ? qsTr("Cancelled stop") :
                        !point.stop.pickupAllowed && !point.stop.dropoffAllowed ? qsTr("No boarding or alighting") :
                        !point.stop.pickupAllowed ? qsTr("No boarding") : qsTr("No alighting")
                }
            }
            Divider { anchors.bottom: parent.bottom; width: parent.width }
        }
    }
    Silica.Label {
        id: attribution
        anchors.bottom: parent.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: Silica.Theme.horizontalPageMargin
        font.pixelSize: Silica.Theme.fontSizeExtraSmall; color: Silica.Theme.secondaryColor; wrapMode: Text.Wrap
        text: qsTr("Transitous · Expected times only where available")
    }
}
