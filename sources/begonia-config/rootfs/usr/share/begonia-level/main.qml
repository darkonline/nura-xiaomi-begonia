// Уровень / Level for begonia. Qt Sensors has no accelerometer over
// iio-sensor-proxy, so the IIO device is read from sysfs (world-readable)
// with its mount matrix; file reads need QML_XHR_ALLOW_FILE_READ=1.
// Lying flat: a bubble for two axes; on an edge: the tilt of that edge.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    title: ru ? "Уровень" : "Level"
    width: 420; height: 760

    property string dev: ""          // file:///sys/bus/iio/devices/iio:deviceN/
    property var matrix: [1,0,0, 0,1,0, 0,0,1]
    property real scale: 1
    property real ax: 0               // "up" vector in screen axes (Android convention)
    property real ay: 0
    property real az: 9.81
    property real zeroX: 0            // calibration offsets, degrees
    property real zeroY: 0
    property real zeroEdge: 0
    readonly property real screenTurn: Screen.angleBetween(Screen.orientation, Screen.primaryOrientation) * Math.PI / 180

    function readFile(path) {
        const x = new XMLHttpRequest()
        x.open("GET", path, false)
        x.send()
        return x.status === 0 || x.status === 200 ? x.responseText.trim() : ""
    }
    Component.onCompleted: {
        const accels = ["bmi120", "bmi160", "accel"]
        for (let i = 0; i < 16; i++) {
            const d = "file:///sys/bus/iio/devices/iio:device" + i + "/"
            const n = readFile(d + "name")
            if (n && accels.some(a => n.indexOf(a) >= 0) && readFile(d + "in_accel_x_raw") !== "") {
                dev = d
                break
            }
        }
        if (!dev) return
        scale = parseFloat(readFile(dev + "in_accel_scale")) || 1
        const m = readFile(dev + "in_mount_matrix") || readFile(dev + "in_accel_mount_matrix")
        if (m) {
            const v = m.split(/[;,]/).map(t => parseFloat(t))
            if (v.length === 9 && v.every(t => !isNaN(t))) matrix = v
        }
    }
    Timer {
        interval: 50; repeat: true; running: root.dev !== "" && Qt.application.state === Qt.ApplicationActive
        onTriggered: {
            const r = [root.readFile(root.dev + "in_accel_x_raw"),
                       root.readFile(root.dev + "in_accel_y_raw"),
                       root.readFile(root.dev + "in_accel_z_raw")].map(t => parseFloat(t) * root.scale)
            if (r.some(t => isNaN(t))) return
            const m = root.matrix
            // IIO with the mount matrix gives gravity (down); negate for "up"
            const gx = -(m[0]*r[0] + m[1]*r[1] + m[2]*r[2])
            const gy = -(m[3]*r[0] + m[4]*r[1] + m[5]*r[2])
            const gz = -(m[6]*r[0] + m[7]*r[1] + m[8]*r[2])
            // into the axes of the (possibly rotated) screen
            const c = Math.cos(root.screenTurn), s = Math.sin(root.screenTurn)
            const sx = c*gx + s*gy, sy = -s*gx + c*gy
            // light low-pass filter against hand tremor
            root.ax += 0.3 * (sx - root.ax)
            root.ay += 0.3 * (sy - root.ay)
            root.az += 0.3 * (gz - root.az)
        }
    }

    readonly property real g: Math.max(0.1, Math.sqrt(ax*ax + ay*ay + az*az))
    readonly property bool flat: Math.abs(az) / g > 0.8
    // degrees around the screen axes
    readonly property real tiltX: Math.asin(Math.max(-1, Math.min(1, ax / g))) * 180 / Math.PI - zeroX
    readonly property real tiltY: Math.asin(Math.max(-1, Math.min(1, ay / g))) * 180 / Math.PI - zeroY
    // standing on an edge: angle of that edge from the horizon
    readonly property real edge: {
        let a = Math.atan2(ax, ay) * 180 / Math.PI
        a = ((a % 90) + 135) % 90 - 45
        return a - zeroEdge
    }
    readonly property real shownAngle: flat ? Math.sqrt(tiltX*tiltX + tiltY*tiltY) : Math.abs(edge)
    readonly property bool level: dev !== "" && shownAngle < 0.5

    pageStack.initialPage: Kirigami.Page {
        title: root.title
        background: Rectangle {
            color: root.level ? "#2e7d32" : Kirigami.Theme.backgroundColor
            Behavior on color { ColorAnimation { duration: 200 } }
        }
        actions: [
            Kirigami.Action {
                text: root.ru ? "Обнулить" : "Calibrate"
                icon.name: "edit-reset"
                onTriggered: {
                    root.zeroX += root.tiltX
                    root.zeroY += root.tiltY
                    root.zeroEdge += root.edge
                }
            }
        ]
        ColumnLayout {
            anchors.fill: parent

            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.dev !== "" ? root.shownAngle.toFixed(1) + "°"
                                             : (root.ru ? "нет акселерометра" : "no accelerometer")
                font.pixelSize: Kirigami.Units.gridUnit * 4
                font.bold: true
                color: root.level ? "white" : Kirigami.Theme.textColor
            }
            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.flat ? (root.ru ? "положите на поверхность" : "lay it on the surface")
                                : (root.ru ? "приложите краем" : "hold it against an edge")
                opacity: 0.7
                color: root.level ? "white" : Kirigami.Theme.textColor
            }
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                // flat: circular bubble level
                Rectangle {
                    id: ring
                    visible: root.flat
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height) * 0.85
                    height: width; radius: width / 2
                    color: "transparent"
                    border.width: 3; border.color: Kirigami.Theme.textColor
                    opacity: 0.8
                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width * 0.18; height: width; radius: width / 2
                        color: "transparent"; border.width: 2; border.color: Kirigami.Theme.textColor
                    }
                    Rectangle {
                        width: parent.width * 0.16; height: width; radius: width / 2
                        color: root.level ? "white" : Kirigami.Theme.highlightColor
                        // the bubble floats up: opposite to gravity; 15° reaches the rim
                        x: parent.width / 2 - width / 2 + Math.max(-1, Math.min(1, root.tiltX / 15)) * (parent.width / 2 - width / 2)
                        y: parent.height / 2 - height / 2 - Math.max(-1, Math.min(1, root.tiltY / 15)) * (parent.height / 2 - height / 2)
                        Behavior on x { NumberAnimation { duration: 60 } }
                        Behavior on y { NumberAnimation { duration: 60 } }
                    }
                }
                // on an edge: a horizon line turned by the edge angle
                Rectangle {
                    visible: !root.flat
                    anchors.centerIn: parent
                    width: parent.width * 1.5; height: 4
                    color: root.level ? "white" : Kirigami.Theme.highlightColor
                    rotation: -root.edge
                }
            }
        }
    }
}
