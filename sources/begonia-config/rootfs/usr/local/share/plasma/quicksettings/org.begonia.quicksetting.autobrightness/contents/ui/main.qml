// begonia: quick setting for KWin's automatic brightness. The display
// settings page (kcm_kscreen) does not fit the phone screen, so this is the
// only way to reach the switch. State and switching go through
// begonia-autobrightness (kscreen-doctor); the state is read when the tile
// is created and after a tap (nothing else on the phone can switch it).
import QtQuick
import org.kde.plasma.plasma5support as P5Support
import org.kde.plasma.private.mobileshell.quicksettingsplugin as QS

QS.QuickSetting {
    id: root
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    property bool autoOn: false

    text: ru ? "Автояркость" : "Auto brightness"
    icon: "brightness-high"
    enabled: autoOn
    status: autoOn ? (ru ? "Вкл." : "On") : (ru ? "Выкл." : "Off")
    settingsCommand: "plasma-open-settings kcm_kscreen"

    function run(arg) {
        exec.connectSource("begonia-autobrightness " + arg);
    }

    function toggle() {
        autoOn = !autoOn;             // at once; corrected by the reply
        run(autoOn ? "on" : "off");
    }

    P5Support.DataSource {
        id: exec
        engine: "executable"
        connectedSources: []
        onNewData: (source, data) => {
            const out = (data["stdout"] || "").trim();
            if (out === "on" || out === "off")
                root.autoOn = out === "on";
            disconnectSource(source);
        }
    }


    Component.onCompleted: run("status")
}
