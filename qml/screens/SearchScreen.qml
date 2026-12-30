import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"
import "../theme/Fmt.js" as Fmt

Silica.Page {
    id: root
    signal placeChosen(var place)
    signal closed()
    signal mapSelectionRequested()
    signal resultsMapRequested(var places, real scrollPosition)
    property bool allowResultsMap: false
    property real savedResultScroll: 0
    signal chargingRequested()
    property bool allowCharging: false
    property bool allowMapSelection: false
    property bool showSavedPlaces: false
    property bool choosingCountry: false
    property bool poiCategoriesOpen: false
    property real nearbyLat: NaN
    property real nearbyLng: NaN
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
        running: root.status === Silica.PageStatus.Active && Qt.application.active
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
                       subtitle: label ? (p.address || p.title) : (p.address === p.title ? "" : (p.address || "")),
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


    Column {
        anchors.fill: parent
        Silica.PageHeader { id: heading; title: qsTr("Search") }
        Silica.TextField {
            id: pill
            width: parent.width
            label: qsTr("Search")
            placeholderText: SearchController.localSearch ? qsTr("Name, address or POI in town") : qsTr("Search")
            text: SearchController.query
            onTextChanged: if (SearchController.query !== text) {
                root.poiCategoriesOpen = false
                SearchController.query = text
            }
            Silica.EnterKey.onClicked: {
                SearchController.submit()
                focus = false
                Qt.inputMethod.hide()
            }
        }

        Silica.SilicaListView {
            id: list
            width: parent.width
            height: Math.max(0, root.height - heading.height - pill.height)
            clip: true
            Silica.VerticalScrollDecorator {}
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.DragAndOvershootBounds
            Component.onCompleted: if (root.savedResultScroll > 0)
                contentY = originY + root.savedResultScroll
            Silica.PullDownMenu {
                flickable: list
                Silica.MenuItem {
                    visible: root.allowMapSelection
                    text: qsTr("Select on map")
                    onClicked: {
                        pill.focus = false
                        Qt.inputMethod.hide()
                        root.mapSelectionRequested()
                    }
                }
                Silica.MenuItem {
                    visible: root.allowCharging
                    text: qsTr("EV charging stations")
                    onClicked: {
                        pill.focus = false
                        Qt.inputMethod.hide()
                        root.chargingRequested()
                    }
                }
                Silica.MenuItem {
                    text: !SearchController.localSearch ? qsTr("Enable offline POI search")
                        : root.poiCategoriesOpen ? qsTr("Hide nearby POIs") : qsTr("Nearby POIs (10 km)")
                    onClicked: {
                        pill.focus = false
                        Qt.inputMethod.hide()
                        if (!SearchController.localSearch) {
                            AppSettings.searchProvider = "local"
                            root.poiCategoriesOpen = SearchController.localSearch
                        } else {
                            root.poiCategoriesOpen = !root.poiCategoriesOpen
                        }
                        list.positionViewAtBeginning()
                    }
                }
            }
            header: Column {
                width: list.width
                Silica.ComboBox {
                    width: parent.width
                    visible: !SearchController.localSearch
                    label: qsTr("Search country")
                    value: root.scopeLabel()
                    menu: Silica.ContextMenu {
                        Repeater {
                            model: [{code: "auto", name: qsTr("Automatic (current country)")},
                                    {code: "all", name: qsTr("Worldwide")}].concat(root.countries)
                            delegate: Silica.MenuItem {
                                text: modelData.name
                                onClicked: {
                                    pill.focus = false
                                    Qt.inputMethod.hide()
                                    SearchController.countryScope = modelData.code
                                }
                            }
                        }
                    }
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: SearchController.localSearch
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    text: qsTr("Downloaded search · OpenStreetMap")
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: SearchController.localSearch && !root.poiCategoriesOpen && SearchController.query.trim().length === 0
                    height: visible ? implicitHeight : 0
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    text: qsTr("For places in another town, try “restaurants in Hamburg” or “Karstadt in Hamburg, Germany” (20 km around the town).")
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.WordWrap
                }
                Column {
                    width: parent.width
                    visible: root.poiCategoriesOpen && SearchController.localSearch
                    Silica.Label {
                        x: Silica.Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        font.pixelSize: Silica.Theme.fontSizeSmall
                        text: qsTr("Within 10 km of the map centre (or last known location).")
                        color: Silica.Theme.secondaryColor
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: [
                            {type: "amenity_fuel", name: qsTr("Petrol stations")},
                            {type: "amenity_parking", name: qsTr("Parking")},
                            {type: "amenity_cafe", name: qsTr("Cafés")},
                            {type: "amenity_restaurant", name: qsTr("Restaurants")},
                            {type: "shop_supermarket", name: qsTr("Supermarkets")},
                            {type: "amenity_pharmacy", name: qsTr("Pharmacies")},
                            {type: "shop_convenience", name: qsTr("Convenience shops")},
                            {type: "amenity_pub", name: qsTr("Pubs")},
                            {type: "tourism_hotel", name: qsTr("Hotels")},
                            {type: "amenity_toilets", name: qsTr("Public toilets")},
                            {type: "amenity_atm", name: qsTr("Cash machines")},
                            {type: "amenity_hospital", name: qsTr("Hospitals")},
                            {type: "railway_station", name: qsTr("Railway stations")},
                            {type: "highway_bus_stop", name: qsTr("Bus stops")},
                            {type: "amenity_place_of_worship", name: qsTr("Places of worship")},
                            {type: "tourism_attraction", name: qsTr("Attractions")},
                            {type: "amenity_charging_station", name: qsTr("EV charging points (offline)")}
                        ]
                        delegate: Silica.BackgroundItem {
                            width: parent.width
                            height: Math.max(Silica.Theme.itemSizeSmall, categoryLabel.implicitHeight + 2*Silica.Theme.paddingMedium)
                            onClicked: {
                                root.poiCategoriesOpen = false
                                pill.focus = false
                                Qt.inputMethod.hide()
                                SearchController.searchNearby(modelData.type, modelData.name, root.nearbyLat, root.nearbyLng)
                                list.positionViewAtBeginning()
                            }
                            Silica.Label {
                                id: categoryLabel
                                x: Silica.Theme.horizontalPageMargin
                                width: parent.width - 2*x
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                                color: parent.highlighted ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: root.allowResultsMap && !root.poiCategoriesOpen
                             && SearchController.query.trim().length > 0
                             && !SearchController.busy && SearchController.results.length > 0
                    height: visible ? implicitHeight : 0
                    text: qsTr("Show results on map")
                    onClicked: {
                        pill.focus = false
                        Qt.inputMethod.hide()
                        root.resultsMapRequested(SearchController.results, Math.max(0, list.contentY - list.originY))
                    }
                }
                Silica.BusyIndicator {
                    anchors.horizontalCenter: parent.horizontalCenter
                    size: Silica.BusyIndicatorSize.Small
                    running: SearchController.busy && !root.poiCategoriesOpen
                    visible: running
                }
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: !root.poiCategoriesOpen && SearchController.query.length > 0 && SearchController.error.length > 0
                    height: visible ? implicitHeight : 0
                    text: SearchController.error
                    wrapMode: Text.WordWrap
                    color: Silica.Theme.secondaryHighlightColor
                }
                Silica.Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: SearchController.query.trim().length >= 3
                         && SearchController.results.length === 0
                         && SearchController.error.length === 0
                         && !SearchController.busy
                         && !SearchController.localSearch
                         && SearchController.countryScope !== "all"
                    height: visible ? implicitHeight : 0
                    text: qsTr("Search worldwide")
                    onClicked: {
                        SearchController.countryScope = "all"
                        SearchController.submit()
                    }
                }
            }
            model: root.poiCategoriesOpen && SearchController.localSearch ? []
                   : SearchController.query.length === 0
                   ? root.destinationRows(AppSettings.home, AppSettings.work, AppSettings.savedPlaces, AppSettings.recents, root.showSavedPlaces)
                   : SearchController.results.map(function(p) {
                       return {place: p, title: p.title, subtitle: p.address === p.title ? "" : (p.address || ""),
                               icon: root.resultIcon(p.resultType), group: ""}
                   })
            delegate: Column {
                width: list.width
                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: Math.max(0, list.width - 2 * Silica.Theme.horizontalPageMargin)
                    visible: modelData.group.length > 0 && (index === 0 || list.model[index - 1].group !== modelData.group)
                    height: visible ? implicitHeight + 2 * Silica.Theme.paddingMedium : 0
                    text: modelData.group
                    color: Silica.Theme.highlightColor
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.Wrap
                }
                Silica.BackgroundItem {
                    id: row
                    width: parent.width
                    height: Math.max(Silica.Theme.itemSizeMedium, labels.height + 2*Silica.Theme.paddingMedium)
                    onClicked: {
                        pill.focus = false
                        Qt.inputMethod.hide()
                        root.placeChosen(modelData.place)
                    }
                    Column {
                        id: labels
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: Silica.Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label {
                            width: parent.width
                            text: modelData.title
                            wrapMode: Text.Wrap
                            color: row.highlighted ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
                        }
                        Silica.Label {
                            width: parent.width
                            visible: text.length > 0
                            height: visible ? implicitHeight : 0
                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                            wrapMode: Text.Wrap
                            color: row.highlighted ? Silica.Theme.secondaryHighlightColor : Silica.Theme.secondaryColor
                            text: modelData.subtitle + (modelData.group === "" && modelData.place.distance !== undefined && modelData.place.distance >= 0
                                  ? (modelData.subtitle.length ? " · " : "") + Fmt.distance(modelData.place.distance, AppSettings.units) : "")
                        }
                    }
                }
            }
        }
    }
}
