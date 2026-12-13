import QtQuick 2.6
import "../theme"

Column {
    id: root
    property var station: null
    spacing: M.spacingXs
    MText {
        width: parent.width; wrapMode: Text.WordWrap
        text: root.station ? (root.station.operator || "") : ""
        visible: text.length > 0
    }
    MText {
        width: parent.width; wrapMode: Text.WordWrap
        text: root.station ? qsTr("Reported status: %1").arg(root.station.status || qsTr("Unknown")) : ""
        visible: !!root.station
    }
    MText {
        width: parent.width; wrapMode: Text.WordWrap
        text: root.station ? root.station.usage || "" : ""
        visible: text.length > 0
    }
    MText {
        width: parent.width; wrapMode: Text.WordWrap
        text: root.station ? root.station.cost || "" : ""
        visible: text.length > 0
    }
    Repeater {
        model: root.station ? root.station.connections || [] : []
        MText {
            width: root.width; wrapMode: Text.WordWrap
            color: modelData.compatible ? M.ink : M.inkMuted
            text: (modelData.type || qsTr("Connector")) +
                  (modelData.powerKw > 0 ? " · "+qsTr("%1 kW").arg(modelData.powerKw) : "") +
                  (modelData.quantity > 0 ? " × "+modelData.quantity : "") +
                  (modelData.status ? " · "+modelData.status : "")
        }
    }
    MText {
        width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
        text: root.station && root.station.lastVerified ? qsTr("Last verified: %1").arg(root.station.lastVerified.substring(0,10)) : ""
        visible: text.length > 0
    }
    MText {
        width: parent.width; wrapMode: Text.WordWrap; variant: "caption"
        text: root.station ? qsTr("Open Charge Map · %1 %2. Availability is not guaranteed.").arg(root.station.dataProvider || "").arg(root.station.dataLicense || "") : ""
    }
}
