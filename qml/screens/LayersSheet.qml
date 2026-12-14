import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Item {
    id: root
    signal closed()
    Rectangle {
        anchors.fill: parent
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }

    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: col.height + Silica.Theme.paddingLarge
        Silica.VerticalScrollDecorator {}
        Column {
            id: col
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader { id: heading; title: qsTr("Map appearance") }
                RoundIconButton {
                    anchors.left: parent.left
                    anchors.leftMargin: Silica.Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "arrow_back"
                    elevation: 0
                    bg: "transparent"
                    iconColor: Silica.Theme.primaryColor
                    onClicked: root.closed()
                }
            }

            Silica.TextSwitch {
                width: parent.width
                text: qsTr("Traffic map overlay")
                checked: AppSettings.traffic
                onClicked: {
                    AppSettings.traffic = checked
                    checked = Qt.binding(function() { return AppSettings.traffic })
                }
            }
            Silica.TextSwitch {
                width: parent.width
                text: qsTr("EV charging map layer")
                checked: AppSettings.chargingLayer
                onClicked: {
                    AppSettings.chargingLayer = checked
                    checked = Qt.binding(function() { return AppSettings.chargingLayer })
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: AppSettings.chargingLayer
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
                text: AppSettings.chargingApiKey.length === 0 ?
                    qsTr("Add your Open Charge Map API key in Settings.") :
                    qsTr("Zoom in to see charging stations.")
            }
            Silica.TextSwitch {
                width: parent.width
                text: qsTr("Public transport stops")
                checked: AppSettings.transitStopLayer
                onClicked: {
                    AppSettings.transitStopLayer = checked
                    checked = Qt.binding(function() { return AppSettings.transitStopLayer })
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: AppSettings.transitStopLayer
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeExtraSmall
                color: Silica.Theme.secondaryColor
                text: qsTr("Zoom in and tap a stop to see departures and arrivals.")
            }
            Silica.ComboBox {
                width: parent.width
                label: qsTr("Theme")
                currentIndex: AppSettings.theme === "light" ? 1 : AppSettings.theme === "dark" ? 2 : 0
                menu: Silica.ContextMenu {
                    Silica.MenuItem { text: qsTr("Auto"); onClicked: AppSettings.theme = "auto" }
                    Silica.MenuItem { text: qsTr("Day"); onClicked: AppSettings.theme = "light" }
                    Silica.MenuItem { text: qsTr("Night"); onClicked: AppSettings.theme = "dark" }
                }
            }
        }
    }
}
