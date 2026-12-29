// SPDX-License-Identifier: GPL-2.0
// The bars of the sound (Radio.spectrum); dots at rest.
import QtQuick
import org.kde.kirigami as Kirigami
import org.begonia.fmradio

Item {
    id: viz

    readonly property var spectrum: Radio.spectrum
    readonly property var levels: spectrum.levels	// one copy of the list a frame
    readonly property int bars: spectrum.bars
    readonly property real gap: Math.max(2, width / bars * 0.28)
    readonly property real barWidth: Math.max(1, (width - gap * (bars - 1)) / bars)
    readonly property color tint: Kirigami.Theme.highlightColor

    Repeater {
        model: viz.bars

        Rectangle {
            required property int index
            readonly property real level: viz.levels[index] ?? 0

            x: index * (viz.barWidth + viz.gap)
            width: viz.barWidth
            height: viz.barWidth + level * (viz.height - viz.barWidth)
            anchors.bottom: parent.bottom
            radius: viz.barWidth / 2
            color: viz.tint
            opacity: 0.3 + 0.7 * level		// not a new colour each frame
        }
    }
}
