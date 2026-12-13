import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal journeyRequested(var stop, string field)
    signal mapRequested(var segments, var stops, string selectedId)
    readonly property var service: TransitBoard.service
    readonly property var trip: TransitBoard.serviceDetails
    property bool showTravelInfo: false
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
    Rectangle { anchors.fill: parent; color: M.surface; MouseArea { anchors.fill: parent } }
    Item {
        id: header
        y: M.topInset
        width: parent.width; height: 56*M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
            iconName: "arrow_back"
            onClicked: root.closed()
        }
        MText {
            anchors.left: back.right; anchors.right: refresh.left
            anchors.verticalCenter: parent.verticalCenter
            variant: "title"; text: qsTr("Service details")
        }
        TextButton {
            id: refresh
            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Refresh"); enabled: !TransitBoard.serviceBusy
            opacity: enabled ? 1 : 0.45
            onClicked: TransitBoard.refreshService()
        }
    }
    Column {
        id: info
        anchors.top: header.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        spacing: M.spacingS
        MText {
            width: parent.width; variant: "title"; wrapMode: Text.WordWrap
            text: root.trip.origin && root.trip.destination ?
                qsTr("%1 → %2").arg(root.trip.origin).arg(root.trip.destination) : (root.service.headsign || "")
        }
        LineBadge {
            label: root.service.lineName || Fmt.transitLabel(root.service.transportMode || "")
            iconName: Fmt.transitIcon(root.service.transportMode || "")
            lineColor: Fmt.hexColor(root.service.lineColor || "", "#225c9b")
            textColor: Fmt.hexColor(root.service.lineTextColor || "", "#ffffff")
            visible: width <= info.width
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            color: M.inkMuted; text: root.trip.agency || root.service.agency || ""
            visible: text.length > 0
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            visible: !!root.service.cancelled
            text: qsTr("Service cancelled")
            font.weight: M.weightSemiBold
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            visible: TransitBoard.serviceBusy || TransitBoard.serviceError.length > 0
            text: TransitBoard.serviceBusy ? qsTr("Loading calling points…") :
                TransitBoard.serviceError + ((root.trip.stops || []).length ? "\n" + qsTr("Showing previously fetched details.") : "")
        }
        TextButton {
            visible: !!root.trip.tripId
            text: root.showTravelInfo ? qsTr("Hide accessibility and travel information") : qsTr("Accessibility and travel information")
            onClicked: root.showTravelInfo=!root.showTravelInfo
        }
        Column {
            width: parent.width; spacing: M.spacingXs
            visible: root.showTravelInfo && !!root.trip.tripId
            MText {
                width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
                text: root.travelInfo(root.trip.wheelchairAccess) || qsTr("Wheelchair access: information unavailable")
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
                text: root.travelInfo(root.trip.bicycleCarriage) || qsTr("Bicycle carriage: information unavailable")
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
                text: root.travelInfo(root.trip.reservationStatus) || qsTr("Reservation: information unavailable")
            }
            MText {
                width: parent.width; wrapMode: Text.WordWrap; variant: "caption"; color: M.inkMuted
                text: qsTr("Data supplied through Transitous. Confirm access, carriage and booking requirements with the operator before travelling.")
            }
        }
        PrimaryButton {
            visible: (root.trip.segments || []).some(function(s) { return s.coordinates && s.coordinates.length >= 2 })
            text: qsTr("Show route on map")
            onClicked: root.mapRequested(root.trip.segments,root.trip.stops || [],root.service.stopId || "")
        }
        MText {
            width: parent.width; variant: "caption"; color: M.inkMuted
            text: qsTr("Calling points · Arrival / departure")
        }
    }
    ListView {
        id: stops
        anchors.top: info.bottom; anchors.topMargin: M.spacingS
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: attribution.top
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: root.trip.stops || []
        delegate: Item {
            id: point
            property var stop: modelData
            property bool actionsOpen: false
            property bool selected: !!stop.stopId && stop.stopId === root.service.stopId
            width: stops.width
            height: content.height + 2*M.spacingM
            Rectangle {
                anchors.fill: parent
                visible: point.selected
                color: M.primary; opacity: 0.10
            }
            Rectangle {
                x: M.spacingM+6*M.dp; width: 2*M.dp
                anchors.top: parent.top; anchors.bottom: parent.bottom
                anchors.topMargin: index === 0 ? M.spacingM+7*M.dp : 0
                anchors.bottomMargin: index === stops.count-1 ? parent.height-M.spacingM-7*M.dp : 0
                color: Fmt.hexColor(root.service.lineColor || "", "#225c9b")
            }
            Rectangle {
                x: M.spacingM; y: M.spacingM
                width: 14*M.dp; height: width; radius: width/2
                color: point.selected ? M.primary : M.surface
                border.color: Fmt.hexColor(root.service.lineColor || "", "#225c9b")
                border.width: 2*M.dp
            }
            Column {
                id: content
                x: 2*M.spacingM+14*M.dp; y: M.spacingM
                width: parent.width-x-M.spacingM
                spacing: M.spacingXs
                MText {
                    width: parent.width; variant: "subtitle"; wrapMode: Text.WordWrap
                    text: point.stop.name || ""
                    font.weight: point.selected ? M.weightSemiBold : M.weightMedium
                    font.strikeout: !!point.stop.cancelled
                }
                TextButton {
                    visible:typeof point.stop.lat==="number" && typeof point.stop.lng==="number"
                    text:point.actionsOpen ? qsTr("Hide journey options") : qsTr("Journey options")
                    onClicked:point.actionsOpen=!point.actionsOpen
                }
                Row {
                    visible:point.actionsOpen
                    spacing:M.spacingS
                    TextButton { text:qsTr("Travel to"); onClicked:root.journeyRequested(point.stop,"to") }
                    TextButton { text:qsTr("Travel from"); onClicked:root.journeyRequested(point.stop,"from") }
                }
                MText {
                    width: parent.width; variant: "caption"; color: M.primary
                    visible: point.selected
                    text: qsTr("Selected stop")
                }
                Row {
                    width: parent.width; spacing: M.spacingS
                    Repeater {
                        model: ["arrival","departure"]
                        delegate: Column {
                            width: (content.width-M.spacingS)/2
                            MText {
                                width: parent.width; variant: "caption"; color: M.inkMuted
                                text: modelData === "arrival" ? qsTr("Arrival") : qsTr("Departure")
                            }
                            MText {
                                width: parent.width; variant: "caption"; color: M.inkMuted
                                visible: !!point.stop[modelData+"Date"]
                                text: point.stop[modelData+"Date"] ? Qt.formatDate(new Date(point.stop[modelData+"Date"]+"T12:00:00"),"ddd d MMM") : ""
                            }
                            MText {
                                width: parent.width
                                text: point.stop[modelData+"Scheduled"] || point.stop[modelData+"Text"] || "—"
                                font.strikeout: !!point.stop.cancelled
                            }
                            MText {
                                width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                                visible: !!point.stop[modelData+"Live"] && !point.stop.cancelled
                                text: qsTr("Expected %1").arg(point.stop[modelData+"Expected"] || "")
                            }
                        }
                    }
                }
                MText {
                    width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                    visible: !!point.stop.platform
                    text: qsTr("Platform %1").arg(point.stop.platform || "")
                }
                MText {
                    width: parent.width; variant: "caption"; wrapMode: Text.WordWrap
                    visible: point.stop.cancelled || !point.stop.pickupAllowed || !point.stop.dropoffAllowed
                    text: point.stop.cancelled ? qsTr("Cancelled stop") :
                        !point.stop.pickupAllowed && !point.stop.dropoffAllowed ? qsTr("No boarding or alighting") :
                        !point.stop.pickupAllowed ? qsTr("No boarding") : qsTr("No alighting")
                }
            }
            Divider { anchors.bottom: parent.bottom; width: parent.width }
        }
    }
    MText {
        id: attribution
        anchors.bottom: parent.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        variant: "caption"; color: M.inkMuted; wrapMode: Text.WordWrap
        text: qsTr("Transitous · Expected times only where available")
    }
}
