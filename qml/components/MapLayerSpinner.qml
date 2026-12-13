import QtQuick 2.6
import "../theme"

// Non-interactive, independent loading indicator. No animation when hidden.
Item {
    id: root
    property color ringColor: "#008577"
    property bool loading: false
    width: 24*M.dp
    height: width
    visible: loading
    Rectangle {
        anchors.fill: parent
        radius: width/2
        color: M.surface
        opacity: 0.92
    }
    Canvas {
        id: ring
        anchors.fill: parent
        anchors.margins: 4*M.dp
        onPaint: {
            var ctx=getContext("2d")
            ctx.clearRect(0,0,width,height)
            var r=Math.min(width,height)/2-1.5*M.dp
            if (r<=0) return
            ctx.lineWidth=2*M.dp
            ctx.lineCap="round"
            ctx.strokeStyle=root.ringColor
            ctx.beginPath()
            ctx.arc(width/2,height/2,r,0,Math.PI*1.45,false)
            ctx.stroke()
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Component.onCompleted: requestPaint()
        RotationAnimation on rotation {
            from: 0
            to: 360
            duration: 900
            loops: Animation.Infinite
            running: root.loading && root.visible && Qt.application.state === Qt.ApplicationActive
        }
    }
    onRingColorChanged: ring.requestPaint()
}
