import QtQuick 2.6
import Sailfish.Silica 1.0 as Silica
import "../theme"
import "../components"

Silica.Page {
    id: root
    signal closed()
    property var groups: [
        {name:qsTr("Train"), modes:["RAIL","SUBURBAN"], icon:"train"},
        {name:qsTr("Bus and coach"), modes:["BUS","COACH"], icon:"directions_bus"},
        {name:qsTr("Tram"), modes:["TRAM"], icon:"tram"},
        {name:qsTr("Underground and metro"), modes:["SUBWAY"], icon:"subway"},
        {name:qsTr("Ferry"), modes:["FERRY"], icon:"directions_boat"},
        {name:qsTr("Other public transport"), modes:["AIRPLANE","FUNICULAR","CABLE_CAR","AERIAL_LIFT","OTHER"], icon:"directions_transit"}
    ]
    property var chosen: []
    Component.onCompleted: {
        var selected=TripPlanner.transitModes, next=[]
        for (var i=0;i<groups.length;i++) {
            if (!selected.length || groups[i].modes.some(function(m){return selected.indexOf(m)>=0}))
                next.push(i)
        }
        chosen=next
    }
    function toggle(i) {
        var next=chosen.slice(), p=next.indexOf(i)
        if (p>=0) next.splice(p,1); else next.push(i)
        chosen=next
    }
    function apply() {
        if (!chosen.length) return
        var modes=[]
        if (chosen.length!==groups.length) {
            for (var i=0;i<groups.length;i++)
                if (chosen.indexOf(i)>=0) modes=modes.concat(groups[i].modes)
        }
        TripPlanner.setTransitModes(modes)
        root.closed()
    }
    Silica.SilicaFlickable {
        id: flick
        anchors.fill: parent
        contentHeight: options.height + Silica.Theme.paddingLarge
        clip: true
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragAndOvershootBounds
        Silica.VerticalScrollDecorator {}
        Silica.PullDownMenu {
            flickable: flick
            Silica.MenuItem {
                text: qsTr("Select all")
                onClicked: root.chosen = root.groups.map(function(g,i){return i})
            }
        }
        Column {
            id: options
            width: flick.width
            spacing: Silica.Theme.paddingSmall
            Silica.PageHeader { title: qsTr("Transport modes") }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                color: Silica.Theme.secondaryColor
                text: qsTr("Choose the transport modes to include when planning your journey. Walking connections remain available.")
            }
            Repeater {
                model: root.groups
                delegate: Silica.TextSwitch {
                    width: options.width
                    text: modelData.name
                    checked: root.chosen.indexOf(index) >= 0
                    onClicked: {
                        root.toggle(index)
                        checked = Qt.binding(function() { return root.chosen.indexOf(index) >= 0 })
                    }
                }
            }
            Silica.Label {
                x: Silica.Theme.horizontalPageMargin
                width: parent.width - 2*x
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                visible: !root.chosen.length
                color: Silica.Theme.secondaryColor
                text: qsTr("Select at least one transport mode.")
            }
            Silica.Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Apply and recalculate")
                enabled: root.chosen.length > 0
                onClicked: root.apply()
            }
        }
    }
}
