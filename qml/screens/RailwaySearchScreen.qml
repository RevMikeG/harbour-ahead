import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    allowedOrientations: Orientation.Portrait

    property string searchText: ""
    property string selectedTab: "recent"
    property date operatingDate: new Date()

    signal trainChosen(string trainId, string operatingDate)

    function dateString() {
        return Qt.formatDate(
            operatingDate, "yyyy-MM-dd")
    }

    function executeSearch() {
        if (resultsView.headerItem)
            resultsView.headerItem.dismissKeyboard()

        Qt.inputMethod.hide()

        page.selectedTab = "search"

        RailwayJourney.search(
            page.searchText.trim(),
            dateString())
    }

    function formatTime(value) {
        if (!value)
            return ""

        var text = String(value)

        if (/^[0-9]{4}H?$/.test(text))
            return text.substring(0, 2)
                + ":" + text.substring(2, 4)
                + (text.length === 5 ? "½" : "")

        return text
    }

    function locationName(location) {
        if (!location)
            return qsTr("Unknown location")

        return location.name || location.tiploc
    }

    RemorsePopup {
        id: clearCacheRemorse
    }

    SilicaListView {
        id: resultsView

        anchors.fill: parent
        model: page.selectedTab === "recent"
            ? RailwayJourney.recentJourneys
            : RailwayJourney.results

        PullDownMenu {
            MenuItem {
                text: qsTr("Clear saved journeys")

                enabled:
                    RailwayJourney.recentJourneys.length > 0

                onClicked: clearCacheRemorse.execute(
                    qsTr("Clearing saved journeys"),
                    function() {
                        RailwayJourney.clearJourneyCache()
                    })
            }

            MenuItem {
                text: qsTr("Today")

                onClicked: {
                    page.operatingDate = new Date()
                    RailwayJourney.clearSearch()
                }
            }

            MenuItem {
                text: qsTr("Search again")

                enabled: page.searchText.trim().length >= 4
                    && !RailwayJourney.searchBusy

                onClicked: page.executeSearch()
            }
        }

        header: Column {
            function dismissKeyboard() {
                searchField.focus = false
            }
            width: resultsView.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Find a train")
            }

            TextField {
                id: searchField

                text: page.searchText

                onTextChanged: {
                    if (page.searchText !== text) {
                        page.searchText = text
                        RailwayJourney.clearSearch()
                    }
                }

                width: parent.width

                label: qsTr("Train number or UID")

                placeholderText: qsTr(
                    "Reporting number or train UID")

                inputMethodHints: Qt.ImhNoPredictiveText
                    | Qt.ImhNoAutoUppercase

                EnterKey.iconSource:
                    "image://theme/icon-m-search"

                EnterKey.enabled:
                    text.trim().length >= 4

                EnterKey.onClicked:
                    page.executeSearch()
            }

            ValueButton {
                width: parent.width

                label: qsTr("Operating date")

                value: Qt.formatDate(
                    page.operatingDate,
                    Qt.DefaultLocaleLongDate)

                onClicked: {
                    var dialog = pageStack.push(
                        "Sailfish.Silica.DatePickerDialog",
                        {
                            date: page.operatingDate
                        })

                    dialog.accepted.connect(function() {
                        page.operatingDate = dialog.date
                        RailwayJourney.clearSearch()
                    })
                }
            }

            Button {
                anchors.horizontalCenter:
                    parent.horizontalCenter

                text: qsTr("Search")

                enabled:
                    page.searchText.trim().length >= 4
                    && !RailwayJourney.searchBusy

                onClicked: page.executeSearch()
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: page.selectedTab === "search"
                    ? RailwayJourney.searchError : ""

                visible: text.length > 0

                wrapMode: Text.WordWrap

                color: Theme.highlightColor
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("View UID timetable")
                enabled: /^[A-Za-z0-9]{6}$/.test(page.searchText.trim())
                    && !RailwayJourney.searchBusy
                onClicked: {
                    if (resultsView.headerItem)
                        resultsView.headerItem.dismissKeyboard()
                    Qt.inputMethod.hide()
                    page.trainChosen(page.searchText.trim().toUpperCase(), page.dateString())
                }
            }

            ComboBox {
                width: parent.width

                label: qsTr("Railway journeys")

                currentIndex:
                    page.selectedTab === "recent" ? 0 : 1

                menu: ContextMenu {
                    MenuItem {
                        text: qsTr("Recent journeys")
                        onClicked: page.selectedTab = "recent"
                    }

                    MenuItem {
                        text: qsTr("Search results")
                        onClicked: page.selectedTab = "search"
                    }
                }
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: page.selectedTab === "recent"
                    && RailwayJourney.recentJourneys.length === 0

                text: qsTr("Viewed train journeys will appear here and remain available offline.")

                color: Theme.secondaryColor
                wrapMode: Text.Wrap
            }

            SectionHeader {
                text: qsTr("Search results")

                visible: page.selectedTab === "search"
                    && RailwayJourney.searchCompleted
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: page.selectedTab === "search"
                    && RailwayJourney.searchCompleted
                    && RailwayJourney.results.length === 0

                text: qsTr("No matching trains found")

                color: Theme.secondaryColor

                wrapMode: Text.WordWrap
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: page.selectedTab === "search"
                    && RailwayJourney.truncated

                text: qsTr(
                    "Additional matching services are available")

                color: Theme.secondaryColor

                wrapMode: Text.WordWrap
            }
        }

        delegate: ListItem {
            id: trainItem

            contentHeight: trainDetails.height
                + 2 * Theme.paddingMedium

            width: resultsView.width

            Column {
                id: trainDetails

                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                spacing: Theme.paddingSmall

                Label {
                    width: parent.width

                    text: page.locationName(modelData.origin)
                        + " – "
                        + page.locationName(modelData.destination)

                    color: trainItem.highlighted
                        ? Theme.highlightColor
                        : Theme.primaryColor

                    wrapMode: Text.WordWrap
                }

                Label {
                    width: parent.width

                    text: page.formatTime(
                        modelData.scheduled_departure)
                        + " – "
                        + page.formatTime(
                            modelData.scheduled_arrival)

                    font.pixelSize: Theme.fontSizeSmall

                    color: Theme.secondaryColor
                }

                Label {
                    width: parent.width

                    text: (modelData.reporting_number || "")
                        + " · "
                        + (modelData.train_uid || "")
                        + (modelData.cached
                            ? " · " + modelData.operating_date
                            : "")

                    font.pixelSize: Theme.fontSizeExtraSmall

                    color: Theme.secondaryHighlightColor
                }
                Label {
                    width: parent.width

                    visible: !!modelData.cached

                    text: qsTr("Available offline")

                    color: Theme.secondaryHighlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }

            onClicked: page.trainChosen(
                modelData.train_id,
                modelData.operating_date)
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.left: parent.left
        anchors.top: parent.top

        anchors.margins: Theme.paddingMedium

        size: BusyIndicatorSize.Small

        running: RailwayJourney.searchBusy

        visible: running
    }

    Component.onDestruction:
        RailwayJourney.clearSearch()
}
