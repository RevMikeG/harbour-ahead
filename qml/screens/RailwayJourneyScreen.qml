import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    allowedOrientations: Orientation.Portrait

    property var journey: RailwayJourney.journey
    readonly property bool timetableOnly: journey.status === "timetable_only"
    property bool showTimingPoints: true
    property bool showWorkingTimes: true
    readonly property bool hasJourney: !!journey.train_id || timetableOnly

    property bool automaticRefresh: true

    property double currentTimeMs:
        new Date().getTime()

    readonly property double dataAgeSeconds:
        journey.generated_ms
            ? Math.max(0,
                (currentTimeMs - journey.generated_ms) / 1000)
            : -1

    readonly property bool staleData:
        !timetableOnly && dataAgeSeconds > 90

    Timer {
        interval: 1000
        repeat: true
        running: page.foreground

        onTriggered:
            page.currentTimeMs = new Date().getTime()
    }


    onForegroundChanged: {
        if (!foreground)
            return

        currentTimeMs = new Date().getTime()

        if (automaticRefresh
                && journey.train_id
                && dataAgeSeconds >= 30
                && !RailwayJourney.journeyBusy) {

            RailwayJourney.refreshJourney()
        }
    }

    function updatedText() {
        if (dataAgeSeconds < 0)
            return qsTr("Not yet updated")

        if (dataAgeSeconds < 10)
            return qsTr("Updated just now")

        if (dataAgeSeconds < 60)
            return qsTr("Updated %1 seconds ago")
                .arg(Math.floor(dataAgeSeconds))

        return qsTr("Updated %1 minutes ago")
            .arg(Math.floor(dataAgeSeconds / 60))
    }



    readonly property bool foreground:
        status === PageStatus.Active
        && Qt.application.state === Qt.ApplicationActive

    Timer {
        interval: 30000
        repeat: true

        running: page.automaticRefresh
            && page.foreground
            && !!page.journey.train_id

        onTriggered: {
            if (!RailwayJourney.journeyBusy)
                RailwayJourney.refreshJourney()
        }
    }




    function locationName(location, fallback) {
        return location && location.name
            ? location.name
            : (fallback || qsTr("Unknown location"))
    }

    function railwayTime(value) {
        if (!value)
            return ""

        return String(value).substring(11, 16)
    }

    function reportedTime(point, field) {
        if (point.presentation
                && point.presentation[field]) {
            return railwayTime(
                point.presentation[field].reported_time)
        }

        return actualTime(point[field + "_report"])
    }

    function estimatedTime(point, field) {
        if (page.timetableOnly || page.staleData || RailwayJourney.cachedJourney
                || !point.presentation || !point.presentation[field])
            return ""
        var estimate = point.presentation[field]
        if (estimate.estimate_basis !== "trust_working_delay"
                || !estimate.estimated_time || estimate.reported_time
                || !estimate.estimate_reported_ms
                || page.currentTimeMs - estimate.estimate_reported_ms > 900000
                || estimate.estimate_reported_ms > page.currentTimeMs)
            return ""
        var timestamp = Date.parse(estimate.estimated_time)
        if (!isFinite(timestamp) || timestamp < page.currentTimeMs)
            return ""
        return railwayTime(estimate.estimated_time)
    }

    function variationText(point, field) {
        if (!point.presentation
                || !point.presentation[field])
            return ""

        var seconds =
            point.presentation[field].variation_seconds

        if (seconds === null || seconds === undefined)
            return ""

        if (seconds === 0)
            return qsTr("On time")

        if (Math.abs(seconds) < 60)
            return seconds > 0
                ? qsTr("Less than 1 min late")
                : qsTr("Less than 1 min early")

        var minutes =
            Math.floor(Math.abs(seconds) / 60)

        return seconds > 0
            ? qsTr("%1 min late").arg(minutes)
            : qsTr("%1 min early").arg(minutes)
    }


    function bookedTime(point, field) {
        if (!showWorkingTimes && field !== "passing")
            return formatTime(
                point["public_" + field]
                || point[field])

        return formatTime(point[field])
    }

    function eventRows(point) {
        var rows = []
        var fields = ["arrival", "departure", "passing"]

        for (var i = 0; i < fields.length; i++) {
            var field = fields[i]

            if (!showTimingPoints && field === "passing")
                continue

            var booked = bookedTime(point, field)
            var actual = reportedTime(point, field)

            if (booked || actual) {
                rows.push({
                    field: field,
                    booked: booked,
                    actual: actual,
                    estimated: page.estimatedTime(point, field),
                    variation: variationText(point, field)
                })
            }
        }

        return rows
    }

    function eventName(field) {
        if (field === "arrival")
            return qsTr("Arrive")
        if (field === "departure")
            return qsTr("Depart")

        return qsTr("Pass")
    }

    function reportedPlatform(point) {
        return (point.departure_report
                && point.departure_report.platform)
            || (point.arrival_report
                && point.arrival_report.platform)
            || ""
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
                visible: !page.timetableOnly
                text: page.automaticRefresh
                    ? qsTr("Pause automatic refresh")
                    : qsTr("Resume automatic refresh")

                onClicked: {
                    page.automaticRefresh =
                        !page.automaticRefresh

                    if (page.automaticRefresh
                            && !RailwayJourney.journeyBusy)
                        RailwayJourney.refreshJourney()
                }
            }

            MenuItem {
                text: page.showWorkingTimes
                    ? qsTr("Show public times")
                    : qsTr("Show working times")

                onClicked:
                    page.showWorkingTimes =
                        !page.showWorkingTimes
            }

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

                text: page.locationName(page.journey.origin, page.journey.origin_tiploc)
                    + " – "
                    + page.locationName(page.journey.destination, page.journey.destination_tiploc)

                font.pixelSize: Theme.fontSizeLarge

                wrapMode: Text.WordWrap

                visible: page.hasJourney
            }

            DetailItem {
                label: qsTr("Operating date")
                value: page.journey.operating_date || ""
            }

            DetailItem {
                label: qsTr("Schedule source")
                value: (page.journey.schedule_provider || "").toUpperCase()
                    + " · " + (page.journey.schedule_status || "")
                visible: page.hasJourney
            }

            DetailItem {
                label: qsTr("Train UID")
                value: page.journey.train_uid || ""
            }

            DetailItem {
                label: qsTr("Last reported location")
                visible: !page.timetableOnly

                value: page.journey.last_reported_location
                    ? page.locationName(
                        page.journey.last_reported_location.location,
                        page.journey.last_reported_location.tiploc)
                    : qsTr("Not reported")
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: page.timetableOnly
                    ? qsTr("Timetable only — live running and later schedule changes are not verified.")
                    : qsTr("Est. times are provisional working timetable estimates based on the latest TRUST report, not Darwin forecasts. Reported locations are not live GPS positions.")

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

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                text: page.showWorkingTimes
                    ? qsTr("Working timetable times")
                    : qsTr("Public times where available")

                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor

                wrapMode: Text.Wrap
            }

            Row {
                x: Theme.horizontalPageMargin
                    + Theme.paddingLarge

                width: parent.width - x
                    - Theme.horizontalPageMargin

                Label {
                    width: parent.width * 0.36
                    text: qsTr("Event")
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                }

                Label {
                    width: parent.width * 0.32
                    text: qsTr("Booked")
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                }

                Label {
                    width: parent.width * 0.32
                    text: page.timetableOnly ? "" : qsTr("Est. / actual")
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: page.hasJourney

                text: RailwayJourney.journeyBusy
                    ? qsTr("Updating railway information…")
                    : page.updatedText()

                font.pixelSize: Theme.fontSizeSmall
                color: page.staleData
                    ? Theme.highlightColor
                    : Theme.secondaryColor

                wrapMode: Text.Wrap
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: page.staleData

                text: qsTr(
                    "Railway information may be out of date")

                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                wrapMode: Text.Wrap
            }

            Label {
                x: Theme.horizontalPageMargin

                width: parent.width
                    - 2 * Theme.horizontalPageMargin

                visible: RailwayJourney.cachedJourney

                text: qsTr(
                    "Saved journey — live information not yet verified")

                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
            }

            SectionHeader {
                text: page.showTimingPoints
                    ? qsTr("Timing points")
                    : qsTr("Passenger stops")
            }
        }

        delegate: BackgroundItem {
            id: stopItem

            width: journeyList.width
            height: stopDetails.height
                + 2 * Theme.paddingMedium

            property var point: modelData
            // A station may be passed without a public stop. Also recognise
            // passenger stops whose TIPLOC has no unambiguous CRS reference.
            readonly property bool stationPoint:
                (point.location && /^[A-Z]{3}$/.test(point.location.crs || ""))
                || page.passengerPoint(point)
            property bool latestReport:
                page.journey.last_reported_location
                && page.journey.timing_points
                && page.journey.timing_points[
                    page.journey.last_reported_location.point_index]
                && point.sequence === page.journey.timing_points[
                    page.journey.last_reported_location.point_index].sequence

            Rectangle {
                id: timingLine
                anchors.left: parent.left
                anchors.leftMargin: Theme.horizontalPageMargin
                anchors.top: parent.top
                anchors.bottom: parent.bottom

                width: Math.max(2, Theme.paddingSmall / 4)
                color: Theme.secondaryHighlightColor
                opacity: 0.55
            }

            Rectangle {
                // Circle for stations, smaller diamond for operational points.
                // Both are centred exactly on the existing journey line.
                x: timingLine.x + (timingLine.width - width) / 2
                y: Theme.paddingMedium + (Theme.fontSizeMedium - height) / 2

                width: Math.max(6, Theme.paddingMedium
                    * (stopItem.stationPoint ? 1.25 : 0.7))
                height: width
                radius: stopItem.stationPoint ? width / 2 : 0
                rotation: stopItem.stationPoint ? 0 : 45

                color: stopItem.latestReport
                    ? Theme.highlightColor
                    : Theme.secondaryHighlightColor

                border.width: stopItem.latestReport ? Math.max(1, Theme.paddingSmall / 4) : 0
                border.color: Theme.primaryColor
            }

            Column {
                id: stopDetails

                x: Theme.horizontalPageMargin
                    + Theme.paddingLarge

                y: Theme.paddingMedium

                width: parent.width - x
                    - Theme.horizontalPageMargin

                spacing: Theme.paddingSmall

                Label {
                    width: parent.width

                    text: page.locationName(
                        stopItem.point.location,
                        stopItem.point.tiploc)

                    color: stopItem.latestReport
                        ? Theme.highlightColor
                        : Theme.primaryColor

                    font.pixelSize: Theme.fontSizeMedium
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width
                    text: (stopItem.point.tiploc || "")
                        + (stopItem.point.line ? " · " + qsTr("Line %1").arg(stopItem.point.line) : "")
                        + (stopItem.point.path ? " · " + qsTr("Path %1").arg(stopItem.point.path) : "")
                        + (stopItem.point.day_offset > 0 ? " · " + qsTr("Day +%1").arg(stopItem.point.day_offset) : "")
                    visible: text.length > 0
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    wrapMode: Text.Wrap
                }

                Label {
                    width: parent.width

                    visible: stopItem.latestReport
                    text: qsTr("Last reported location")

                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }

                Label {
                    width: parent.width

                    visible: text.length > 0

                    text: {
                        var reported = page.reportedPlatform(
                            stopItem.point)

                        var booked = stopItem.point.platform || ""

                        if (reported && booked
                                && reported !== booked)
                            return qsTr("Platform %1 (booked %2)")
                                .arg(reported).arg(booked)

                        if (reported)
                            return qsTr("Reported platform %1")
                                .arg(reported)

                        if (booked)
                            return qsTr("Booked platform %1")
                                .arg(booked)

                        return ""
                    }

                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    wrapMode: Text.Wrap
                }

                Repeater {
                    model: page.eventRows(stopItem.point)

                    Column {
                        width: stopDetails.width
                        spacing: Theme.paddingSmall / 2

                        Row {
                            width: parent.width

                            Label {
                                width: parent.width * 0.36
                                text: page.eventName(modelData.field)
                                font.pixelSize: Theme.fontSizeSmall
                                color: Theme.secondaryColor
                            }

                            Label {
                                width: parent.width * 0.32
                                text: modelData.booked || "—"
                                font.pixelSize: Theme.fontSizeSmall
                            }

                            Label {
                                width: parent.width * 0.32
                                text: page.timetableOnly ? "" : (modelData.actual
                                    || (modelData.estimated ? qsTr("Est. %1").arg(modelData.estimated) : "—"))
                                font.pixelSize: Theme.fontSizeSmall

                                color: (modelData.actual || modelData.estimated)
                                    ? Theme.highlightColor
                                    : Theme.secondaryColor
                            }
                        }

                        Label {
                            width: parent.width

                            visible: text.length > 0

                            text: modelData.variation
                                ? qsTr("%1 (working timetable)")
                                    .arg(modelData.variation)
                                : ""

                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: Theme.secondaryHighlightColor
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Repeater {
                    model: stopItem.point.operational_annotations || []

                    Label {
                        width: stopDetails.width

                        text: modelData.type === "cancellation"
                            ? qsTr("Cancellation report — provisional")
                            : qsTr("Operational journey change")

                        color: Theme.highlightColor
                        font.pixelSize: Theme.fontSizeSmall
                        wrapMode: Text.Wrap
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
