import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica

Silica.Page {
    id: root
    allowedOrientations: Silica.Orientation.Portrait
    readonly property bool activePage: status === Silica.PageStatus.Active &&
                                       Qt.application.state === Qt.ApplicationActive
    onActivePageChanged: if (activePage) OfflineMaps.refresh()

    Silica.SilicaFlickable {
        anchors.fill: parent
        contentHeight: contents.height + Silica.Theme.paddingLarge
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            Silica.MenuItem {
                text: qsTr("Check connection")
                enabled: !OfflineMaps.busy
                onClicked: OfflineMaps.refresh()
            }
        }
        Column {
            id: contents
            width: parent.width
            spacing: Silica.Theme.paddingMedium
            Silica.PageHeader { title: qsTr("Offline maps") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                color: Silica.Theme.highlightColor
                text: OfflineMaps.busy ? qsTr("Checking connection…")
                    : OfflineMaps.available ? qsTr("OSM Scout Server connected")
                    : OfflineMaps.checked ? qsTr("Local server unavailable")
                    : qsTr("Connection not checked")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                visible: OfflineMaps.error.length > 0
                text: OfflineMaps.error
                color: Silica.Theme.secondaryColor
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: !OfflineMaps.busy
                text: qsTr("Check connection")
                onClicked: OfflineMaps.refresh()
            }
            Silica.SectionHeader { text: qsTr("Download maps") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                text: qsTr("Open OSM Scout Server and use its Map Manager to download your regions. Include the vector map, geocoder and Valhalla data for offline maps, search and driving directions. Download over Wi-Fi when possible.")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                color: Silica.Theme.secondaryColor
                font.pixelSize: Silica.Theme.fontSizeSmall
                text: qsTr("A successful connection does not confirm that regional maps or routing data are installed. Manage downloads and updates in OSM Scout Server. Ahead cannot access its map manager through Sailjail.")
            }
        }
    }
}
