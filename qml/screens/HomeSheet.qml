import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Item {
    id: root
    width: parent ? parent.width : 360
    height: parent ? parent.height : 400
    property bool scrollable: false
    signal closed()
    signal searchTapped()
    signal placeTapped(var place)
    signal settingsTapped()

    Rectangle {
        anchors.fill: parent
        color: Silica.Theme.colorScheme === Silica.Theme.LightOnDark ? "#202126" : "#f2f2f7"
        MouseArea { anchors.fill: parent }
    }

    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        clip: true
        interactive: root.scrollable
        contentWidth: width
        contentHeight: col.height + Silica.Theme.paddingLarge
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            flickable: flick
            Silica.MenuItem { text: qsTr("Settings"); onClicked: root.settingsTapped() }
            Silica.MenuItem { text: qsTr("Add place"); onClicked: root.searchTapped() }
        }
        Column {
            id: col
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Item {
                width: parent.width
                height: heading.height
                Silica.PageHeader { id: heading; title: qsTr("Ahead") }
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

            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Search")
                onClicked: root.searchTapped()
            }
            Repeater {
                model: [{title: qsTr("Home"), place: AppSettings.home, icon: "home"},
                        {title: qsTr("Work"), place: AppSettings.work, icon: "work"}]
                delegate: Silica.BackgroundItem {
                    id: shortcut
                    width: col.width
                    height: Math.max(Silica.Theme.itemSizeMedium, shortcutLabels.height + 2*Silica.Theme.paddingMedium)
                    onClicked: {
                        if (modelData.place && modelData.place.title) root.placeTapped(modelData.place)
                        else root.searchTapped()
                    }
                    Icon {
                        id: shortcutIcon
                        anchors.left: parent.left
                        anchors.leftMargin: Silica.Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        name: modelData.icon
                        size: Silica.Theme.iconSizeMedium
                        color: Silica.Theme.highlightColor
                    }
                    Column {
                        id: shortcutLabels
                        anchors.left: shortcutIcon.right
                        anchors.leftMargin: Silica.Theme.paddingMedium
                        anchors.right: parent.right
                        anchors.rightMargin: Silica.Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: modelData.title }
                        Silica.Label {
                            width: parent.width
                            visible: text.length > 0
                            wrapMode: Text.Wrap
                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                            color: Silica.Theme.secondaryHighlightColor
                            text: modelData.place && modelData.place.title ? (modelData.place.address || modelData.place.title) : ""
                        }
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: col.width - 2*x
                visible: AppSettings.savedPlaces.length > 0
                height: visible ? implicitHeight + 2*Silica.Theme.paddingSmall : 0
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeSmall
                color: Silica.Theme.highlightColor
                text: qsTr("Saved places")
            }
            Repeater {
                model: AppSettings.savedPlaces
                delegate: Silica.ListItem {
                    id: saved
                    width: col.width
                    contentHeight: Math.max(Silica.Theme.itemSizeMedium, savedLabels.height + 2*Silica.Theme.paddingMedium)
                    onClicked: root.placeTapped(modelData)
                    menu: Silica.ContextMenu {
                        Silica.MenuItem {
                            text: qsTr("Remove")
                            onClicked: {
                                var places = AppSettings.savedPlaces
                                for (var i=0; i<places.length; ++i) {
                                    if (places[i].title === modelData.title && places[i].lat === modelData.lat && places[i].lng === modelData.lng) {
                                        AppSettings.removeSavedPlace(i)
                                        break
                                    }
                                }
                            }
                        }
                    }
                    Column {
                        id: savedLabels
                        x: Silica.Theme.horizontalPageMargin
                        width: saved.width - 2*x
                        y: Silica.Theme.paddingMedium
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: modelData.title || "" }
                        Silica.Label {
                            width: parent.width
                            visible: text.length > 0
                            wrapMode: Text.Wrap
                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                            color: Silica.Theme.secondaryHighlightColor
                            text: modelData.address === modelData.title ? "" : (modelData.address || "")
                        }
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: col.width - 2*x
                visible: AppSettings.recents.length > 0
                height: visible ? implicitHeight + 2*Silica.Theme.paddingSmall : 0
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.Wrap
                font.pixelSize: Silica.Theme.fontSizeSmall
                color: Silica.Theme.highlightColor
                text: qsTr("Recent destinations")
            }
            Repeater {
                model: AppSettings.recents
                delegate: Silica.BackgroundItem {
                    width: col.width
                    height: Math.max(Silica.Theme.itemSizeMedium, recentLabels.height + 2*Silica.Theme.paddingMedium)
                    onClicked: root.placeTapped(modelData)
                    Column {
                        id: recentLabels
                        x: Silica.Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Silica.Theme.paddingSmall
                        Silica.Label { width: parent.width; wrapMode: Text.Wrap; text: modelData.title || "" }
                        Silica.Label {
                            width: parent.width
                            visible: text.length > 0
                            wrapMode: Text.Wrap
                            font.pixelSize: Silica.Theme.fontSizeExtraSmall
                            color: Silica.Theme.secondaryHighlightColor
                            text: modelData.address === modelData.title ? "" : (modelData.address || "")
                        }
                    }
                }
            }
        }
    }
}
