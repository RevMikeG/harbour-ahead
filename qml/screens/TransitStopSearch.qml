import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal closed()
    signal stopChosen(var stop)
    property string submitted: ""
    property bool showingFavourites: true
    function submit() {
        if (TransitBoard.searchBusy || field.text.trim().length < 2) return
        showingFavourites = false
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
                label: qsTr("Favourites"); filled: root.showingFavourites
                onClicked: root.showingFavourites=true
            }
            Chip {
                label: qsTr("Search results"); filled: !root.showingFavourites
                onClicked: root.showingFavourites=false
            }
        }
        MText {
            width: parent.width; wrapMode: Text.WordWrap
            color: M.inkMuted
            text: root.showingFavourites ? (TransitBoard.favouriteStops.length ? qsTr("Your favourite stations and stops") : qsTr("Save a favourite from any departure board.")) :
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
        model: root.showingFavourites ? TransitBoard.favouriteStops : (root.submitted.length && !TransitBoard.searchBusy ? TransitBoard.searchResults : [])
        delegate: ListRow {
            width: ListView.view.width
            title: modelData.name
            subtitle: [modelData.locality || "", (modelData.modes || []).map(function(mode) { return Fmt.transitLabel(mode) }).join(" · ")].filter(function(s) { return s.length > 0 }).join(" · ")
            iconName: Fmt.transitIcon((modelData.modes || [])[0] || "")
            showChevron: true
            onClicked: root.stopChosen(modelData)
        }
    }
}
