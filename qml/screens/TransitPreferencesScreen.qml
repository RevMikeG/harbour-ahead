import QtQuick 2.6
import "../theme"
import "../components"

Item {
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
    Rectangle { anchors.fill: parent; color: M.surface; MouseArea { anchors.fill: parent } }
    Item {
        id: header
        y: M.topInset; width: parent.width; height: 56*M.dp
        RoundIconButton {
            id: back
            anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
            iconName:"arrow_back"; onClicked:root.closed()
        }
        MText {
            anchors.left: back.right; anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            variant:"title"; text:qsTr("Transport modes")
        }
    }
    Flickable {
        anchors.top: header.bottom; anchors.bottom: footer.top
        anchors.left: parent.left; anchors.right: parent.right
        clip:true; contentWidth:width; contentHeight: options.height
        boundsBehavior:Flickable.StopAtBounds
        Column {
            id: options
            width: parent.width; spacing:M.spacingS
            MText {
                x:M.spacingM; width:parent.width-2*M.spacingM; wrapMode:Text.WordWrap
                color:M.inkMuted; text:qsTr("Choose the transport modes to include when planning your journey. Walking connections remain available.")
            }
            Repeater {
                model:root.groups
                delegate:Item {
                    width:options.width; height:56*M.dp
                    Icon {
                        id: modeIcon
                        x:M.spacingM; anchors.verticalCenter:parent.verticalCenter
                        name:modelData.icon; size:24*M.dp; color:M.inkMuted
                    }
                    MText {
                        anchors.left:modeIcon.right; anchors.leftMargin:M.spacingM
                        anchors.right:modeSwitch.left; anchors.rightMargin:M.spacingS
                        anchors.verticalCenter:parent.verticalCenter
                        wrapMode:Text.WordWrap; text:modelData.name
                    }
                    SwitchM {
                        id:modeSwitch
                        anchors.right:parent.right; anchors.rightMargin:M.spacingM
                        anchors.verticalCenter:parent.verticalCenter
                        checked:root.chosen.indexOf(index)>=0
                        onToggled: { root.toggle(index); checked=Qt.binding(function(){return root.chosen.indexOf(index)>=0}) }
                    }
                    Divider { anchors.bottom:parent.bottom; width:parent.width }
                }
            }
            TextButton {
                anchors.horizontalCenter:parent.horizontalCenter
                text:qsTr("Select all")
                onClicked:root.chosen=root.groups.map(function(g,i){return i})
            }
        }
    }
    Column {
        id:footer
        anchors.bottom:parent.bottom; anchors.left:parent.left; anchors.right:parent.right
        anchors.margins:M.spacingM; spacing:M.spacingS
        MText {
            width:parent.width; horizontalAlignment:Text.AlignHCenter; wrapMode:Text.WordWrap
            visible:!root.chosen.length; color:M.inkMuted
            text:qsTr("Select at least one transport mode.")
        }
        PrimaryButton {
            anchors.horizontalCenter:parent.horizontalCenter
            text:qsTr("Apply and recalculate"); enabled:root.chosen.length>0
            onClicked:root.apply()
        }
    }
}
