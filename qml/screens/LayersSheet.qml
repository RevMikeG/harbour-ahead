import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Silica.Page {
    id: root
    signal closed()

    function poiEnabled(group) {
        var disabled = AppSettings.disabledMapPoiGroups
        for (var i = 0; i < disabled.length; ++i)
            if (disabled[i] === group) return false
        return true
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
            Silica.PageHeader { title: qsTr("Map appearance") }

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

            Column {
                width: parent.width
                visible: AppSettings.mapProvider === "local"
                spacing: Silica.Theme.paddingSmall

                Silica.SectionHeader { text: qsTr("Downloaded map POIs") }

                Silica.Label {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    wrapMode: Text.Wrap
                    font.pixelSize: Silica.Theme.fontSizeExtraSmall
                    color: Silica.Theme.secondaryColor
                    text: AppSettings.mapLabels === "minimal"
                        ? qsTr("Increase map label density in Settings to see POIs.")
                        : qsTr("These filters affect downloaded map symbols only. Search and live overlays are unchanged.")
                }

                Row {
                    x: Silica.Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    spacing: Silica.Theme.paddingMedium
                    Silica.Button {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("Show all")
                        enabled: AppSettings.disabledMapPoiGroups.length > 0
                        onClicked: AppSettings.setAllMapPoiGroupsEnabled(true)
                    }
                    Silica.Button {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("Hide all")
                        enabled: AppSettings.disabledMapPoiGroups.length < categories.count
                        onClicked: AppSettings.setAllMapPoiGroupsEnabled(false)
                    }
                }

                Repeater {
                    id: categories
                    model: [
                        { "id": "fuel", "label": qsTr("Petrol stations") },
                        { "id": "charging", "label": qsTr("EV charging points") },
                        { "id": "parking", "label": qsTr("Parking") },
                        { "id": "food", "label": qsTr("Cafés, restaurants and pubs") },
                        { "id": "groceries", "label": qsTr("Supermarkets and groceries") },
                        { "id": "shops", "label": qsTr("Other shops") },
                        { "id": "health", "label": qsTr("Pharmacies and healthcare") },
                        { "id": "transport", "label": qsTr("Public transport POIs") },
                        { "id": "lodging", "label": qsTr("Accommodation") },
                        { "id": "tourism", "label": qsTr("Tourist attractions") },
                        { "id": "worship", "label": qsTr("Places of worship") },
                        { "id": "other", "label": qsTr("Other POIs") }
                    ]
                    delegate: Silica.TextSwitch {
                        width: parent.width
                        text: modelData.label
                        checked: root.poiEnabled(modelData.id)
                        onClicked: {
                            AppSettings.setMapPoiGroupEnabled(modelData.id, checked)
                            checked = Qt.binding(function() { return root.poiEnabled(modelData.id) })
                        }
                    }
                }
            }
        }
    }
}
