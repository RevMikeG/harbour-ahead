import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"

Column {
    id: root
    property var station: null
    spacing: Silica.Theme.paddingSmall
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap
        text: root.station ? (root.station.operator || "") : ""
        visible: text.length > 0
    }
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap
        text: root.station ? qsTr("Reported status: %1").arg(root.station.status || qsTr("Unknown")) : ""
        visible: !!root.station
    }
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap
        text: root.station ? root.station.usage || "" : ""
        visible: text.length > 0
    }
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap
        text: root.station ? root.station.cost || "" : ""
        visible: text.length > 0
    }
    Repeater {
        model: root.station ? root.station.connections || [] : []
        Silica.Label {
            width: root.width; wrapMode: Text.Wrap
            color: modelData.compatible ? Silica.Theme.primaryColor : Silica.Theme.secondaryColor
            text: (modelData.type || qsTr("Connector")) +
                  (modelData.powerKw > 0 ? " · "+qsTr("%1 kW").arg(modelData.powerKw) : "") +
                  (modelData.quantity > 0 ? " × "+modelData.quantity : "") +
                  (modelData.status ? " · "+modelData.status : "")
        }
    }
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall
        text: root.station && root.station.lastVerified ? qsTr("Last verified: %1").arg(root.station.lastVerified.substring(0,10)) : ""
        visible: text.length > 0
    }
    Silica.Label {
        width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Silica.Theme.fontSizeExtraSmall
        text: root.station ? qsTr("Open Charge Map · %1 %2. Availability is not guaranteed.").arg(root.station.dataProvider || "").arg(root.station.dataLicense || "") : ""
    }
}
