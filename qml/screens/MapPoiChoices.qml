import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica

Silica.Page {
    id: root
    property var places: []
    signal placeChosen(var place)

    Silica.SilicaListView {
        id: results
        anchors.fill: parent
        model: root.places
        header: Silica.PageHeader { title: qsTr("Choose a map POI") }
        Silica.VerticalScrollDecorator {}
        delegate: Silica.BackgroundItem {
            width: results.width
            height: Math.max(Silica.Theme.itemSizeMedium, labels.height + 2*Silica.Theme.paddingMedium)
            onClicked: root.placeChosen(modelData)
            Column {
                id: labels
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                anchors.verticalCenter: parent.verticalCenter
                spacing: Silica.Theme.paddingSmall
                Silica.Label {
                    width: parent.width
                    text: modelData.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                }
                Silica.Label {
                    width: parent.width
                    text: (modelData.category ? modelData.category + " · " : "")
                        + qsTr("%1 m from tap").arg(Math.round(modelData.tapDistance))
                    textFormat: Text.PlainText
                    font.pixelSize: Silica.Theme.fontSizeSmall
                    color: Silica.Theme.secondaryColor
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
