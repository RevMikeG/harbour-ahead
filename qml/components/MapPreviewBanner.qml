import QtQuick 2.6
import QtGraphicalEffects 1.0
import "../theme"

// The shared map lives on the initial Page, whose normal PageStack back
// gesture is deliberately disabled. Only this banner accepts a rightward
// return swipe. The map outside it keeps its normal pan/pinch gestures.
Card {
    id: root
    property string title: ""
    signal backRequested()
    height: Math.max(64*M.dp, labels.height + 2*M.spacingS)

    // Small Sailfish-style illuminated back indicator. Keep it static
    // at rest; brighten and move slightly with a deliberate return swipe.
    Item {
        id: backSpot
        width: 36*M.dp
        height: width
        x: M.spacingS + swipe.progress * 10*M.dp
        anchors.verticalCenter: parent.verticalCenter

        // Dark translucent surround keeps the white cue legible on a
        // light map card as well as in the dark driving palette.
        Rectangle {
            anchors.centerIn: parent
            width: 26*M.dp; height: width; radius: width/2
            color: "#50000000"
            opacity: M.dark ? 0.35 : 0.85
        }
        Glow {
            anchors.fill: core
            source: core
            radius: 6*M.dp
            samples: 17
            color: "#e6ffffff"
            opacity: 0.75 + 0.25*swipe.progress
            spread: 0.22
            transparentBorder: true
        }
        Rectangle {
            id: core
            anchors.centerIn: parent
            width: 7*M.dp; height: width; radius: width/2
            color: "white"
            opacity: 0.92 + 0.08*swipe.progress
        }
    }

    MText {
        id: labels
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: M.spacingM
        anchors.left: backSpot.right
        anchors.leftMargin: M.spacingS
        variant: "subtitle"
        text: root.title
        wrapMode: Text.WordWrap
        elide: Text.ElideNone
    }

    MouseArea {
        id: swipe
        anchors.fill: parent
        enabled: root.visible
        preventStealing: true
        acceptedButtons: Qt.LeftButton
        property real startX: 0
        property real startY: 0
        property real progress: 0
        readonly property real threshold: Math.max(24*M.dp, Math.min(72*M.dp, width*0.28))
        function horizontal(dx,dy) {
            return dx > 0 && Math.abs(dy) <= Math.max(16*M.dp, dx*0.5)
        }
        onPressed: {
            startX=mouse.x
            startY=mouse.y
            progress=0
        }
        onPositionChanged: {
            if (!pressed) return
            var dx=mouse.x-startX
            var dy=mouse.y-startY
            progress=horizontal(dx,dy) ? Math.min(1,dx/threshold) : 0
        }
        onReleased: {
            var dx=mouse.x-startX
            var dy=mouse.y-startY
            var goBack=dx>=threshold && horizontal(dx,dy)
            progress=0
            if (goBack) root.backRequested()
        }
        onCanceled: progress=0
    }
}
