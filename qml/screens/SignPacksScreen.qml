import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

// Choose countries for offline speed limit and speed camera data
// (see src/SignPacks.h).
Silica.Page {
    id: root
    property var nativePageStack: null
    backNavigation: root.continent.length === 0

    property string filter: ""
    // The continent being browsed; "" shows the list of continents.
    property string continent: ""
    property string errorText: ""

    function fmtSize(bytes) {
        if (bytes >= 1048576) return (bytes / 1048576).toFixed(1) + " MB"
        return Math.max(1, Math.round(bytes / 1024)) + " kB"
    }

    function fmtDate(d) {
        var s = "" + d
        return s.length === 8 ? s.substring(0, 4) + "-" + s.substring(4, 6) + "-" + s.substring(6, 8) : ""
    }

    function continentOf(p) {
        return p.continent || qsTr("Other")
    }

    // Continents with how many countries and downloads each has; typing a
    // name searches all of them, and a chosen continent lists its countries.
    function rows(list, text, chosen) {
        var out = []
        var q = text.toLowerCase()
        var i
        if (q.length > 0 || chosen.length > 0) {
            for (i = 0; i < list.length; i++) {
                if (q.length > 0 ? list[i].name.toLowerCase().indexOf(q) >= 0 : root.continentOf(list[i]) === chosen)
                    out.push(list[i])
            }
            return out
        }
        var seen = {}
        for (i = 0; i < list.length; i++) {
            var c = root.continentOf(list[i])
            if (!seen[c]) {
                seen[c] = {"isContinent": true, "name": c, "total": 0, "installed": 0}
                out.push(seen[c])
            }
            seen[c].total++
            if (list[i].installed)
                seen[c].installed++
        }
        out.sort(function(a, b) { return a.name.localeCompare(b.name) })
        return out
    }

    Component.onCompleted: SignPacks.refreshIndex()

    Connections {
        target: SignPacks
        onError: root.errorText = message
    }

    Silica.SilicaListView {
        id: list
        anchors.fill: parent
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            flickable: list
            Silica.MenuItem {
                text: qsTr("Refresh")
                onClicked: { root.errorText = ""; SignPacks.refreshIndex() }
            }
            Silica.MenuItem {
                text: qsTr("All continents")
                visible: root.continent.length > 0 || root.filter.length > 0
                onClicked: {
                    searchField.text = ""
                    root.continent = ""
                    list.positionViewAtBeginning()
                }
            }
        }
        header: Column {
            width: list.width
            spacing: Silica.Theme.paddingSmall
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader {
                    id: heading
                    title: root.continent.length > 0 ? root.continent : qsTr("Speed limits & camera data")
                }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.continent.length > 0
                    iconName: "arrow_back"
                    elevation: 0
                    bg: "transparent"
                    iconColor: Silica.Theme.primaryColor
                    onClicked: {
                        root.continent = ""
                        searchField.text = ""
                        list.positionViewAtBeginning()
                    }
                }
            }
            Silica.TextField {
                id: searchField
                width: parent.width
                label: qsTr("Country")
                placeholderText: qsTr("Search")
                onTextChanged: root.filter = text
                Silica.EnterKey.onClicked: { focus = false; Qt.inputMethod.hide() }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                visible: SignPacks.status.length > 0 || root.errorText.length > 0
                color: root.errorText.length > 0 ? Silica.Theme.highlightColor : Silica.Theme.secondaryColor
                text: root.errorText.length > 0 ? root.errorText : SignPacks.status
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
                text: qsTr("Press and hold a country to download, update or remove its data.")
                visible: root.continent.length > 0 || root.filter.length > 0
            }
        }
        model: root.rows(SignPacks.packs, root.filter, root.continent)
        delegate: Silica.ListItem {
            id: row
            width: list.width
            contentHeight: Math.max(Silica.Theme.itemSizeMedium, labels.height + 2*Silica.Theme.paddingMedium)
            readonly property bool busy: !modelData.isContinent && modelData.progress >= 0
            menu: modelData.isContinent ? null : countryMenu
            onClicked: {
                if (modelData.isContinent) {
                    searchField.focus = false
                    Qt.inputMethod.hide()
                    root.continent = modelData.name
                    list.positionViewAtBeginning()
                }
            }
            Component {
                id: countryMenu
                Silica.ContextMenu {
                    Silica.MenuItem {
                        text: modelData.installed ? qsTr("Update") : qsTr("Download")
                        visible: !row.busy && (!modelData.installed || modelData.updateAvailable)
                        onClicked: {
                            if (row.busy) return
                            root.errorText = ""
                            SignPacks.download(modelData.id)
                        }
                    }
                    Silica.MenuItem {
                        text: qsTr("Remove")
                        visible: !row.busy && modelData.installed === true
                        onClicked: if (!row.busy && modelData.installed) SignPacks.remove(modelData.id)
                    }
                }
            }
            Column {
                id: labels
                x: Silica.Theme.horizontalPageMargin
                y: Silica.Theme.paddingMedium
                width: row.width - 2*x
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: modelData.name
                }
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryHighlightColor
                    text: modelData.isContinent
                          ? (modelData.total === 1 ? qsTr("1 country") : qsTr("%1 countries").arg(modelData.total))
                            + (modelData.installed > 0 ? ", " + qsTr("%1 downloaded").arg(modelData.installed) : "")
                          : row.busy ? qsTr("Downloading... %1%").arg(Math.round(modelData.progress * 100))
                          : (modelData.installed ? (modelData.updateAvailable ? qsTr("Downloaded - update available") : qsTr("Downloaded")) + " · " : "")
                            + root.fmtSize(modelData.bytes) + (root.fmtDate(modelData.date).length ? " · " + root.fmtDate(modelData.date) : "")
                }
                Silica.ProgressBar {
                    width: parent.width
                    visible: row.busy
                    minimumValue: 0
                    maximumValue: 1
                    value: row.busy ? Math.max(0, Math.min(1, modelData.progress)) : 0
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !modelData.isContinent && !row.busy && (!modelData.installed || modelData.updateAvailable)
                    text: modelData.installed ? qsTr("Update") : qsTr("Download")
                    onClicked: {
                        if (row.busy) return
                        root.errorText = ""
                        SignPacks.download(modelData.id)
                    }
                }
            }
        }
        footer: Column {
            width: list.width
            spacing: Silica.Theme.paddingMedium
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: list.count === 0 && root.filter.length > 0
                wrapMode: Text.Wrap
                color: Silica.Theme.secondaryColor
                text: qsTr("No matching countries")
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
                text: qsTr("Speed limit and speed camera data (c) OpenStreetMap contributors, ODbL. Downloaded packs work offline.")
            }
            Item { width: 1; height: Silica.Theme.paddingLarge }
        }
    }
}
