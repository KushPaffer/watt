// Watt in the bar: a bolt colored by the power profile (green saves, the
// bar's own color is balanced, red is performance), with an accent dot while
// charging. A low battery takes over in the urgent color and pulses, the
// only thing that moves, so it can't be mistaken for a profile on any theme.
// Click opens (or focuses) the Watt app; right-click switches between the
// ~80 % limit and a full charge.

import QtQuick
import Quickshell
import Quickshell.Io
import qs.Ui
import qs.Commons
import qs.Commons as Commons

BarWidget {
  id: root
  moduleName: "kushpaffer.watt"

  // Read straight from sysfs, so the bar needs neither a daemon nor Watt itself.
  property int percent: -1
  property string status: ""
  property string mode: ""
  property string profile: ""
  readonly property int limit: mode === "Long_Life" ? 80 : 100
  readonly property bool charging: status === "Charging"
  readonly property bool low: percent >= 0 && percent <= 15 && !charging
  // Fixed colors, so a theme whose accent or urgent color is itself red or
  // green can't make two states look alike.
  readonly property color profileColor: profile === "power-saver" ? "#4cd07d"
                                      : profile === "performance" ? "#ff4d4d" : fg
  readonly property color fg: root.bar ? root.bar.foreground : Commons.Color.foreground

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  function statusText() {
    if (status === "Charging") return strings.t("charging")
    if (status === "Discharging") return strings.t("discharging")
    if (status === "Full") return strings.t("full")
    return limit < 100 ? strings.t("held") : strings.t("idle")
  }

  function profileText() {
    if (profile === "power-saver") return strings.t("profileSaver")
    if (profile === "performance") return strings.t("profilePerformance")
    if (profile === "balanced") return strings.t("profileBalanced")
    return ""
  }

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  Process {
    id: reader
    command: ["sh", "-c", "b=$(ls -d /sys/class/power_supply/BAT* | head -1); cat \"$b/capacity\" \"$b/status\" \"$b/charge_types\" 2>/dev/null; busctl get-property org.freedesktop.UPower.PowerProfiles /org/freedesktop/UPower/PowerProfiles org.freedesktop.UPower.PowerProfiles ActiveProfile 2>/dev/null"]
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        const lines = String(text || "").split("\n")
        const p = parseInt(lines[0])
        root.percent = isNaN(p) ? -1 : Math.max(0, Math.min(100, p))
        root.status = (lines[1] || "").trim()
        const m = /\[([^\]]+)\]/.exec(lines[2] || "")
        root.mode = m ? m[1] : ""
        const active = /"([^"]+)"/.exec(lines[3] || "")
        root.profile = active ? active[1] : ""
      }
    }
  }

  Process {
    id: runner
    onExited: if (!reader.running) reader.running = true
  }

  Timer {
    interval: 5000
    running: true
    repeat: true
    triggeredOnStart: true
    onTriggered: if (!reader.running) reader.running = true
  }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    slotSize: Style.bar.statusSlot
    active: root.low
    tooltipText: root.percent < 0 ? "Watt"
      : strings.t("tooltip").arg(Commons.I18n.formatNumber(root.percent, 0)).arg(root.statusText())
          .arg(root.limit < 100 ? strings.t("limitProtect").arg(Commons.I18n.formatNumber(80, 0))
                                : strings.t("limitFull").arg(Commons.I18n.formatNumber(100, 0)))
          .arg(root.profileText())

    iconComponent: Component {
      Canvas {
        id: icon
        width: 16
        height: 16
        readonly property color ink: root.low ? Commons.Color.urgent : root.profileColor
        readonly property color dot: Commons.Color.accent
        readonly property bool charging: root.charging
        onInkChanged: requestPaint()
        onDotChanged: requestPaint()
        onChargingChanged: requestPaint()

        SequentialAnimation on opacity {
          running: root.low
          loops: Animation.Infinite
          alwaysRunToEnd: true
          NumberAnimation { to: 0.35; duration: 900; easing.type: Easing.InOutSine }
          NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
        }

        onPaint: {
          const ctx = getContext("2d")
          ctx.reset()
          ctx.fillStyle = icon.ink
          ctx.beginPath()
          ctx.moveTo(11.2, 0); ctx.lineTo(1.2, 9.6); ctx.lineTo(7.0, 9.6)
          ctx.lineTo(4.8, 16); ctx.lineTo(14.8, 6.2); ctx.lineTo(9.0, 6.2)
          ctx.closePath()
          ctx.fill()
          // Charging: a dot in the corner the bolt leaves free.
          if (icon.charging) {
            ctx.fillStyle = icon.dot
            ctx.beginPath()
            ctx.arc(13.4, 13.4, 2.4, 0, Math.PI * 2)
            ctx.fill()
          }
        }
      }
    }

    onPressed: function(b) {
      if (b === Qt.RightButton) {
        if (runner.running || root.mode === "") return
        runner.command = ["watt", "limit", root.mode === "Long_Life" ? "full" : "protect"]
        runner.running = true
      } else {
        // Detached, since the app outlives this click.
        Quickshell.execDetached(["omarchy-launch-or-focus", "^watt$", "uwsm-app -- watt open"])
      }
    }
  }
}
