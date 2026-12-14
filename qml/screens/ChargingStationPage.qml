import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Silica.Page {
    id: root
    property var station: null
    signal closed()
    Silica.SilicaFlickable {
        Silica.VerticalScrollDecorator {}
        anchors.fill: parent
        contentWidth: width
        contentHeight: body.height+2*Silica.Theme.horizontalPageMargin
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: body
            width: parent.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Charging station details") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; font.pixelSize: Silica.Theme.fontSizeLarge; wrapMode: Text.Wrap
                text: root.station ? root.station.title || "" : ""
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; wrapMode: Text.Wrap
                text: root.station ? root.station.address || "" : ""
                visible: text.length>0
            }
            ChargingDetails { x: Silica.Theme.horizontalPageMargin; width: parent.width-2*x; station: root.station }

        }
    }
}
