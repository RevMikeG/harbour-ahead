import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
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

    Rectangle {
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        radius: M.radiusCard
        MouseArea { anchors.fill: parent }
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: M.spacingM
        height: Math.min(content.height + M.spacingM * 2, Math.max(0, root.height - Silica.Theme.itemSizeMedium - 2*Silica.Theme.paddingLarge))
        Silica.SilicaFlickable {
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: content.height + M.spacingM * 2
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            Silica.VerticalScrollDecorator {}
        Column {
            id: content
            width: parent.width - M.spacingM * 2
            x: M.spacingM
            y: M.spacingM
            spacing: M.spacingS

            Silica.Label {
                width: parent.width
                font.pixelSize: Silica.Theme.fontSizeLarge
                text: root.place.title || ""
                wrapMode: Text.WordWrap
            }
            Silica.Label {
                width: parent.width
                visible: (root.place.address || "").length > 0
                font.pixelSize: Silica.Theme.fontSizeSmall
                color: Silica.Theme.secondaryColor
                text: root.place.address || ""
                wrapMode: Text.WordWrap
            }
            Silica.Label {
                visible: root.place.distance !== undefined && root.place.distance >= 0
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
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
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.journeyActions ? qsTr("Set as destination") : qsTr("Directions")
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

                        Silica.Label {
                            anchors.fill: parent
                            anchors.margins: M.spacingXs
                            text: modelData
                            font.pixelSize: Silica.Theme.fontSizeSmall
                            color: Silica.Theme.highlightColor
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
}
