// SPDX-FileCopyrightText: 2022 Devin Lin <devin@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later
//
// begonia: copy of the Plasma Mobile 6.8.4 flashlight tile
// (/usr/share/plasma/quicksettings/org.kde.plasma.quicksetting.flashlight),
// found first through /usr/local/share. Only change: a long press opens the
// Torch app with the brightness slider, as on iOS. Compare with the original
// after a plasma-mobile update.

import QtQuick 2.15

import org.kde.plasma.quicksetting.flashlight
import org.kde.plasma.private.mobileshell.quicksettingsplugin as QS

QS.QuickSetting {
    text: i18n("Flashlight")
    icon: FlashlightUtil.torchEnabled ? "flashlight-on" : "flashlight-off"
    enabled: FlashlightUtil.torchEnabled
    available: FlashlightUtil.available
    settingsCommand: "begonia-torch"
    function toggle() {
        FlashlightUtil.toggleTorch()
    }
}
