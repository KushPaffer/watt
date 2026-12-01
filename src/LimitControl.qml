import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The charge limit, shaped by what the laptop offers: a slider where any
// percentage goes (thresholds), the firmware's own modes (charge_types), or
// on/off for a conservation mode. Dell has both a slider and modes.
ColumnLayout {
    id: control

    required property var limit
    readonly property bool slider: limit.method === "threshold"
    readonly property bool modes: limit.modes.length > 0
    readonly property bool toggle: limit.method === "switch"

    spacing: 8

    function num(value) { return (translator.language, Number(value).toLocaleString(Qt.locale(), 'f', 0)) }

    function modeOption(key) {
        if (key === "Long_Life")
            return { key: key, label: qsTr("Protect"), hint: qsTr("up to ~%1 %").arg(num(80)) }
        if (key === "Standard")
            return { key: key, label: qsTr("Full"), hint: qsTr("up to %1 %").arg(num(100)) }
        if (key === "Fast")
            return { key: key, label: qsTr("Fast"), hint: qsTr("%1 %, quicker").arg(num(100)) }
        if (key === "Adaptive")
            return { key: key, label: qsTr("Adaptive"), hint: qsTr("firmware decides") }
        if (key === "Custom")
            return { key: key, label: qsTr("Custom"), hint: qsTr("the slider's limit") }
        if (key === "Trickle")
            return { key: key, label: qsTr("Trickle"), hint: qsTr("slow, gentle") }
        return { key: key, label: key, hint: "" }
    }
    // Gentlest first, whatever order the kernel lists them in.
    function modeOrder(key) {
        const order = ["Long_Life", "Custom", "Adaptive", "Trickle", "Standard", "Fast"]
        return order.indexOf(key) < 0 ? order.length : order.indexOf(key)
    }
    // + and - in the window, five points at a time.
    function nudge(delta) {
        if (slider)
            limit.setEnd(Math.max(50, Math.min(100, (limit.thresholdActive ? limit.end : 100) + delta)))
    }

    // Any percentage: applied when the handle is let go, since every write
    // reaches the firmware.
    ColumnLayout {
        visible: control.slider
        Layout.fillWidth: true
        spacing: 0
        opacity: control.limit.thresholdActive ? 1 : 0.55

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: qsTr("Charge up to")
                color: "#8a8a93"
                font.pixelSize: 12
            }
            Text {
                text: qsTr("%1 %").arg(control.num(endSlider.value))
                color: "#f2f2f2"
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
        }
        Slider {
            id: endSlider
            Layout.fillWidth: true
            Layout.topMargin: -4
            Layout.bottomMargin: -6
            from: 50
            to: 100
            stepSize: 5
            snapMode: Slider.SnapAlways
            enabled: !control.limit.busy
            value: control.limit.thresholdActive ? control.limit.end : 100
            onPressedChanged: if (!pressed) control.limit.setEnd(value)
            // A binding broken by dragging is restored on the next reading.
            Connections {
                target: control.limit
                function onChanged() {
                    if (!endSlider.pressed)
                        endSlider.value = control.limit.thresholdActive ? control.limit.end : 100
                }
            }
        }
        Text {
            Layout.fillWidth: true
            // With Dell's modes beside it, its Custom button says the same.
            visible: control.limit.thresholdActive || !control.modes
            text: !control.limit.thresholdActive ? qsTr("Pick Custom below, or move the slider, to use this limit.")
                : control.limit.end >= 100 ? qsTr("Charges fully, as without a limit.")
                : control.limit.hasStart ? qsTr("Charging resumes below %1 %.").arg(control.num(control.limit.start))
                : qsTr("Charging stops at the limit; the charger then runs the laptop.")
            color: "#6f6f78"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }
    }

    ModePicker {
        Layout.fillWidth: true
        visible: control.modes
        interactive: !control.limit.busy
        current: control.limit.mode
        // Trickle and Bypass are for docks and kiosks; four buttons fit the card.
        options: control.limit.modes.filter(m => m !== "Trickle" && m !== "Bypass")
                     .sort((a, b) => control.modeOrder(a) - control.modeOrder(b)).slice(0, 4).map(control.modeOption)
        onPicked: key => control.limit.setMode(key)
    }

    ModePicker {
        Layout.fillWidth: true
        visible: control.toggle
        interactive: !control.limit.busy
        current: control.limit.switchOn ? "on" : "off"
        options: [
            { key: "on", label: qsTr("Protect"), hint: qsTr("firmware limit, ~60–80 %") },
            { key: "off", label: qsTr("Full"), hint: qsTr("up to %1 %").arg(control.num(100)) }
        ]
        onPicked: key => control.limit.setSwitch(key === "on")
    }

    Text {
        Layout.fillWidth: true
        visible: control.limit.method === ""
        text: qsTr("This laptop doesn't let Linux limit charging: its battery has no charge threshold, charge mode, or conservation switch.")
        color: "#8a8a93"
        font.pixelSize: 12
        wrapMode: Text.WordWrap
    }
    Text {
        Layout.fillWidth: true
        visible: control.limit.method !== "" && !control.limit.persistent
        text: qsTr("Applies until the next restart: Watt's boot rule isn't installed.")
        color: "#8a8a93"
        font.pixelSize: 11
        wrapMode: Text.WordWrap
    }
    Text {
        Layout.fillWidth: true
        visible: control.limit.error !== ""
        text: control.limit.error
        color: "#ff6b6b"
        font.pixelSize: 12
        wrapMode: Text.WordWrap
    }
}
