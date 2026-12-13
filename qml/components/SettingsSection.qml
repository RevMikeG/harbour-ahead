import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"

Column {
    id: root
    property alias sectionItem: root
    property string sectionTitle: ""
    property string iconName: ""
    property bool expanded: false
    default property alias controls: body.data
    signal toggleRequested()

    spacing: 0
    data: [
    Silica.BackgroundItem {
        width: root.width
        height: Math.max(Silica.Theme.itemSizeMedium, heading.implicitHeight + 2 * Silica.Theme.paddingMedium)
        onClicked: root.toggleRequested()
        Icon {
            id: leading
            anchors.left: parent.left
            anchors.leftMargin: Silica.Theme.horizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter
            name: root.iconName
            color: Silica.Theme.secondaryColor
        }
        Silica.Label {
            id: heading
            anchors.left: leading.right
            anchors.leftMargin: Silica.Theme.paddingMedium
            anchors.right: arrow.left
            anchors.rightMargin: Silica.Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            text: root.sectionTitle
            wrapMode: Text.WordWrap
            color: root.expanded ? Silica.Theme.highlightColor : Silica.Theme.primaryColor
        }
        Icon {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: Silica.Theme.horizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter
            name: root.expanded ? "expand_less" : "expand_more"
            color: Silica.Theme.secondaryColor
        }
    }
    , Rectangle {
        width: root.width
        height: 1
        color: Silica.Theme.secondaryColor
        opacity: 0.15
    }
    , Column {
        id: body
        width: root.width
        visible: root.expanded
        enabled: root.expanded
        spacing: Silica.Theme.paddingMedium
    }
    ]
}
