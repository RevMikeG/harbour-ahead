import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal placeChosen(var place)
    signal closed()
    property bool showSavedPlaces: false

    function destinationRows(home, work, saved, recents, includeSaved) {
        var rows = []
        var seen = {}
        function key(p) { return String(p.lat) + ":" + String(p.lng) + ":" + (p.title || "") }
        function add(p, label, icon, group, deduplicate) {
            if (!p || !p.title) return
            var k = key(p)
            if (deduplicate && seen[k]) return
            seen[k] = true
            rows.push({place: p, title: label || p.title,
                       subtitle: label ? (p.address || p.title) : (p.address || ""),
                       icon: icon, group: group})
        }
        if (includeSaved) {
            var group = qsTr("Saved places")
            add(home, qsTr("Home"), "home", group, false)
            add(work, qsTr("Work"), "work", group, false)
            for (var i = 0; i < saved.length; ++i)
                add(saved[i], "", "place", group, true)
        }
        for (var j = 0; j < recents.length; ++j)
            add(recents[j], "", "history", qsTr("Recent"), includeSaved)
        return rows
    }

    function resultIcon(resultType) {
        if (resultType === "place") return "place"
        if (resultType === "street") return "directions"
        return "search"
    }

    Rectangle { anchors.fill: parent; color: M.bg }

    // About 1 cm of breathing room above the search field.
    readonly property real topGap: M.topInset

    Column {
        anchors.fill: parent

        Item { width: 1; height: root.topGap }

        Item {
            width: parent.width
            height: 56 * M.dp
            SearchPill {
                id: pill
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: M.spacingM
                anchors.rightMargin: M.spacingM
                editable: true
                showBack: true
                text: SearchController.query
                onTextChanged: SearchController.query = text
                onSubmitted: SearchController.submit()
                onBackClicked: root.closed()
                onCleared: SearchController.query = ""
                Component.onCompleted: text = SearchController.query
            }
        }

        MText {
            id: errorLabel
            visible: SearchController.query.length > 0 && SearchController.error.length > 0
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: M.spacingM
            text: SearchController.error
            color: M.bad
            wrapMode: Text.WordWrap
        }

        ListView {
            id: list
            width: parent.width
            height: Math.max(0, parent.height - 56 * M.dp - root.topGap - (errorLabel.visible ? errorLabel.height : 0))
            clip: true
            model: SearchController.query.length === 0
                   ? root.destinationRows(AppSettings.home, AppSettings.work, AppSettings.savedPlaces, AppSettings.recents, root.showSavedPlaces)
                   : SearchController.results.map(function(p) {
                       return {place: p, title: p.title, subtitle: p.address || "",
                               icon: root.resultIcon(p.resultType), group: ""}
                   })
            // Keep the headings inside the scrollable list, including on small screens.
            delegate: Column {
                width: list.width
                MText {
                    width: parent.width - 2 * M.spacingM
                    x: M.spacingM
                    height: visible ? implicitHeight + M.spacingS : 0
                    visible: modelData.group.length > 0 && (index === 0 || list.model[index - 1].group !== modelData.group)
                    text: modelData.group
                    variant: "caption"
                    color: M.inkMuted
                    verticalAlignment: Text.AlignVCenter
                }
                ListRow {
                    width: parent.width
                    iconName: modelData.icon
                    iconBg: M.surfaceVariant
                    title: modelData.title
                    subtitle: modelData.subtitle
                    trailingText: modelData.place.distance !== undefined && modelData.place.distance >= 0 ? Fmt.distance(modelData.place.distance, AppSettings.units) : ""
                    onClicked: root.placeChosen(modelData.place)
                }
            }
        }
    }
}
