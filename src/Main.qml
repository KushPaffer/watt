import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1200
    height: 800
    minimumWidth: 980
    minimumHeight: 720
    visible: true
    title: "Watt"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    readonly property var bat: backend.battery
    readonly property var sys: backend.system
    readonly property var usage: backend.apps
    readonly property var profiles: backend.profiles
    readonly property var nas: backend.nas
    readonly property color danger: "#ff6b6b"
    readonly property var spans: [3600, 21600, 86400, 604800]

    property bool helpVisible: false
    property bool chartShowsPower: false

    // Numbers follow the Omarchy language's separators; reading
    // translator.language makes bindings re-render when it changes.
    function num(value, decimals) {
        return (translator.language, Number(value).toLocaleString(Qt.locale(), 'f', decimals))
    }
    function duration(minutes) {
        if (minutes < 0)
            return "–"
        const h = Math.floor(minutes / 60), m = minutes % 60
        return h > 0 ? qsTr("%1 h %2 min").arg(num(h, 0)).arg(num(m, 0)) : qsTr("%1 min").arg(num(m, 0))
    }
    function spanLabel(seconds) {
        return seconds === 3600 ? qsTr("1 h") : seconds === 21600 ? qsTr("6 h")
             : seconds === 86400 ? qsTr("24 h") : qsTr("7 days")
    }
    function statusLine() {
        if (!bat.present)
            return qsTr("No battery found")
        if (bat.status === "Charging")
            return qsTr("Charging")
        if (bat.status === "Discharging")
            return qsTr("On battery")
        if (bat.status === "Full")
            return qsTr("Full")
        if (bat.acOnline && bat.limitPercent < 100)
            return qsTr("Held at the limit")
        return qsTr("Not charging")
    }
    function statusDetail() {
        if (!bat.present)
            return ""
        if (bat.status === "Charging")
            return bat.minutesRemaining >= 0
                   ? qsTr("%1 until %2 %").arg(duration(bat.minutesRemaining)).arg(num(bat.limitPercent, 0))
                   : qsTr("Charging to %1 %").arg(num(bat.limitPercent, 0))
        if (bat.status === "Discharging")
            return bat.minutesRemaining >= 0 ? qsTr("%1 left").arg(duration(bat.minutesRemaining)) : ""
        if (bat.acOnline)
            return qsTr("The charger powers the laptop, the battery rests")
        return ""
    }
    function chargeModeOption(key) {
        if (key === "Long_Life")
            return { key: key, label: qsTr("Protect"), hint: qsTr("up to ~%1 %").arg(num(80, 0)) }
        if (key === "Standard")
            return { key: key, label: qsTr("Full"), hint: qsTr("up to %1 %").arg(num(100, 0)) }
        if (key === "Fast")
            return { key: key, label: qsTr("Fast"), hint: qsTr("%1 %, quicker").arg(num(100, 0)) }
        if (key === "Adaptive")
            return { key: key, label: qsTr("Adaptive"), hint: qsTr("firmware decides") }
        return { key: key, label: key, hint: "" }
    }
    function modeOrder(key) {
        const order = ["Long_Life", "Adaptive", "Standard", "Fast"]
        return order.indexOf(key) < 0 ? order.length : order.indexOf(key)
    }
    function profileOption(key) {
        if (key === "power-saver")
            return { key: key, label: qsTr("Power saver"), hint: qsTr("long runtime") }
        if (key === "balanced")
            return { key: key, label: qsTr("Balanced"), hint: qsTr("everyday") }
        if (key === "performance")
            return { key: key, label: qsTr("Performance"), hint: qsTr("games, builds") }
        return { key: key, label: key, hint: "" }
    }
    function setSpan(index) { bat.historySpan = spans[index] }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.toggleLimit() }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; onActivated: bat.setChargeMode("Fast") }
    Shortcut { sequence: "P"; context: Qt.ApplicationShortcut; onActivated: profiles.cycle() }
    Shortcut { sequence: "C"; context: Qt.ApplicationShortcut; onActivated: win.chartShowsPower = !win.chartShowsPower }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; onActivated: win.setSpan(0) }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; onActivated: win.setSpan(1) }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; onActivated: win.setSpan(2) }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; onActivated: win.setSpan(3) }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 14

            // Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Bolt { width: 14; height: 22 }
                Text {
                    text: "Watt"
                    color: "#f2f2f2"
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                Text {
                    text: bat.model
                    color: "#5d5d66"
                    font.pixelSize: 13
                    Layout.alignment: Qt.AlignBaseline
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: "#1c1c22"
                    border.color: "#2a2a31"
                    implicitWidth: sourceText.implicitWidth + 22
                    implicitHeight: 28
                    Text {
                        id: sourceText
                        anchors.centerIn: parent
                        text: bat.acOnline ? qsTr("Charger connected") : qsTr("On battery")
                        color: bat.acOnline ? theme.accent : "#c8c8cf"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }
                }
                Text {
                    text: qsTr("? shortcuts")
                    color: "#5d5d66"
                    font.pixelSize: 12
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: win.helpVisible = true }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 14

                // Left: the battery and the power profile.
                ColumnLayout {
                    Layout.preferredWidth: 370
                    Layout.maximumWidth: 370
                    Layout.fillHeight: true
                    spacing: 14

                    CardBox {
                        title: qsTr("Battery")
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12

                            ChargeRing {
                                // The ring takes whatever height is left, so the
                                // NAS tile fits without pushing the rest out.
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.preferredHeight: 220
                                Layout.minimumHeight: 150
                                value: bat.percent
                                limit: bat.limitPercent
                                charging: bat.status === "Charging"
                                held: bat.acOnline && bat.status !== "Charging" && bat.status !== "Discharging"
                                color: !charging && bat.percent <= 15 ? win.danger : theme.accent
                                label: win.statusLine()
                            }
                            Text {
                                Layout.fillWidth: true
                                Layout.topMargin: -18
                                horizontalAlignment: Text.AlignHCenter
                                text: win.statusDetail()
                                color: "#8a8a93"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                text: qsTr("Charge limit")
                                color: "#c8c8cf"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                Layout.topMargin: 4
                            }
                            ModePicker {
                                Layout.fillWidth: true
                                visible: bat.chargeModes.length > 0
                                interactive: !bat.busy
                                current: bat.chargeMode
                                // Gentlest first, whatever order the kernel lists them in.
                                options: bat.chargeModes.slice().sort((a, b) => win.modeOrder(a) - win.modeOrder(b)).map(win.chargeModeOption)
                                onPicked: key => bat.setChargeMode(key)
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: bat.present && bat.chargeModes.length === 0
                                text: qsTr("This laptop doesn't let Linux limit charging (no charge_types for the battery).")
                                color: "#8a8a93"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: bat.error !== ""
                                text: bat.error
                                color: win.danger
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }

                            // The NAS pool, when /etc/fstab mounts network shares.
                            StatTile {
                                visible: nas.configured
                                Layout.fillWidth: true
                                Layout.preferredHeight: 82
                                Layout.topMargin: 2
                                label: !nas.checked ? qsTr("NAS")
                                       : nas.online ? qsTr("NAS · online") : qsTr("NAS · not reachable")
                                value: nas.online ? qsTr("%1 of %2 TB").arg(win.num(nas.usedTB, 1)).arg(win.num(nas.totalTB, 1)) : "–"
                                detail: !nas.checked ? qsTr("Checking %1 …").arg(nas.host)
                                        : nas.online ? qsTr("%1 TB free · %2 % used").arg(win.num(nas.totalTB - nas.usedTB, 1))
                                                                                  .arg(win.num(100 * nas.usedTB / Math.max(nas.totalTB, 0.001), 0))
                                        : qsTr("%1 doesn't answer – away from home?").arg(nas.host)
                                level: nas.online && nas.totalTB > 0 ? nas.usedTB / nas.totalTB : -1
                                warning: level >= 0.9
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 10
                                rowSpacing: 10

                                Repeater {
                                    model: [
                                        { label: qsTr("Power"), value: bat.powerW > 0 ? qsTr("%1 W").arg(win.num(bat.powerW, 1)) : "–",
                                          detail: bat.status === "Charging" ? qsTr("into the battery") : bat.status === "Discharging" ? qsTr("from the battery") : qsTr("idle") },
                                        { label: qsTr("Health"), value: qsTr("%1 %").arg(win.num(bat.health, 0)),
                                          detail: qsTr("%1 of %2 Wh").arg(win.num(bat.energyFullWh, 1)).arg(win.num(bat.energyDesignWh, 1)) },
                                        { label: qsTr("Charge cycles"), value: win.num(bat.cycles, 0), detail: "" },
                                        { label: qsTr("Energy"), value: qsTr("%1 Wh").arg(win.num(bat.energyNowWh, 1)),
                                          detail: qsTr("%1 V").arg(win.num(bat.voltage, 2)) }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        implicitHeight: 62
                                        color: "#1c1c22"
                                        radius: Math.min(6, theme.radius)
                                        Column {
                                            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                                            spacing: 1
                                            Text { text: modelData.label; color: "#8a8a93"; font.pixelSize: 11; font.weight: Font.DemiBold; width: parent.width; elide: Text.ElideRight }
                                            Text { text: modelData.value; color: "#f2f2f2"; font.pixelSize: 17; font.weight: Font.Medium }
                                            Text { visible: text !== ""; text: modelData.detail; color: "#6f6f78"; font.pixelSize: 11; width: parent.width; elide: Text.ElideRight }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    CardBox {
                        title: qsTr("Power profile")
                        Layout.fillWidth: true
                        Layout.preferredHeight: profiles.error !== "" && profiles.available.length > 0 ? 128 : 106

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 8
                            ModePicker {
                                Layout.fillWidth: true
                                visible: profiles.available.length > 0
                                current: profiles.active
                                options: profiles.available.map(win.profileOption)
                                onPicked: key => profiles.set(key)
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: profiles.error !== ""
                                text: profiles.error
                                color: win.danger
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }

                // Right: history, system, and apps.
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 14

                    CardBox {
                        title: win.chartShowsPower ? qsTr("Power draw") : qsTr("Charge level")
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 250

                        extras: [
                            ModePicker {
                                width: 170
                                current: win.chartShowsPower ? "power" : "charge"
                                options: [{ key: "charge", label: qsTr("Charge") }, { key: "power", label: qsTr("Power") }]
                                onPicked: key => win.chartShowsPower = key === "power"
                            },
                            Item { width: 10; height: 1 },
                            ModePicker {
                                width: 250
                                current: String(bat.historySpan)
                                options: win.spans.map(s => ({ key: String(s), label: win.spanLabel(s) }))
                                onPicked: key => bat.historySpan = Number(key)
                            }
                        ]

                        HistoryChart {
                            anchors.fill: parent
                            anchors.topMargin: 12
                            points: win.chartShowsPower ? bat.rateHistory : bat.chargeHistory
                            span: bat.historySpan
                            yMax: {
                                if (!win.chartShowsPower)
                                    return 100
                                let top = 10
                                for (const p of bat.rateHistory)
                                    top = Math.max(top, p.v)
                                return Math.ceil(top / 10) * 10
                            }
                            unit: win.chartShowsPower ? "W" : "%"
                            decimals: win.chartShowsPower ? 1 : 0
                            limit: win.chartShowsPower ? 0 : bat.limitPercent
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredHeight: 440
                        spacing: 14

                        CardBox {
                            title: qsTr("System")
                            Layout.preferredWidth: 360
                            Layout.maximumWidth: 360
                            Layout.fillHeight: true

                            GridLayout {
                                anchors.fill: parent
                                columns: 2
                                columnSpacing: 8
                                rowSpacing: 8

                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("CPU")
                                    value: qsTr("%1 %").arg(win.num(sys.cpu, 0))
                                    detail: (sys.cpuTemp >= 0 ? qsTr("%1 °C").arg(win.num(sys.cpuTemp, 0)) + " · " : "")
                                            + qsTr("%1 GHz").arg(win.num(sys.cpuGHz, 1))
                                    history: sys.cpuHistory
                                }
                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("GPU")
                                    value: sys.gpu >= 0 ? qsTr("%1 %").arg(win.num(sys.gpu, 0)) : "–"
                                    detail: sys.gpuTemp >= 0 ? qsTr("%1 °C").arg(win.num(sys.gpuTemp, 0)) : ""
                                    history: sys.gpuHistory
                                }
                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("Memory")
                                    value: qsTr("%1 GB").arg(win.num(sys.memUsedGB, 1))
                                    detail: qsTr("of %1 GB").arg(win.num(sys.memTotalGB, 0))
                                    history: sys.memHistory
                                }
                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("Chip power")
                                    value: sys.chipW >= 0 ? qsTr("%1 W").arg(win.num(sys.chipW, 1)) : "–"
                                    detail: qsTr("CPU and GPU together")
                                    history: sys.chipHistory
                                    maximum: 20
                                }
                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("Battery power")
                                    value: bat.powerW > 0 ? qsTr("%1 W").arg(win.num(bat.powerW, 1)) : "–"
                                    detail: qsTr("last 5 minutes")
                                    history: bat.powerSamples.map(v => Math.abs(v))
                                    maximum: 20
                                }
                                StatTile {
                                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                                    label: qsTr("Fan")
                                    value: sys.fanRpm > 0 ? qsTr("%1 rpm").arg(win.num(sys.fanRpm, 0)) : sys.fanRpm === 0 ? qsTr("off") : "–"
                                    detail: ""
                                    level: sys.fanRpm >= 0 ? sys.fanRpm / 6000 : -1
                                }
                                StatTile {
                                    Layout.columnSpan: 2
                                    Layout.fillWidth: true; Layout.fillHeight: true
                                    label: qsTr("SSD")
                                    value: qsTr("%1 of %2 GB").arg(win.num(sys.diskUsedGB, 0)).arg(win.num(sys.diskTotalGB, 0))
                                    detail: qsTr("%1 GB free").arg(win.num(sys.diskTotalGB - sys.diskUsedGB, 0))
                                            + (sys.diskTemp >= 0 ? " · " + qsTr("%1 °C").arg(win.num(sys.diskTemp, 0)) : "")
                                    level: sys.diskTotalGB > 0 ? sys.diskUsedGB / sys.diskTotalGB : -1
                                    warning: level >= 0.9
                                }
                            }
                        }

                        CardBox {
                            title: qsTr("Energy by app")
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: appList
                                anchors { left: parent.left; right: parent.right; top: parent.top; bottom: footnote.top; bottomMargin: 8 }
                                clip: true
                                spacing: 4
                                interactive: contentHeight > height
                                model: usage.apps
                                readonly property real topWatts: count > 0 ? usage.apps[0].watts : 1

                                delegate: Item {
                                    id: row
                                    required property var modelData
                                    readonly property string displayName: modelData.kind === "rest" ? qsTr("Display, Wi-Fi & rest")
                                                                        : modelData.kind === "kernel" ? qsTr("System (kernel)")
                                                                        : modelData.name
                                    width: appList.width
                                    height: 44

                                    Rectangle {
                                        id: avatar
                                        width: 30; height: 30
                                        anchors.verticalCenter: parent.verticalCenter
                                        radius: Math.min(6, theme.radius)
                                        color: "#24242b"
                                        border.color: "#2f2f37"
                                        Rectangle {
                                            anchors.fill: parent
                                            radius: parent.radius
                                            visible: row.modelData.kind === "app"
                                            color: Qt.hsla((row.displayName.split("").reduce((h, c) => (h * 31 + c.charCodeAt(0)) % 360, 7)) / 360, 0.35, 0.32, 1)
                                        }
                                        Text {
                                            anchors.centerIn: parent
                                            text: row.modelData.kind === "rest" ? "▭" : row.modelData.kind === "kernel" ? "⚙" : row.displayName.charAt(0).toUpperCase()
                                            color: "#f2f2f2"
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                        }
                                    }

                                    Column {
                                        anchors { left: avatar.right; leftMargin: 10; right: valueColumn.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                                        spacing: 5
                                        Text {
                                            width: parent.width
                                            text: row.displayName
                                            color: "#ececec"
                                            font.pixelSize: 13
                                            elide: Text.ElideRight
                                        }
                                        Rectangle {
                                            width: parent.width
                                            height: 4
                                            radius: Math.min(2, theme.radius)
                                            color: "#24242b"
                                            Rectangle {
                                                height: parent.height
                                                radius: parent.radius
                                                width: parent.width * Math.min(1, row.modelData.watts / Math.max(0.01, appList.topWatts))
                                                color: row.modelData.kind === "app" ? theme.accent : "#6f6f78"
                                                Behavior on width { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
                                            }
                                        }
                                    }

                                    Column {
                                        id: valueColumn
                                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                        width: 96
                                        Text {
                                            anchors.right: parent.right
                                            text: qsTr("%1 W").arg(win.num(row.modelData.watts, row.modelData.watts < 10 ? 2 : 1))
                                            color: "#f2f2f2"
                                            font.pixelSize: 13
                                            font.weight: Font.Medium
                                        }
                                        Text {
                                            anchors.right: parent.right
                                            visible: row.modelData.kind === "app"
                                            text: row.modelData.gpu >= 1
                                                  ? qsTr("CPU %1 · GPU %2 %").arg(win.num(row.modelData.cpu, 0)).arg(win.num(row.modelData.gpu, 0))
                                                  : qsTr("CPU %1 %").arg(win.num(row.modelData.cpu, 1))
                                            color: "#6f6f78"
                                            font.pixelSize: 10
                                        }
                                    }
                                }

                                Text {
                                    anchors.centerIn: parent
                                    visible: appList.count === 0
                                    text: usage.measuring ? qsTr("Measuring…") : qsTr("Nothing is drawing noticeable power")
                                    color: "#5d5d66"
                                    font.pixelSize: 13
                                }
                            }

                            Text {
                                id: footnote
                                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                                text: qsTr("Estimated: the chip's measured power split by each app's CPU and GPU time.")
                                color: "#4f4f58"
                                font.pixelSize: 10
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onClose: win.helpVisible = false
        }
    }
}
