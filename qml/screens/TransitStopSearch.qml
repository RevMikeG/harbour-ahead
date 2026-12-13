import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal stopChosen(var stop)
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
    Component.onDestruction: TransitBoard.clearNearby()
    function distanceLabel(stop) {
        if (tab!=="nearby" || stop.distanceMeters===undefined) return ""
        var m=stop.distanceMeters
        return AppSettings.units==="imperial" ? (m<160 ? qsTr("%1 yd").arg(Math.round(m/0.9144)) : qsTr("%1 mi").arg((m/1609.344).toFixed(1))) :
               (m<1000 ? qsTr("%1 m").arg(m) : qsTr("%1 km").arg((m/1000).toFixed(1)))
    }
    function submit() {
        if (TransitBoard.searchBusy || field.text.trim().length < 2) return
        tab = "search"
        submitted = field.text.trim()
        field.focus = false
        Qt.inputMethod.hide()
        TransitBoard.searchStops(submitted)
    }
    Rectangle { anchors.fill: parent; color: M.surface; MouseArea { anchors.fill: parent } }
    Item {
        id: header
        y: M.topInset
        width: parent.width; height: 56*M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            iconName: "arrow_back"
            onClicked: root.closed()
        }
        MText {
            anchors.left: back.right; anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            variant: "title"; text: qsTr("Public transport stops")
        }
    }
    Column {
        id: controls
        anchors.top: header.bottom
        anchors.left: parent.left; anchors.right: parent.right
        anchors.margins: M.spacingM
        spacing: M.spacingS
        Rectangle {
            width: parent.width; height: 48*M.dp
            radius: 6*M.dp
            color: M.surface
            border.color: M.outline
            TextInput {
                id: field
                anchors.fill: parent; anchors.margins: M.spacingS
                verticalAlignment: TextInput.AlignVCenter
                font.family: M.fontFamily; font.pixelSize: M.sizeBody
                color: M.ink; clip: true; maximumLength: 120
                inputMethodHints: Qt.ImhNoPredictiveText
                onAccepted: root.submit()
            }
            MText {
                anchors.left: field.left; anchors.verticalCenter: parent.verticalCenter
                visible: !field.text.length && !field.activeFocus
                color: M.inkMuted; text: qsTr("Station or stop name")
            }
        }
        PrimaryButton {
            text: qsTr("Search")
            enabled: !TransitBoard.searchBusy && field.text.trim().length >= 2
            onClicked: root.submit()
        }
        Row {
            spacing: M.spacingS
            Chip {
                label: qsTr("Favourites"); filled: root.tab==="favourites"
                onClicked: root.tab="favourites"
            }
            Chip {
                label: qsTr("Search"); filled: root.tab==="search"
                onClicked: root.tab="search"
            }
            Chip {
                label: qsTr("Nearby"); filled: root.tab==="nearby"
                onClicked: { root.tab="nearby"; if (!root.nearbyRequested) root.findNearby() }
            }
        }
        TextButton {
            visible:root.tab==="nearby"
            text:qsTr("Find nearby stops")
            enabled:root.gpsAvailable && !TransitBoard.nearbyBusy
            onClicked:root.findNearby()
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            color: M.inkMuted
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
    }
    ListView {
        anchors.top: controls.bottom; anchors.topMargin: M.spacingS
        anchors.left: parent.left; anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true; boundsBehavior: Flickable.StopAtBounds
        model: root.tab==='nearby' ? (root.nearbyRequested ? TransitBoard.nearbyStops : []) : root.tab==='favourites' ? TransitBoard.favouriteStops : (root.submitted.length && !TransitBoard.searchBusy ? TransitBoard.searchResults : [])
        delegate: ListRow {
            width: ListView.view.width
            title: modelData.name
            subtitle: [root.distanceLabel(modelData),modelData.locality || "", (modelData.modes || []).map(function(mode) { return Fmt.transitLabel(mode) }).join(" · ")].filter(function(s) { return s.length > 0 }).join(" · ")
            iconName: Fmt.transitIcon((modelData.modes || [])[0] || "")
            showChevron: true
            onClicked: root.stopChosen(modelData)
        }
    }
}
