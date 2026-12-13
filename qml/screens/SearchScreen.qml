import QtQuick 2.6
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Item {
    id: root
    signal placeChosen(var place)
    signal closed()
    signal mapSelectionRequested()
    signal chargingRequested()
    property bool allowCharging: false
    property bool allowMapSelection: false
    property bool showSavedPlaces: false
    property bool choosingCountry: false
    readonly property var countries: [
        {code: "AUT", name: qsTr("Austria")},
        {code: "BEL", name: qsTr("Belgium")},
        {code: "BGR", name: qsTr("Bulgaria")},
        {code: "HRV", name: qsTr("Croatia")},
        {code: "CYP", name: qsTr("Cyprus")},
        {code: "CZE", name: qsTr("Czechia")},
        {code: "DNK", name: qsTr("Denmark")},
        {code: "EST", name: qsTr("Estonia")},
        {code: "FIN", name: qsTr("Finland")},
        {code: "FRA", name: qsTr("France")},
        {code: "DEU", name: qsTr("Germany")},
        {code: "GRC", name: qsTr("Greece")},
        {code: "HUN", name: qsTr("Hungary")},
        {code: "ISL", name: qsTr("Iceland")},
        {code: "IRL", name: qsTr("Ireland")},
        {code: "ITA", name: qsTr("Italy")},
        {code: "LVA", name: qsTr("Latvia")},
        {code: "LTU", name: qsTr("Lithuania")},
        {code: "LUX", name: qsTr("Luxembourg")},
        {code: "MLT", name: qsTr("Malta")},
        {code: "NLD", name: qsTr("Netherlands")},
        {code: "NOR", name: qsTr("Norway")},
        {code: "POL", name: qsTr("Poland")},
        {code: "PRT", name: qsTr("Portugal")},
        {code: "ROU", name: qsTr("Romania")},
        {code: "SVK", name: qsTr("Slovakia")},
        {code: "SVN", name: qsTr("Slovenia")},
        {code: "ESP", name: qsTr("Spain")},
        {code: "SWE", name: qsTr("Sweden")},
        {code: "CHE", name: qsTr("Switzerland")},
        {code: "TUR", name: qsTr("Türkiye")},
        {code: "GBR", name: qsTr("United Kingdom")},
        {code: "USA", name: qsTr("United States")},
        {code: "CAN", name: qsTr("Canada")},
        {code: "AUS", name: qsTr("Australia")},
        {code: "NZL", name: qsTr("New Zealand")}
    ]
    function countryName(code) {
        for (var i = 0; i < countries.length; ++i)
            if (countries[i].code === code) return countries[i].name
        return code
    }
    function scopeLabel() {
        var scope = SearchController.countryScope
        if (scope === "all") return qsTr("Worldwide")
        if (scope === "auto")
            return SearchController.detectedCountry.length
                    ? qsTr("Automatic: %1").arg(countryName(SearchController.detectedCountry))
                    : qsTr("Automatic (worldwide until located)")
        return countryName(scope)
    }
    Component.onCompleted: SearchController.refreshSearchCountry()
    Timer {
        interval: 30000
        repeat: true
        running: root.visible && Qt.application.active
        onTriggered: SearchController.refreshSearchCountry()
    }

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

        Item {
            id: countryRow
            width: parent.width
            height: 48 * M.dp
            MText {
                anchors.left: parent.left
                anchors.leftMargin: M.spacingM
                anchors.right: arrow.left
                anchors.rightMargin: M.spacingS
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Search in: %1").arg(root.scopeLabel())
                elide: Text.ElideRight
                color: M.primary
            }
            Icon {
                id: arrow
                anchors.right: parent.right
                anchors.rightMargin: M.spacingM
                anchors.verticalCenter: parent.verticalCenter
                name: "expand_more"
                size: 24 * M.dp
                color: M.primary
            }
            MouseArea {
                anchors.fill: parent
                onClicked: { pill.focus = false; Qt.inputMethod.hide(); root.choosingCountry = true }
            }
        }

        ListRow {
            id: mapSelectionRow
            width: parent.width
            visible: root.allowMapSelection
            height: visible ? 52 * M.dp : 0
            iconName: "place"
            title: qsTr("Select on map")
            onClicked: {
                pill.focus = false
                Qt.inputMethod.hide()
                root.mapSelectionRequested()
            }
        }

        ListRow {
            id: chargingRow
            width: parent.width
            visible: root.allowCharging
            height: visible ? 52 * M.dp : 0
            iconName: "place"
            title: qsTr("EV charging stations")
            showChevron: true
            onClicked: {
                pill.focus = false
                Qt.inputMethod.hide()
                root.chargingRequested()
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

        Item {
            id: searchStatus
            width: parent.width
            height: visible ? 44 * M.dp : 0
            visible: SearchController.query.trim().length >= 3
                     && SearchController.results.length === 0
                     && SearchController.error.length === 0
                     && !SearchController.busy
                     && SearchController.countryScope !== "all"
            TextButton {
                anchors.centerIn: parent
                text: qsTr("Search worldwide")
                onClicked: {
                    SearchController.countryScope = "all"
                    SearchController.submit()
                }
            }
        }

        ListView {
            id: list
            width: parent.width
            height: Math.max(0, parent.height - 56 * M.dp - countryRow.height - mapSelectionRow.height - chargingRow.height - searchStatus.height - root.topGap - (errorLabel.visible ? errorLabel.height : 0))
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
    Rectangle {
        anchors.fill: parent
        z: 20
        color: M.bg
        visible: root.choosingCountry
        Column {
            anchors.fill: parent
            Item { width: 1; height: root.topGap }
            TextButton {
                text: qsTr("Back")
                onClicked: root.choosingCountry = false
            }
            MText {
                x: M.spacingM
                text: qsTr("Search country")
                variant: "subtitle"
            }
            ListView {
                width: parent.width
                height: Math.max(0, parent.height - y)
                clip: true
                model: [
                    {code: "auto", name: qsTr("Automatic (current country)")},
                    {code: "all", name: qsTr("Worldwide")}
                ].concat(root.countries)
                delegate: ListRow {
                    width: parent.width
                    title: modelData.name
                    iconName: "place"
                    trailingText: SearchController.countryScope === modelData.code ? "✓" : ""
                    onClicked: {
                        SearchController.countryScope = modelData.code
                        root.choosingCountry = false
                    }
                }
            }
        }
    }

}
