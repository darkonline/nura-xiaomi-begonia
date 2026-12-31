// SPDX-License-Identifier: GPL-2.0
// Neural Camera: the viewfinder, the square the network looks at, its three
// best guesses and how fast the VPU (or the CPU) gives them.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQml.Models
import QtMultimedia
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.begonia.neuralcamera

Kirigami.ApplicationWindow {
    id: root

    title: i18n("Neural Camera")
    width: Kirigami.Units.gridUnit * 22
    height: Kirigami.Units.gridUnit * 40
    minimumWidth: Kirigami.Units.gridUnit * 16

    pageStack.initialPage: viewPage
    pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar

    CameraSource {
        id: camera
        videoSink: video.videoSink
        // the camera works only while the window is in front: no frames, no
        // power spent in the background
        active: Qt.application.state === Qt.ApplicationActive && root.visible
                && root.pageStack.layers.depth === 1
    }

    Recognizer {
        id: recognizer
        source: camera
        enabled: camera.running
    }

    Kirigami.Page {
        id: viewPage

        title: i18n("Neural Camera")
        padding: 0

        actions: [
            Kirigami.Action {
                icon.name: "color-management"
                text: i18n("Theme")
                displayHint: Kirigami.DisplayHint.AlwaysHide
                Kirigami.Action {
                    text: i18nc("@option:radio colour theme", "System")
                    checkable: true
                    checked: Theme.mode === Theme.System
                    onTriggered: Theme.mode = Theme.System
                }
                Kirigami.Action {
                    text: i18nc("@option:radio colour theme", "Dark")
                    checkable: true
                    checked: Theme.mode === Theme.Dark
                    onTriggered: Theme.mode = Theme.Dark
                }
                Kirigami.Action {
                    text: i18nc("@option:radio colour theme", "Light")
                    checkable: true
                    checked: Theme.mode === Theme.Light
                    onTriggered: Theme.mode = Theme.Light
                }
            },
            Kirigami.Action {
                icon.name: "help-about"
                text: i18n("About Neural Camera")
                displayHint: Kirigami.DisplayHint.AlwaysHide
                onTriggered: root.pageStack.layers.push(aboutPage)
            }
        ]

        Rectangle {
            anchors.fill: parent
            color: "black"
        }

        VideoOutput {
            id: video
            anchors.fill: parent
            fillMode: VideoOutput.PreserveAspectFit
            // VideoOutput turns counter-clockwise, libcamera's Rotation is
            // the clockwise correction
            orientation: (360 - camera.rotation) % 360
            // the front camera as a mirror, like any camera application
            transform: Scale {
                origin.x: video.width / 2
                xScale: camera.front ? -1 : 1
            }
        }

        // the part of the frame the network looks at
        Rectangle {
            readonly property real side: Math.min(video.contentRect.width, video.contentRect.height)
            visible: camera.running
            x: video.contentRect.x + (video.contentRect.width - side) / 2
            y: video.contentRect.y + (video.contentRect.height - side) / 2
            width: side
            height: side
            color: "transparent"
            border.color: Qt.rgba(1, 1, 1, 0.7)
            border.width: 2
            radius: Kirigami.Units.cornerRadius
        }

        // the camera: a round button over the viewfinder, a menu of all
        // the cameras PipeWire shows (names as the system gives them)
        QQC2.RoundButton {
            id: cameraButton
            anchors {
                top: parent.top
                right: parent.right
                margins: Kirigami.Units.largeSpacing
            }
            visible: camera.cameras.length > 1
            icon.name: "camera-photo-symbolic"
            icon.width: Kirigami.Units.iconSizes.smallMedium
            icon.height: Kirigami.Units.iconSizes.smallMedium
            padding: Kirigami.Units.largeSpacing
            text: i18n("Camera")
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: i18n("Choose the camera")
            onClicked: cameraMenu.popup(cameraButton, 0, cameraButton.height)

            QQC2.Menu {
                id: cameraMenu
                Instantiator {
                    model: camera.cameras
                    delegate: QQC2.MenuItem {
                        required property string modelData
                        required property int index
                        text: modelData
                        checkable: true
                        checked: camera.current === index
                        onTriggered: camera.current = index
                    }
                    onObjectAdded: (index, object) => cameraMenu.insertItem(index, object)
                    onObjectRemoved: (index, object) => cameraMenu.removeItem(object)
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: !camera.running
            icon.name: camera.error ? "dialog-warning" : "camera-photo"
            text: camera.error ? camera.error : i18n("Starting the camera…")
            helpfulAction: Kirigami.Action {
                enabled: camera.error !== ""
                icon.name: "view-refresh"
                text: i18n("Try again")
                onTriggered: camera.refresh()
            }
        }

        // results
        Kirigami.AbstractCard {
            id: card
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
                margins: Kirigami.Units.largeSpacing
            }
            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    visible: recognizer.error !== ""
                    type: Kirigami.MessageType.Warning
                    text: recognizer.error
                }

                Repeater {
                    model: recognizer.results
                    delegate: ColumnLayout {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: 0
                        RowLayout {
                            Layout.fillWidth: true
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: modelData.label
                                elide: Text.ElideRight
                                font.bold: index === 0
                                font.pointSize: index === 0 ? Kirigami.Theme.defaultFont.pointSize * 1.3
                                                            : Kirigami.Theme.defaultFont.pointSize
                            }
                            QQC2.Label {
                                text: i18nc("percent", "%1 %", Math.round(modelData.score * 100))
                                color: Kirigami.Theme.disabledTextColor
                            }
                        }
                        QQC2.ProgressBar {
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: modelData.score
                        }
                    }
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    visible: recognizer.results.length === 0 && recognizer.error === ""
                    text: camera.running ? i18n("Loading the neural network…") : ""
                    color: Kirigami.Theme.disabledTextColor
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing

                    QQC2.ButtonGroup { id: where }
                    QQC2.Button {
                        text: i18nc("the AI processor of the phone", "VPU")
                        checkable: true
                        checked: recognizer.useVpu
                        QQC2.ButtonGroup.group: where
                        onClicked: recognizer.useVpu = true
                    }
                    QQC2.Button {
                        text: i18nc("the main processor", "CPU")
                        checkable: true
                        checked: !recognizer.useVpu
                        QQC2.ButtonGroup.group: where
                        onClicked: recognizer.useVpu = false
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignRight
                        visible: recognizer.connected && recognizer.results.length > 0
                        text: i18nc("speed of the network: time per frame, frames per second",
                                    "%1 ms · %2/s", recognizer.inferenceMs.toFixed(1), recognizer.rate.toFixed(0))
                        color: Kirigami.Theme.disabledTextColor
                    }
                }
            }
        }
    }

    Component {
        id: aboutPage
        FormCard.AboutPage {
            aboutData: About
        }
    }
}
