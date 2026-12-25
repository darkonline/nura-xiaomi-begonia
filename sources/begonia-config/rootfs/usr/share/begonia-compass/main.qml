// Компас / Compass for begonia: Qt Sensors (iio-sensor-proxy backend), so it
// also shows that ordinary Qt applications can use the magnetometer.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Window
import QtSensors
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root
    title: ru ? "Компас" : "Compass"
    width: 420; height: 760
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    // the screen may be rotated: the heading is for the top edge of the device
    readonly property real screenTurn: Screen.angleBetween(Screen.orientation, Screen.primaryOrientation)
    property real heading: compass.reading ? (compass.reading.azimuth + screenTurn + 360) % 360 : 0
    property real shown: heading

    function cardinal(h) {
        const r = ["С", "СВ", "В", "ЮВ", "Ю", "ЮЗ", "З", "СЗ"]
        const e = ["N", "NE", "E", "SE", "S", "SW", "W", "NW"]
        return (ru ? r : e)[Math.round(h / 45) % 8]
    }

    Compass {
        id: compass
        active: true
        dataRate: 10
    }
    // turn the dial the short way round
    onHeadingChanged: {
        let d = ((heading - shown) % 360 + 540) % 360 - 180
        shown += d
    }
    Behavior on shown { NumberAnimation { duration: 150 } }

    pageStack.initialPage: Kirigami.Page {
        title: root.title
        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.largeSpacing

            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: compass.reading ? Math.round(root.heading) + "° " + root.cardinal(root.heading) : "—"
                font.pixelSize: Kirigami.Units.gridUnit * 3
                font.bold: true
            }
            QQC2.Label {
                Layout.alignment: Qt.AlignHCenter
                text: compass.connectedToBackend
                      ? (ru ? "магнитный север" : "magnetic north")
                      : (ru ? "нет датчика компаса" : "no compass sensor")
                opacity: 0.7
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Item {
                    id: dial
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height) * 0.9
                    height: width
                    rotation: -root.shown
                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: "transparent"
                        border.color: Kirigami.Theme.textColor
                        border.width: 2
                        opacity: 0.6
                    }
                    Repeater {
                        model: 72
                        Rectangle {
                            x: dial.width / 2 - width / 2
                            y: 0
                            width: index % 18 === 0 ? 4 : (index % 2 === 0 ? 2 : 1)
                            height: index % 18 === 0 ? dial.width * 0.08 : (index % 2 === 0 ? dial.width * 0.05 : dial.width * 0.03)
                            color: index === 0 ? "#e53935" : Kirigami.Theme.textColor
                            transform: Rotation { origin.x: width / 2; origin.y: dial.width / 2; angle: index * 5 }
                        }
                    }
                    Repeater {
                        model: root.ru ? ["С", "В", "Ю", "З"] : ["N", "E", "S", "W"]
                        QQC2.Label {
                            readonly property real a: index * 90 * Math.PI / 180
                            readonly property real rr: dial.width * 0.36
                            x: dial.width / 2 + rr * Math.sin(a) - width / 2
                            y: dial.height / 2 - rr * Math.cos(a) - height / 2
                            rotation: index * 90
                            text: modelData
                            font.pixelSize: dial.width * 0.09
                            font.bold: true
                            color: index === 0 ? "#e53935" : Kirigami.Theme.textColor
                        }
                    }
                }
                // fixed pointer: where the top of the phone points
                Rectangle {
                    anchors.horizontalCenter: dial.horizontalCenter
                    y: dial.y - height / 2
                    width: 6; height: dial.width * 0.12
                    radius: 3
                    color: Kirigami.Theme.highlightColor
                }
            }

            QQC2.Label {
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.largeSpacing
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                opacity: 0.7
                text: ru ? "Если направление врёт, медленно поверните телефон восьмёркой во все стороны: компас откалибруется сам. Держите подальше от металла и магнитов."
                         : "If the heading is off, slowly turn the phone in a figure eight, every side up: the compass calibrates itself. Keep it away from metal and magnets."
            }
        }
    }
}
