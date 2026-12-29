import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica

Silica.Page {
    id: root
    allowedOrientations: Silica.Orientation.Portrait

    readonly property bool connected: OfflineMaps.available
    readonly property var managerStatus: OfflineMaps.status
    readonly property bool activePage: status === Silica.PageStatus.Active &&
                                      Qt.application.state === Qt.ApplicationActive
    readonly property bool canChange: connected && !OfflineMaps.busy &&
                                      managerStatus.storageAvailable === true &&
                                      managerStatus.ready === true &&
                                      managerStatus.downloading !== true &&
                                      managerStatus.deleting !== true
    readonly property int updateCount: {
        var n = 0
        var regions = OfflineMaps.regions
        for (var i = 0; i < regions.length; ++i)
            if (regions[i].update) ++n
        return n
    }
    property bool browse: false
    property string filterText: ""

    function filteredRegions(regions, query, allRegions) {
        var rows = []
        var needle = query.trim().toLowerCase()
        for (var i = 0; i < regions.length; ++i) {
            var row = regions[i]
            if (!allRegions && !row.installed && !row.subscribed) continue
            if (needle.length && row.name.toLowerCase().indexOf(needle) < 0) continue
            rows.push(row)
        }
        return rows
    }

    onActivePageChanged: if (activePage) OfflineMaps.refresh()
    Timer {
        interval: 5000
        repeat: true
        running: root.activePage && root.connected &&
                 (root.managerStatus.downloading === true || root.managerStatus.deleting === true)
        onTriggered: if (!OfflineMaps.busy) OfflineMaps.refresh()
    }

    Silica.SilicaListView {
        id: list
        anchors.fill: parent
        clip: true
        model: root.filteredRegions(OfflineMaps.regions, root.filterText, root.browse)
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            Silica.MenuItem {
                text: qsTr("Refresh status")
                enabled: !OfflineMaps.busy
                onClicked: OfflineMaps.refresh()
            }
        }

        header: Column {
            width: list.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Offline maps") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                color: Silica.Theme.highlightColor
                text: OfflineMaps.busy ? qsTr("Reading map manager…")
                    : !root.connected ? qsTr("Map manager unavailable")
                    : !root.managerStatus.storageAvailable ? qsTr("Map storage not configured")
                    : root.managerStatus.downloading ? qsTr("OSM Scout Server is downloading")
                    : root.managerStatus.deleting ? qsTr("OSM Scout Server is removing files")
                    : qsTr("OSM Scout Server connected")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: OfflineMaps.error.length > 0
                wrapMode: Text.WordWrap
                color: Silica.Theme.secondaryColor
                text: OfflineMaps.error
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.WordWrap
                color: Silica.Theme.secondaryColor
                font.pixelSize: Silica.Theme.fontSizeSmall
                text: !root.connected || !root.managerStatus.storageAvailable
                    ? qsTr("Start OSM Scout Server and configure its map storage and data profile. If this interface is unavailable, manage downloads in that app, then refresh here.")
                    : qsTr("Map data is shared with OSM Scout Server and other clients. Region sizes are dataset estimates in MiB, not measured disk usage. Download over Wi-Fi when possible.")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: root.connected && root.managerStatus.downloading === true &&
                         OfflineMaps.progress.length > 0
                wrapMode: Text.WordWrap
                text: OfflineMaps.progress
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Silica.Theme.horizontalPageMargin
                visible: root.connected
                enabled: root.canChange
                text: qsTr("Check for map updates")
                onClicked: OfflineMaps.checkUpdates()
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Silica.Theme.horizontalPageMargin
                visible: root.connected && root.managerStatus.missing === true
                enabled: root.canChange
                text: qsTr("Download subscribed maps")
                onClicked: OfflineMaps.download()
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Silica.Theme.horizontalPageMargin
                visible: root.connected && root.updateCount > 0
                enabled: root.canChange
                text: qsTr("Download reported updates (%1)").arg(root.updateCount)
                onClicked: OfflineMaps.applyUpdates()
            }
            Silica.TextSwitch {
                width: parent.width
                visible: root.connected
                text: qsTr("Browse available regions")
                checked: root.browse
                onClicked: root.browse = checked
            }
            Silica.SearchField {
                text: root.filterText
                onTextChanged: root.filterText = text
                width: parent.width
                visible: root.connected
                placeholderText: qsTr("Find a region")
            }
            Silica.SectionHeader {
                visible: root.connected
                text: root.browse ? qsTr("Map catalogue") : qsTr("Installed and subscribed")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: root.connected && list.count === 0
                wrapMode: Text.WordWrap
                color: Silica.Theme.secondaryColor
                text: root.browse ? qsTr("No matching regions. Check for map updates to retrieve the catalogue.")
                                  : qsTr("No matching installed or subscribed regions.")
            }
        }

        delegate: Item {
            id: region
            width: list.width
            height: detail.height + 2 * Silica.Theme.paddingMedium
            readonly property var rowData: modelData
            Column {
                id: detail
                x: Silica.Theme.horizontalPageMargin
                y: Silica.Theme.paddingMedium
                width: parent.width - 2*x
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: region.rowData.name
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: Silica.Theme.secondaryColor
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    text: (region.rowData.installed ? qsTr("Available on device")
                        : region.rowData.subscribed ? qsTr("Subscribed — not yet available")
                        : qsTr("Available to subscribe"))
                        + (region.rowData.update ? " · " + qsTr("Update reported") : "")
                        + (region.rowData.size ? " · " + qsTr("%1 MiB").arg(region.rowData.size) : "")
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: region.rowData.provided && !region.rowData.subscribed && !region.rowData.installed
                    enabled: root.canChange
                    text: qsTr("Subscribe")
                    onClicked: OfflineMaps.subscribe(region.rowData.id)
                }
            }
        }

        footer: Silica.Label {
            x: Silica.Theme.horizontalPageMargin
            width: list.width - 2*x
            visible: root.connected
            wrapMode: Text.WordWrap
            font.pixelSize: Silica.Theme.fontSizeSmall
            color: Silica.Theme.secondaryColor
            text: qsTr("To unsubscribe, remove downloaded files, or change map storage, use OSM Scout Server’s Map Manager. Ahead does not delete shared maps.")
        }
    }
}
