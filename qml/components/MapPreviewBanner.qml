import QtQuick 2.6
import "../theme"

// The shared map lives on the initial Page, whose normal PageStack back
// gesture is deliberately disabled. Only this banner accepts a rightward
// return swipe. The map outside it keeps its normal pan/pinch gestures.
Card {
    id: root
    property string title: ""
    signal backRequested()
    height: Math.max(64*M.dp, labels.height + 2*M.spacingS)

    Column {
        id: labels
        x: M.spacingM + Math.min(12*M.dp, swipe.progress * 12*M.dp)
        width: parent.width - 2*M.spacingM - 12*M.dp
        anchors.verticalCenter: parent.verticalCenter
        spacing: M.spacingXs
        MText {
            width: parent.width
            variant: "subtitle"
            text: root.title
            wrapMode: Text.WordWrap
            elide: Text.ElideNone
        }
        MText {
            width: parent.width
            variant: "caption"
            color: swipe.progress >= 1 ? M.ink : M.inkMuted
            text: qsTr("Swipe right to go back")
            wrapMode: Text.WordWrap
            elide: Text.ElideNone
        }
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
