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
            contentHeight: body.height

            Column {
                id: body
                x: M.spacingM
                y: M.spacingM
                width: parent.width - M.spacingM * 2
                spacing: M.spacingM

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: qsTr("Ahead is an independent navigation and trip planner for Sailfish OS. Version %1. Based on Driver by defecador.").arg(AppTools.appVersion)
                }

                MText { variant: "subtitle"; text: qsTr("Support") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Support the original Driver developer:")
                }
                Item {
                    width: coffeeLink.width
                    height: coffeeLink.height + M.spacingS
                    MText {
                        id: coffeeLink
                        color: M.primary
                        font.underline: true
                        text: "https://ko-fi.com/gallerman73107"
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Qt.openUrlExternally("https://ko-fi.com/gallerman73107#linkModal")
                    }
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
                    text: qsTr("OpenFreeMap vector mapping uses OpenMapTiles and © OpenStreetMap contributors. The greenest cycling route is calculated by Valhalla (FOSSGIS) from OpenStreetMap data.")
                }

                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Stop sign, give-way sign and speed camera warnings use OpenStreetMap data © OpenStreetMap contributors, available under the Open Database License (ODbL).")
                }

                MText { variant: "subtitle"; text: qsTr("Fonts & icons") }
                MText {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    color: M.inkMuted
                    text: qsTr("Fira Sans (SIL Open Font License 1.1) by Mozilla / Telefonica. Material Symbols (Apache License 2.0) by Google.")
                }

                MText { variant: "subtitle"; text: qsTr("License") }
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

                Item { width: 1; height: M.spacingM }
            }
        }
    }
}
