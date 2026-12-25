// Фонарик / Torch for begonia: on/off and brightness of the flash LED
// (/sys/class/leds/white:flash, 0..max_brightness, world-writable via udev).
// Plain QML: file access needs QML_XHR_ALLOW_FILE_READ/WRITE=1 (see .desktop).
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    readonly property string led: "file:///sys/class/leds/white:flash/"
    property int maxLevel: 1
    property int level: 0          // current LED brightness
    property int chosen: 0         // brightness used when switched on
    title: ru ? "Фонарик" : "Torch"
    width: 420; height: 760

    function readFile(name) {
        const x = new XMLHttpRequest()
        x.open("GET", led + name, false)
        x.send()
        return parseInt(x.responseText)
    }
    function setLevel(v) {
        const x = new XMLHttpRequest()
        // a synchronous PUT to a local file writes nothing (Qt 6.12)
        x.open("PUT", led + "brightness")
        x.send(String(v))
        level = v
    }
    Component.onCompleted: {
        maxLevel = Math.max(1, readFile("max_brightness") || 1)
        level = readFile("brightness") || 0
        chosen = level > 0 ? level : maxLevel
    }
    // the Plasma tile may switch the LED too
    Timer {
        interval: 1000; repeat: true; running: true
        onTriggered: root.level = root.readFile("brightness") || 0
    }

    pageStack.initialPage: Kirigami.Page {
        title: root.title
        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.gridUnit

            Item { Layout.fillHeight: true }

            QQC2.RoundButton {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: Kirigami.Units.gridUnit * 9
                implicitHeight: implicitWidth
                icon.name: "flashlight-on"
                icon.width: Kirigami.Units.gridUnit * 4
                icon.height: Kirigami.Units.gridUnit * 4
                checkable: true
                checked: root.level > 0
                onClicked: root.setLevel(root.level > 0 ? 0 : root.chosen)
                Accessible.name: root.level > 0 ? (root.ru ? "Выключить" : "Turn off")
                                                : (root.ru ? "Включить" : "Turn on")
            }
            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.level > 0 ? Math.round(100 * root.level / root.maxLevel) + " %"
                                     : (root.ru ? "выключен" : "off")
                font.pixelSize: Kirigami.Units.gridUnit * 2
            }
            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: root.ru ? "Яркость" : "Brightness"
                opacity: 0.7
            }
            QQC2.Slider {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.gridUnit * 2
                Layout.rightMargin: Kirigami.Units.gridUnit * 2
                from: 1; to: root.maxLevel; stepSize: 1; snapMode: QQC2.Slider.SnapAlways
                value: root.chosen
                onMoved: {
                    root.chosen = value
                    root.setLevel(value)
                }
            }
            Item { Layout.fillHeight: true }
        }
    }
}
