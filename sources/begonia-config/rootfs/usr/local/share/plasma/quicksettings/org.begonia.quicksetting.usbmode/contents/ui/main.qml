// begonia: quick setting that opens the USB mode chooser (begonia-usb-mode).
// No toggle: a tap and a long press both run settingsCommand.
import QtQuick 2.15
import org.kde.plasma.private.mobileshell.quicksettingsplugin as QS

QS.QuickSetting {
    text: Qt.locale().name.startsWith("ru") ? "Режим USB" : "USB mode"
    icon: "drive-removable-media-usb-pendrive"
    enabled: false
    settingsCommand: "begonia-usb-mode"
}
