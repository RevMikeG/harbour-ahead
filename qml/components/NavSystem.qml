import QtQuick 2.6
import Nemo.KeepAlive 1.2
import Nemo.Notifications 1.0

// Platform services for navigation on Sailfish OS. The Android build
// replaces this file (android/qml/components/NavSystem.qml) with the same
// interface.
Item {
    // Guidance is running: keep the CPU (and so GPS and timers) alive.
    property bool active: false
    // Keep the display lit as well.
    property bool screenOn: false

    // Published for alight/alightNow/missed so a transit rider with the
    // screen off (or the app minimised) still gets woken up in time.
    function notify(text) {
        notification.previewSummary = text
        notification.summary = text
        notification.publish()
    }

    KeepAlive { enabled: active }

    property bool managesDisplay: false
    function updateDisplayRequest() {
        if (managesDisplay)
            DisplayBlanking.setPreventBlanking(screenOn)
    }
    onScreenOnChanged: updateDisplayRequest()
    onManagesDisplayChanged: updateDisplayRequest()
    Component.onCompleted: updateDisplayRequest()

    Notification {
        id: notification
        appName: "Ahead"
        category: "x-ahead.transit"
        urgency: Notification.Critical
    }

    Component.onDestruction: if (managesDisplay) DisplayBlanking.setPreventBlanking(false)
}
