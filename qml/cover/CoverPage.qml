import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../theme/Fmt.js" as Fmt

CoverBackground {
    id: cover

    readonly property var selected: TripPlanner ? TripPlanner.selected : ({})
    readonly property bool hasRoute: selected && Object.keys(selected).length > 0
    readonly property bool navigating: Navigator && (Navigator.state === "guiding" || Navigator.state === "waitingForGps")
    readonly property bool waitingGps: navigating && Navigator.state === "waitingForGps"
    readonly property bool transitRide: navigating && !waitingGps && Navigator.mode === "transit" && Navigator.transitPhase !== "walk"
    readonly property bool warning: navigating && (Navigator.offRoute || Navigator.rerouting || Navigator.hurry || Navigator.missedConnection)
    readonly property string statusText: !navigating ? "" : waitingGps ? qsTr("Waiting for GPS…")
        : Navigator.rerouting ? qsTr("Updating route…")
        : Navigator.offRoute ? qsTr("Off route")
        : Navigator.mode === "transit" && Navigator.missedConnection ? qsTr("Missed connection")
        : Navigator.mode === "transit" && Navigator.hurry ? qsTr("Hurry")
        : ""
    readonly property var turn: navigating && !waitingGps && !transitRide
        ? Fmt.turnSymbol(Navigator.maneuverAction, Navigator.maneuverDirection, Navigator.junctionGuidance)
        : ({name:"directions", mirror:false})
    readonly property string symbol: !navigating ? (hasRoute ? Fmt.modeIcon(selected.mode) : "directions")
        : waitingGps ? "my_location"
        : transitRide ? Fmt.transitIcon(Navigator.transportMode) : turn.name
    readonly property string primaryText: !navigating ? (hasRoute ? Fmt.duration(selected.duration) : "Ahead")
        : waitingGps ? qsTr("Waiting for GPS…")
        : transitRide ? (Navigator.transitPhase === "wait"
            ? (Navigator.secondsToDeparture <= 0 ? qsTr("Departing now") : Fmt.duration(Navigator.secondsToDeparture))
            : Navigator.transitPhase === "alight" ? qsTr("Get off next")
            : qsTr("%1 stops").arg(Navigator.stopsRemaining))
        : Fmt.distance(Navigator.distanceToManeuver, AppSettings.units)
    readonly property string secondaryText: !navigating ? (hasRoute && selected.arrivalText ? qsTr("Arrive ") + selected.arrivalText : "")
        : waitingGps ? ""
        : transitRide ? (Navigator.lineName || Fmt.transitLabel(Navigator.transportMode))
        : ""
    readonly property string journeyText: navigating && !waitingGps && Navigator.arrivalText
        ? qsTr("Arrive ") + Navigator.arrivalText : ""
    readonly property string remainingText: navigating && !waitingGps && !transitRide && Navigator.remainingDistance > 0
        ? qsTr("%1 left").arg(Fmt.distance(Navigator.remainingDistance, AppSettings.units)) : ""

    // Bind directly to the navigation model. No extra timers, GPS requests,
    // map rendering or network activity are introduced by the cover.
    // Keep the native ambience visible in every state.
    Column {
        id: content
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 2 * Theme.paddingMedium)
        spacing: Theme.paddingSmall
        // Compact text and symbols adapt to both Sailfish cover sizes.
        readonly property bool compact: cover.height < 9 * Theme.fontSizeSmall

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: cover.symbol
            size: Math.min(content.width, content.compact ? Theme.iconSizeMedium : Theme.iconSizeLarge)
            color: cover.warning || (cover.transitRide && Navigator.transitPhase === "alight")
                ? Theme.highlightColor : Theme.primaryColor
            transform: Scale {
                origin.x: parent.width / 2
                xScale: cover.navigating && !cover.waitingGps && !cover.transitRide && cover.turn.mirror ? -1 : 1
            }
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            text: cover.primaryText
            color: Theme.primaryColor
            font.pixelSize: content.compact ? Theme.fontSizeSmall : Theme.fontSizeMedium
            font.bold: cover.navigating || cover.hasRoute
        }
        Label {
            width: parent.width
            visible: text.length > 0
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: cover.secondaryText
            color: Theme.secondaryHighlightColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
        Label {
            width: parent.width
            visible: text.length > 0 && text !== cover.primaryText
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: cover.statusText
            color: Theme.highlightColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
        Label {
            width: parent.width
            visible: text.length > 0 && !content.compact
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: cover.remainingText
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
        Label {
            width: parent.width
            visible: text.length > 0
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: cover.journeyText
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }
    }

    // Deliberately no cover actions that could alter an active journey or
    // bypass the passenger-confirmation and GPS safeguards.
}
