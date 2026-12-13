import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

// Map stays visible through this screen: only a back button and a bottom
// card are drawn, WeGo-style, rather than a full opaque page.
Item {
    id: root
    property var place: ({})
    property bool journeyActions: false
    property bool planningJourney: false
    property bool viaAvailable: false
    signal journeyPointChosen(string field, var place)
    signal directionsClicked(var place)
    signal closed()
    signal chargingDetailsRequested(var station)
    signal transitBoardRequested(var stop, bool arrivals)

    RoundIconButton {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: M.spacingM
        iconName: "arrow_back"
        onClicked: root.closed()
    }

    Card {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: M.spacingM
        height: content.height + M.spacingM * 2

        Column {
            id: content
            width: parent.width - M.spacingM * 2
            x: M.spacingM
            y: M.spacingM
            spacing: M.spacingS

            MText {
                width: parent.width
                variant: "title"
                text: root.place.title || ""
                wrapMode: Text.WordWrap
            }
            MText {
                width: parent.width
                visible: (root.place.address || "").length > 0
                variant: "body"
                color: M.inkMuted
                text: root.place.address || ""
                wrapMode: Text.WordWrap
            }
            MText {
                visible: root.place.distance !== undefined && root.place.distance >= 0
                variant: "caption"
                color: M.inkMuted
                text: Fmt.distance(root.place.distance || 0, AppSettings.units)
            }

            ListRow {
                visible: !!root.place.ocmId
                height: visible ? 64*M.dp : 0
                title: qsTr("Charging station details")
                subtitle: (root.place.operator || "") + (root.place.maxPowerKw > 0 ? " · " + qsTr("%1 kW").arg(root.place.maxPowerKw) : "")
                showChevron: true
                onClicked: root.chargingDetailsRequested(root.place)
            }

            ListRow {
                visible: !!root.place.stopId && root.place.provider === "transitous"
                height: visible ? 52*M.dp : 0
                title: qsTr("Live departures")
                showChevron: true
                onClicked: root.transitBoardRequested(root.place,false)
            }
            ListRow {
                visible: !!root.place.stopId && root.place.provider === "transitous"
                height: visible ? 52*M.dp : 0
                title: qsTr("Live arrivals")
                showChevron: true
                onClicked: root.transitBoardRequested(root.place,true)
            }
            Item { width: 1; height: M.spacingXs }

            ListRow {
                visible: root.journeyActions
                height: visible ? 52 * M.dp : 0
                iconName: "my_location"
                title: qsTr("Set as starting point")
                onClicked: root.journeyPointChosen("from",root.place)
            }
            ListRow {
                visible: root.journeyActions && root.viaAvailable
                height: visible ? 52 * M.dp : 0
                iconName: "place"
                title: qsTr("Add via point")
                onClicked: root.journeyPointChosen("via",root.place)
            }
            PrimaryButton {
                text: root.journeyActions ? qsTr("Set as destination") : qsTr("Directions")
                iconName: "directions"
                onClicked: root.directionsClicked(root.place)
            }

            Row {
                id: actions
                width: parent.width
                spacing: M.spacingXs

                Repeater {
                    model: [qsTr("Set as Home"), qsTr("Set as Work"), qsTr("Save place")]
                    delegate: Item {
                        width: (actions.width - 2 * actions.spacing) / 3
                        height: 48 * M.dp

                        MText {
                            anchors.fill: parent
                            anchors.margins: M.spacingXs
                            text: modelData
                            variant: "button"
                            color: M.primary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.WordWrap
                            elide: Text.ElideNone
                            fontSizeMode: Text.Fit
                            minimumPixelSize: M.sizeCaption
                        }

                        Ripple {
                            rippleColor: Qt.rgba(0, 0, 0, 0.1)
                            onClicked: {
                                if (index === 0)
                                    AppSettings.home = root.place
                                else if (index === 1)
                                    AppSettings.work = root.place
                                else
                                    AppSettings.addSavedPlace(root.place)
                            }
                        }
                    }
                }
            }
        }
    }
}
