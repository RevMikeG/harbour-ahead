import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    allowedOrientations: Orientation.Portrait

    property var journey: RailwayJourney.journey
    property bool showTimingPoints: false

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

    function actualTime(report) {
        if (!report || !report.actual_ms)
            return ""

        if (report.timestamp_quality !== "reported")
            return ""

        return Qt.formatDateTime(
            new Date(report.actual_ms), "hh:mm")
    }

    function scheduledTime(point) {
        return formatTime(
            point.public_departure
            || point.public_arrival
            || point.departure
            || point.arrival
            || point.passing)
    }

    function passengerPoint(point) {
        return !!(
            point.public_arrival
            || point.public_departure)
    }

    function visiblePoints() {
        var points = journey.timing_points || []

        if (showTimingPoints)
            return points

        return points.filter(function(point) {
            return page.passengerPoint(point)
        })
    }

    SilicaListView {
        id: journeyList

        anchors.fill: parent
        model: page.visiblePoints()

        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh")

                enabled: !RailwayJourney.journeyBusy

                onClicked:
                    RailwayJourney.refreshJourney()
            }

            MenuItem {
                text: page.showTimingPoints
                    ? qsTr("Show passenger stops")
                    : qsTr("Show all timing points")

                onClicked:
                    page.showTimingPoints =
                        !page.showTimingPoints
            }
        }

        header: Column {
            width: journeyList.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: page.journey.reporting_id
                    || qsTr("Train journey")
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: (page.journey.origin_tiploc || "")
                    + " – "
                    + (page.journey.destination_tiploc || "")

                font.pixelSize: Theme.fontSizeLarge

                wrapMode: Text.WordWrap

                visible: !!page.journey.train_id
            }

            DetailItem {
                label: qsTr("Operating date")
                value: page.journey.operating_date || ""
            }

            DetailItem {
                label: qsTr("Train UID")
                value: page.journey.train_uid || ""
            }

            DetailItem {
                label: qsTr("Last reported location")

                value: page.journey.last_reported_location
                    ? page.journey.last_reported_location.tiploc
                    : qsTr("Not reported")
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: qsTr(
                    "Experimental railway information. "
                    + "Reported locations are not live GPS positions.")

                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: RailwayJourney.journeyError

                visible: text.length > 0

                color: Theme.highlightColor
                wrapMode: Text.WordWrap
            }

            SectionHeader {
                text: page.showTimingPoints
                    ? qsTr("Timing points")
                    : qsTr("Passenger stops")
            }
        }

        delegate: ListItem {
            id: stopItem

            width: journeyList.width

            contentHeight: stopDetails.height
                + 2 * Theme.paddingMedium

            Column {
                id: stopDetails

                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                spacing: Theme.paddingSmall

                Label {
                    width: parent.width

                    text: modelData.tiploc || ""

                    wrapMode: Text.WordWrap
                }

                DetailItem {
                    label: qsTr("Scheduled")
                    value: page.scheduledTime(modelData)
                }

                DetailItem {
                    label: qsTr("Reported arrival")

                    value: page.actualTime(
                        modelData.arrival_report)

                    visible: value.length > 0
                }

                DetailItem {
                    label: qsTr("Reported departure")

                    value: page.actualTime(
                        modelData.departure_report)

                    visible: value.length > 0
                }

                DetailItem {
                    label: qsTr("Reported passing time")

                    value: page.actualTime(
                        modelData.passing_report)

                    visible: value.length > 0
                }

                DetailItem {
                    label: qsTr("Reported platform")

                    value: (
                        modelData.departure_report
                        && modelData.departure_report.platform
                    ) || (
                        modelData.arrival_report
                        && modelData.arrival_report.platform
                    ) || ""

                    visible: value.length > 0
                }

                Repeater {
                    model: modelData.operational_annotations || []

                    Label {
                        width: stopDetails.width

                        text: modelData.type === "cancellation"
                            ? qsTr("Cancellation report — provisional")
                            : qsTr("Operational journey change")

                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: Theme.paddingMedium

        size: BusyIndicatorSize.Small

        running: RailwayJourney.journeyBusy
        visible: running
    }

    Component.onDestruction:
        RailwayJourney.closeJourney()
}
