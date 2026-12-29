import QtQuick 2.4
import SystemUIComponent 1.0

StarfishSystemUIWindow {
    id: root
    property int corner: 0
    property bool still: false
    property bool solid: false
    property real angle: 0
    property real progress: 0
    Behavior on progress { NumberAnimation { duration: root.still ? 0 : 260; easing.type: Easing.OutCubic } }
    function finish() { root.hide(); root.exit() }
    Connections {
        target: root.lifeCycleStatus
        onLaunch: {
            var p = payload && (payload.params || payload)
            if (!p || !p.message) { root.finish(); return }
            caption.text = p.message
            root.corner = p.corner || 0
            root.angle = p.angle || 0
            root.still = !!p.still
            root.solid = !!p.solid
            moon.requestPaint()
            stay.interval = (p.seconds || 5) * 1000
            root.show()
            if (p.sound) audio.source = "Sounds.qml"
            root.progress = 1
            stay.restart()
        }
        onClose: root.finish()
    }
    Loader { id: audio; onLoaded: item.select() }
    Timer { id: stay; onTriggered: { root.progress = 0; leave.start() } }
    Timer { id: leave; interval: 280; onTriggered: root.finish() }
    Item {
        width: 1920; height: 1080
        scale: root.width / 1920
        transformOrigin: Item.TopLeft
        Item {
            width: caption.paintedWidth + 122; height: 86
            x: (root.corner % 2) ? 70 - 90*(1-root.progress) : 1850-width+90*(1-root.progress)
            y: root.corner >= 2 ? 928 : 64
            opacity: root.progress
            Glass { anchors.fill: parent; solid: root.solid }
            Canvas {
                id: moon
                x: 22; y: 21; width: 44; height: 44
                onPaint: {
                    var c = getContext("2d")
                    c.clearRect(0,0,44,44)
                    for (var y=-21; y<=21; ++y) {
                        var r = Math.sqrt(441-y*y)
                        c.fillStyle="#8189a2"; c.fillRect(22-r,22+y,2*r,1)
                        c.fillStyle="#ffe2a6"
                        c.fillRect(22+(Math.sin(root.angle)>0?r*Math.cos(root.angle):-r),22+y,r*(1-Math.cos(root.angle)),1)
                    }
                }
            }
            Text {
                id: caption; x: 85; anchors.verticalCenter: parent.verticalCenter
                color: "white"; font.pixelSize: 33; font.bold: true; textFormat: Text.PlainText
            }
        }
    }
}
