import QtQuick 2.6
import "../theme"
import "../components"

Item {
    id: root
    signal closed()

    Rectangle { anchors.fill: parent; color: M.bg }

    Column {
        anchors.fill: parent

        Item { width: 1; height: M.topInset }

        Item {
            width: parent.width
            height: 56 * M.dp
            RoundIconButton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: M.spacingM
                iconName: "arrow_back"
                elevation: 0
                onClicked: root.closed()
            }
            MText {
                anchors.centerIn: parent
                variant: "subtitle"
                text: qsTr("About Ahead")
            }
        }
        Divider { width: parent.width }

        Flickable {
            width: parent.width
            height: parent.height - 56 * M.dp - M.topInset
            clip: true
            contentHeight: body.y + body.height + M.spacingM

            Column {
                id: body
                x: M.spacingM
                y: M.spacingM
                width: parent.width - M.spacingM * 2
                spacing: M.spacingM

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    variant: "subtitle"
                    text: AppTools.appVersion.split("-")[0]
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: qsTr("Open mapping. Flexible routing. Clear guidance.")
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: qsTr("Ahead is an independent, native navigation and multimodal journey planner for Sailfish OS, developed by RevMikeG and based on Driver by defecador. Always follow road signs and traffic regulations.")
                }

                MText { variant: "subtitle"; text: qsTr("Data & maps") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("HERE routing, transit, search and optional map and traffic tiles © HERE, subject to HERE's terms and privacy policy. Optional TomTom driving routing and lane guidance © TomTom, subject to TomTom's terms.")
                }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("OpenFreeMap vector mapping uses OpenMapTiles and © OpenStreetMap contributors.")
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Downloaded speed-limit and speed camera data use OpenStreetMap data © OpenStreetMap contributors, available under the Open Database License (ODbL).")
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Charging information is supplied by Open Charge Map and its data contributors. Reported status may not reflect live availability. Check access and compatibility before travelling.")
                }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.primary
                    font.underline: true
                    text: "openchargemap.org"
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Qt.openUrlExternally("https://openchargemap.org/about/terms")
                    }
                }

                MText { variant: "subtitle"; text: qsTr("Fonts & icons") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Navigation signage uses Fira Sans (SIL Open Font License 1.1) by Mozilla / Telefonica. Other text uses Sailfish system typography. Specialist icons use Material Icons (Apache License 2.0) by Google.")
                }

                MText { variant: "subtitle"; text: qsTr("Offline speech & rendering") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Offline voice guidance uses PicoTTS (Apache License 2.0). Map rendering uses Mapbox GL QML 3.2.1 (LGPLv3) and QMapLibre 3.0.0+git2 (BSD-2-Clause), with additional third-party licences. The ARM64 package includes the mapping engine and its licence notices. Corresponding mapping source is available with the GitHub release.")
                }

                MText { variant: "subtitle"; text: qsTr("Licence") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Original Driver: defecador and contributors. Ahead modifications: RevMikeG and contributors. Licensed under GNU GPL v3.0 or later, without warranty.")
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.primary
                    font.underline: true
                    text: "github.com/RevMikeG/harbour-ahead"
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead")
                    }
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.primary
                    font.underline: true
                    text: qsTr("Downloads, release notes and corresponding source")
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead/releases")
                    }
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.primary
                    font.underline: true
                    text: qsTr("Report a bug or suggest an improvement")
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Qt.openUrlExternally("https://github.com/RevMikeG/harbour-ahead/issues")
                    }
                }

                Item { width: 1; height: M.spacingM }
            }
        }
    }
}
