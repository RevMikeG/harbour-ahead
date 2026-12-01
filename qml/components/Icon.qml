import QtQuick 2.6
import Sailfish.Silica 1.0
import "../theme"
import "../theme/Icons.js" as Icons

Item {
    id: root
    property string name: ""
    property real size: 24 * M.dp
    property color color: M.ink
    width: size
    height: size

    // Prefer Sailfish interface icons. Keep the detailed manoeuvre and
    // transport glyphs when no matching native icon is available.
    readonly property var nativeNames: ({
        "search": "search", "menu": "menu", "arrow_back": "back",
        "close": "close", "my_location": "gps", "home": "home",
        "settings": "settings", "info": "about", "history": "history",
        "check_circle": "accept", "error": "warning", "warning": "warning",
        "chevron_right": "right", "chevron_left": "left",
        "expand_more": "down", "expand_less": "up",
        "volume_up": "speaker", "volume_off": "mute",
        "delete": "delete", "download": "download", "add": "add",
        "remove": "remove", "play_arrow": "play", "stop": "stop",
        "photo_camera": "camera", "mic": "microphone"
    })
    readonly property string nativeName: nativeNames[name] || ""

    Image {
        id: nativeIcon
        anchors.fill: parent
        source: root.nativeName.length ? "image://theme/icon-m-" + root.nativeName + "?" + root.color : ""
        fillMode: Image.PreserveAspectFit
        visible: status === Image.Ready
    }

    Text {
        anchors.fill: parent
        visible: !nativeIcon.visible
        text: Icons.glyph(root.name)
        color: root.color
        font.family: "Material Icons Round"
        font.pixelSize: root.size
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        renderType: Text.NativeRendering
    }
}
