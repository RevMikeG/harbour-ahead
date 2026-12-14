import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    signal closed()
    signal stopChosen(var stop)
    // ListView headers are instantiated in a separate component scope.
    // Store the query on the page, not as an alias to a header item.
    property string searchText: ""
    property bool preserveNearby: false
    property string submitted: ""
    property string tab: "favourites"
    property bool gpsAvailable: false
    property real gpsLat: 0
    property real gpsLng: 0
    property bool nearbyRequested: false
    function findNearby() {
        if (!gpsAvailable || TransitBoard.nearbyBusy) return
        nearbyRequested=true
        TransitBoard.findNearby(gpsLat,gpsLng)
    }
    Component.onDestruction: if (!root.preserveNearby) TransitBoard.clearNearby()
    function distanceLabel(stop) {
        if (tab!=="nearby" || stop.distanceMeters===undefined) return ""
        var m=stop.distanceMeters
        return AppSettings.units==="imperial" ? (m<160 ? qsTr("%1 yd").arg(Math.round(m/0.9144)) : qsTr("%1 mi").arg((m/1609.344).toFixed(1))) :
               (m<1000 ? qsTr("%1 m").arg(m) : qsTr("%1 km").arg((m/1000).toFixed(1)))
    }
    function submit() {
        if (TransitBoard.searchBusy || root.searchText.trim().length < 2) return
        tab = "search"
        submitted = root.searchText.trim().substring(0, 120)
        if (results.headerItem) results.headerItem.dismissKeyboard()
        Qt.inputMethod.hide()
        TransitBoard.searchStops(submitted)
    }
    Silica.SilicaListView {
        id: results
        anchors.fill: parent
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        header: Column {
            function dismissKeyboard() { field.focus = false }
            width: results.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Public transport stops") }
            Silica.TextField {
                id: field
                width: parent.width
                label: qsTr("Station or stop name")
                placeholderText: qsTr("Station or stop name")
                inputMethodHints: Qt.ImhNoPredictiveText
                text: root.searchText
                onTextChanged: if (root.searchText !== text) root.searchText = text
                // Limit input using the underlying Qt Quick text editor.
                // Silica TextField does not expose maximumLength on all versions.
                Silica.EnterKey.enabled: !TransitBoard.searchBusy && text.trim().length >= 2
                Silica.EnterKey.onClicked: root.submit()
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Search")
                enabled: !TransitBoard.searchBusy && field.text.trim().length >= 2
                onClicked: root.submit()
            }
            Silica.ComboBox {
                width: parent.width
                label: qsTr("Public transport stops")
                currentIndex: root.tab === "favourites" ? 0 : root.tab === "search" ? 1 : 2
                menu: Silica.ContextMenu {
                    Silica.MenuItem { text: qsTr("Favourites"); onClicked: root.tab = "favourites" }
                    Silica.MenuItem { text: qsTr("Search"); onClicked: root.tab = "search" }
                    Silica.MenuItem {
                        text: qsTr("Nearby")
                        onClicked: {
                            root.tab = "nearby"
                            if (!root.nearbyRequested) root.findNearby()
                        }
                    }
                }
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: root.tab === "nearby"
                text: qsTr("Find nearby stops")
                enabled: root.gpsAvailable && !TransitBoard.nearbyBusy
                onClicked: root.findNearby()
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                color: Silica.Theme.secondaryColor
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
            text: root.tab==="nearby" ? (!root.gpsAvailable ? qsTr("Waiting for GPS. You can still search by name.") :
                TransitBoard.nearbyBusy ? qsTr("Finding nearby stops…") :
                TransitBoard.nearbyError.length ? TransitBoard.nearbyError :
                root.nearbyRequested ? qsTr("%1 stops within 2 km").arg(TransitBoard.nearbyStops.length) : qsTr("Find stops near your current location.")) :
                root.tab==="favourites" ? (TransitBoard.favouriteStops.length ? qsTr("Your favourite stations and stops") : qsTr("Save a favourite from any departure board.")) :
                TransitBoard.searchBusy ? qsTr("Finding public transport stops…") :
                !root.submitted.length ? qsTr("Find a station or stop to view its timetable.") :
                TransitBoard.searchError.length ? TransitBoard.searchError :
                qsTr("%1 stops found").arg(TransitBoard.searchResults.length)
            }
            Item { width: 1; height: Silica.Theme.paddingMedium }
        }
        model: root.tab === "nearby" ? (root.nearbyRequested ? TransitBoard.nearbyStops : []) :
               root.tab === "favourites" ? TransitBoard.favouriteStops :
               (root.submitted.length && !TransitBoard.searchBusy ? TransitBoard.searchResults : [])
        delegate: Silica.BackgroundItem {
            id: stopRow
            width: results.width
            height: Math.max(Silica.Theme.itemSizeMedium, labels.height + 2*Silica.Theme.paddingMedium)
            onClicked: {
                if (results.headerItem) results.headerItem.dismissKeyboard()
                Qt.inputMethod.hide()
                root.stopChosen(modelData)
            }
            Icon {
                id: modeIcon
                anchors.left: parent.left
                anchors.leftMargin: Silica.Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                size: Silica.Theme.iconSizeMedium
                color: Silica.Theme.secondaryHighlightColor
                name: Fmt.transitIcon((modelData.modes || [])[0] || "")
            }
            Column {
                id: labels
                anchors.left: modeIcon.right
                anchors.leftMargin: Silica.Theme.paddingMedium
                anchors.right: parent.right
                anchors.rightMargin: Silica.Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: modelData.name || ""
                    color: stopRow.highlighted ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                }
                Silica.Label {
                    width: parent.width
                    visible: text.length > 0
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryHighlightColor
                    text: [root.distanceLabel(modelData), modelData.locality || "", (modelData.modes || []).map(function(mode) { return Fmt.transitLabel(mode) }).join(" · ")].filter(function(s) { return s.length > 0 }).join(" · ")
                }
            }
        }
    }
}
