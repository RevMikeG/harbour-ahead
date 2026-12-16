import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    allowedOrientations: Orientation.Portrait

    property string searchText: ""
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

    SilicaListView {
        id: resultsView

        anchors.fill: parent
        model: RailwayJourney.results

        PullDownMenu {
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

                text: RailwayJourney.searchError

                visible: text.length > 0

                wrapMode: Text.WordWrap

                color: Theme.highlightColor
            }

            SectionHeader {
                text: qsTr("Search results")

                visible: RailwayJourney.searchCompleted
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: RailwayJourney.searchCompleted
                    && RailwayJourney.results.length === 0

                text: qsTr("No matching trains found")

                color: Theme.secondaryColor

                wrapMode: Text.WordWrap
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: RailwayJourney.truncated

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

                    font.pixelSize: Theme.fontSizeExtraSmall

                    color: Theme.secondaryHighlightColor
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
