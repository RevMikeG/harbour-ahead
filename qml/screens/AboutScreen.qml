import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: root
    allowedOrientations: Orientation.Portrait

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.y + body.height + Theme.paddingLarge
        VerticalScrollDecorator {}

        Column {
            id: body
            width: parent.width - 2 * Theme.horizontalPageMargin
            x: Theme.horizontalPageMargin
            spacing: Theme.paddingLarge

            PageHeader {
                // Header aligns with the full page, not the inset body.
                x: -Theme.horizontalPageMargin
                width: root.width
                title: qsTr("About Ahead")
            }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap

                font.pixelSize: Theme.fontSizeMedium
                color: Theme.highlightColor
                text: AppTools.appVersion
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("Open mapping. Flexible routing. Clear guidance.")
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("Ahead is an independent, native navigation and multimodal journey planner for Sailfish OS, developed by RevMikeG. Always follow road signs and traffic regulations.")
            }

            Label { font.pixelSize: Theme.fontSizeMedium; color: Theme.highlightColor; text: qsTr("Data & maps") }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("HERE routing, transit, search and optional map and traffic tiles © HERE, subject to HERE's terms and privacy policy. Optional TomTom driving routing and lane guidance © TomTom, subject to TomTom's terms.")
            }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("OpenFreeMap vector mapping uses OpenMapTiles and © OpenStreetMap contributors.")
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("Downloaded speed-limit and speed camera data use OpenStreetMap data © OpenStreetMap contributors, available under the Open Database License (ODbL).")
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("Charging information is supplied by Open Charge Map and its data contributors. Reported status may not reflect live availability. Check access and compatibility before travelling.")
            }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.primaryColor
                font.underline: true
                height: Math.max(implicitHeight, Theme.itemSizeSmall)
                verticalAlignment: Text.AlignVCenter
                text: "openchargemap.org"
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://openchargemap.org/about/terms")
                }
            }

            Label { font.pixelSize: Theme.fontSizeMedium; color: Theme.highlightColor; text: qsTr("Fonts & icons") }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("Navigation signage uses Fira Sans (SIL Open Font License 1.1) by Mozilla / Telefonica. Other text uses Sailfish system typography. Specialist icons use Material Icons (Apache License 2.0) by Google.")
            }

            Label { font.pixelSize: Theme.fontSizeMedium; color: Theme.highlightColor; text: qsTr("Offline speech & rendering") }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("Offline voice guidance uses PicoTTS (Apache License 2.0). Map rendering uses Mapbox GL QML 3.2.1 (LGPLv3) and QMapLibre 3.0.0+git2 (BSD-2-Clause), with additional third-party licences. The ARM64 package includes the mapping engine and its licence notices. Corresponding mapping source is available with the GitHub release.")
            }

            Label { font.pixelSize: Theme.fontSizeMedium; color: Theme.highlightColor; text: qsTr("Credits and licences") }
            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.secondaryHighlightColor
                text: qsTr("Original Driver: defecador and contributors. Ahead modifications: RevMikeG and contributors. Licensed under GNU GPL v3.0 or later, without warranty.")
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.primaryColor
                font.underline: true
                height: Math.max(implicitHeight, Theme.itemSizeSmall)
                verticalAlignment: Text.AlignVCenter
                text: "github.com/RevMikeG/harbour-ahead"
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead")
                }
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.primaryColor
                font.underline: true
                height: Math.max(implicitHeight, Theme.itemSizeSmall)
                verticalAlignment: Text.AlignVCenter
                text: qsTr("Downloads, release notes and corresponding source")
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead/releases")
                }
            }

            Label {
                width: parent.width
                wrapMode: Text.WordWrap
                color: Theme.primaryColor
                font.underline: true
                height: Math.max(implicitHeight, Theme.itemSizeSmall)
                verticalAlignment: Text.AlignVCenter
                text: qsTr("Report a bug or suggest an improvement")
                MouseArea {
                    anchors.fill: parent
                    onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead/issues")
                }
            }


        }
    }
}
