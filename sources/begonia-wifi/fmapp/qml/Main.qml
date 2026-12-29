// SPDX-License-Identifier: GPL-2.0
// FM radio window: the station (frequency, RDS name, radio text, signal),
// the sound bars, the controls; below, the saved and the found stations.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.begonia.fmradio

Kirigami.ApplicationWindow {
    id: root

    title: i18nc("@title:window", "FM Radio")
    width: Kirigami.Units.gridUnit * 24
    height: Kirigami.Units.gridUnit * 42
    minimumWidth: Kirigami.Units.gridUnit * 15
    minimumHeight: Kirigami.Units.gridUnit * 20

    // removing a saved station can be undone for a while
    function removeSaved(freq) {
        const title = Radio.stationTitle(freq);
        Radio.setSaved(freq, false);
        showPassiveNotification(i18nc("@info", "“%1” removed from saved", title), "long",
                                i18nc("@action:button", "Undo"), () => Radio.setSaved(freq, true));
    }

    function decimal(v) {
        return Number(v).toLocaleString(Qt.locale(), 'f', 1);
    }

    Kirigami.Action {
        id: saveAction
        icon.name: Radio.saved ? "starred-symbolic" : "non-starred-symbolic"
        text: Radio.saved ? i18nc("@action:button", "Remove from saved") : i18nc("@action:button", "Save station")
        displayHint: Kirigami.DisplayHint.IconOnly | Kirigami.DisplayHint.KeepVisible
        onTriggered: Radio.saved ? root.removeSaved(Radio.frequency) : Radio.setSaved(Radio.frequency, true)
    }

    Kirigami.Action {
        id: scanAction
        icon.name: "edit-find"
        text: Radio.scanning ? i18nc("@action:button", "Scanning…") : i18nc("@action:button", "Find stations")
        enabled: !Radio.scanning
        displayHint: Kirigami.DisplayHint.KeepVisible
        onTriggered: Radio.scan()
    }

    pageStack.initialPage: Kirigami.Page {
        id: page

        title: i18nc("@title", "FM Radio")
        padding: 0

        actions: [saveAction, scanAction]

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.largeSpacing
                Layout.bottomMargin: 0
                type: Kirigami.MessageType.Warning
                icon.name: "audio-headphones"
                text: i18nc("@info", "Connect wired headphones: they are the antenna.")
                visible: !Radio.antenna
            }

            ColumnLayout {
                id: player

                Layout.fillWidth: true
                Layout.maximumWidth: Kirigami.Units.gridUnit * 30
                Layout.alignment: Qt.AlignHCenter
                Layout.margins: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: Radio.frequencyText
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 2.4
                    font.weight: Font.Bold
                    font.features: { "tnum": 1 }
                }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    level: 2
                    text: Radio.name
                    elide: Text.ElideRight
                    opacity: Radio.nameLive ? 1 : 0.6
                    visible: text.length > 0
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: Radio.radioText
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    opacity: 0.8
                    visible: text.length > 0
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: Radio.status
                    wrapMode: Text.Wrap
                    font: Kirigami.Theme.smallFont
                    opacity: 0.7
                }

                Spectrum {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 4
                    Layout.topMargin: Kirigami.Units.smallSpacing
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.largeSpacing
                    enabled: !Radio.scanning

                    QQC2.ToolButton {
                        icon.name: "media-skip-backward"
                        text: i18nc("@action:button", "Previous station")
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: Radio.jump(-1)
                    }
                    QQC2.Button {
                        text: "−" + root.decimal(0.1)
                        autoRepeat: true
                        QQC2.ToolTip.text: i18nc("@info:tooltip", "%1 lower", Radio.mhzText(10))
                        QQC2.ToolTip.visible: hovered
                        onClicked: Radio.step(-10)
                    }
                    QQC2.RoundButton {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 3.5
                        Layout.preferredHeight: Kirigami.Units.gridUnit * 3.5
                        highlighted: true
                        icon.name: Radio.playing ? "media-playback-stop" : "media-playback-start"
                        icon.width: Kirigami.Units.iconSizes.medium
                        icon.height: Kirigami.Units.iconSizes.medium
                        text: Radio.playing ? i18nc("@action:button", "Stop") : i18nc("@action:button", "Listen")
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: Radio.togglePlaying()
                    }
                    QQC2.Button {
                        text: "+" + root.decimal(0.1)
                        autoRepeat: true
                        QQC2.ToolTip.text: i18nc("@info:tooltip", "%1 higher", Radio.mhzText(10))
                        QQC2.ToolTip.visible: hovered
                        onClicked: Radio.step(10)
                    }
                    QQC2.ToolButton {
                        icon.name: "media-skip-forward"
                        text: i18nc("@action:button", "Next station")
                        display: QQC2.AbstractButton.IconOnly
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered
                        onClicked: Radio.jump(1)
                    }
                }

                QQC2.ProgressBar {
                    Layout.fillWidth: true
                    visible: Radio.scanning
                    from: 0
                    to: 1
                    indeterminate: Radio.scanProgress < 0
                    value: Math.max(0, Radio.scanProgress)
                }
            }

            QQC2.TabBar {
                id: tabs

                Layout.fillWidth: true
                Component.onCompleted: currentIndex = Radio.savedCount > 0 ? 0 : 1

                QQC2.TabButton {
                    text: Radio.savedCount > 0 ? i18nc("@title:tab", "Saved (%1)", Radio.savedCount)
                                               : i18nc("@title:tab", "Saved")
                }
                QQC2.TabButton {
                    text: Radio.foundCount > 0 ? i18nc("@title:tab", "Found (%1)", Radio.foundCount)
                                               : i18nc("@title:tab", "Found")
                }
            }

            Connections {
                target: Radio
                function onScanDone() {
                    tabs.currentIndex = 1;
                }
            }

            QQC2.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: list

                    readonly property bool savedTab: tabs.currentIndex === 0

                    clip: true
                    model: savedTab ? Radio.savedModel : Radio.foundModel
                    enabled: !Radio.scanning
                    topMargin: Kirigami.Units.smallSpacing
                    bottomMargin: Kirigami.Units.smallSpacing

                    delegate: Delegates.RoundedItemDelegate {
                        id: station

                        required property int index
                        required property int freq
                        required property string title
                        required property string subtitle
                        required property bool current
                        required property bool saved

                        text: title
                        highlighted: current
                        onClicked: Radio.tune(freq)

                        contentItem: RowLayout {
                            spacing: Kirigami.Units.smallSpacing

                            Kirigami.Icon {
                                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                                source: "media-playback-playing"
                                opacity: station.current && Radio.playing ? 1 : 0
                            }
                            Delegates.SubtitleContentItem {
                                Layout.fillWidth: true
                                itemDelegate: station
                                subtitle: station.subtitle
                            }
                            QQC2.ToolButton {
                                icon.name: list.savedTab ? "edit-delete-remove"
                                                         : station.saved ? "starred-symbolic" : "non-starred-symbolic"
                                text: list.savedTab || station.saved ? i18nc("@action:button", "Remove from saved")
                                                                     : i18nc("@action:button", "Save station")
                                display: QQC2.AbstractButton.IconOnly
                                QQC2.ToolTip.text: text
                                QQC2.ToolTip.visible: hovered
                                onClicked: station.saved ? root.removeSaved(station.freq)
                                                         : Radio.setSaved(station.freq, true)
                            }
                        }
                    }

                    Kirigami.PlaceholderMessage {
                        anchors.centerIn: parent
                        width: parent.width - Kirigami.Units.gridUnit * 4
                        visible: list.count === 0
                        icon.name: list.savedTab ? "non-starred-symbolic" : "edit-find"
                        text: list.savedTab ? i18nc("@info:placeholder", "No saved stations")
                            : Radio.didScan ? i18nc("@info:placeholder", "Nothing found")
                                            : i18nc("@info:placeholder", "No scan yet")
                        explanation: list.savedTab ? i18nc("@info:placeholder", "Find stations and mark the ones you like with a star.")
                                   : Radio.didScan ? i18nc("@info:placeholder", "Check the headphones: they are the antenna.")
                                                   : ""
                        helpfulAction: list.savedTab && Radio.foundCount > 0 ? null : scanAction
                    }
                }
            }
        }
    }
}
