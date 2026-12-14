import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    property var place: ({})
    property bool journeyActions: false
    property bool planningJourney: false
    property bool viaAvailable: false
    property bool preserveForMap: false
    signal dismissed()
    signal mapRequested()
    signal journeyPointChosen(string field, var place)
    signal directionsClicked(var place)
    signal closed()
    signal chargingDetailsRequested(var station)
    signal transitBoardRequested(var stop, bool arrivals)
    Component.onDestruction: if (!preserveForMap) dismissed()

    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.height + Silica.Theme.paddingLarge
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            flickable: flick
            Silica.MenuItem { text: qsTr("Set as Home"); onClicked: AppSettings.home = root.place }
            Silica.MenuItem { text: qsTr("Set as Work"); onClicked: AppSettings.work = root.place }
            Silica.MenuItem { text: qsTr("Save place"); onClicked: AppSettings.addSavedPlace(root.place) }
        }
        Column {
            id: body
            width: flick.width
            spacing: Silica.Theme.paddingMedium
            Silica.PageHeader { title: qsTr("Place details") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                font.pixelSize: Silica.Theme.fontSizeLarge
                text: root.place.title || ""; wrapMode: Text.Wrap
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                visible: text.length > 0
                text: root.place.address === root.place.title ? "" : root.place.address || ""
                color: Silica.Theme.secondaryColor; wrapMode: Text.Wrap
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                visible: root.place.distance !== undefined && root.place.distance >= 0
                text: Fmt.distance(root.place.distance || 0, AppSettings.units)
                color: Silica.Theme.secondaryColor
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("View on map")
                enabled: typeof root.place.lat === "number" && typeof root.place.lng === "number"
                onClicked: root.mapRequested()
            }
            Repeater {
                model: [
                    {show:!!root.place.ocmId, text:qsTr("Charging station details"), action:"charging"},
                    {show:!!root.place.stopId && root.place.provider==="transitous",text:qsTr("Live departures"),action:"departures"},
                    {show:!!root.place.stopId && root.place.provider==="transitous",text:qsTr("Live arrivals"),action:"arrivals"},
                    {show:root.journeyActions,text:qsTr("Set as starting point"),action:"from"},
                    {show:root.journeyActions && root.viaAvailable,text:qsTr("Add via point"),action:"via"}
                ]
                delegate: Silica.BackgroundItem {
                    width: body.width
                    visible: modelData.show
                    height: visible ? Math.max(Silica.Theme.itemSizeMedium, rowLabel.height + 2*Silica.Theme.paddingSmall) : 0
                    onClicked: {
                        if (modelData.action==="charging") root.chargingDetailsRequested(root.place)
                        else if (modelData.action==="departures" || modelData.action==="arrivals") root.transitBoardRequested(root.place,modelData.action==="arrivals")
                        else root.journeyPointChosen(modelData.action,root.place)
                    }
                    Silica.Label {
                        id: rowLabel
                        x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x
                        anchors.verticalCenter: parent.verticalCenter
                        wrapMode: Text.Wrap; text: modelData.text
                    }
                }
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.journeyActions ? qsTr("Set as destination") : qsTr("Directions")
                onClicked: root.directionsClicked(root.place)
            }
        }
    }
}
