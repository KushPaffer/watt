// Watt in the bar: a bolt colored by the power profile (green saves, the
// bar's own color is balanced, red is performance), with an accent dot while
// charging. A low battery takes over in the urgent color and pulses, the
// only thing that moves, so it can't be mistaken for a profile on any theme.
// A left click opens a small overview like Omarchy's own popups (battery,
// draw, charge limit, power profile), a right click opens (or focuses) Watt
// itself, a middle click refreshes.

import QtQuick
import Quickshell
import Quickshell.Io
import qs.Ui
import qs.Commons
import qs.Commons as Commons

Panel {
  id: root
  moduleName: "kushpaffer.watt"
  ipcTarget: "kushpaffer.watt"

  // The icon reads straight from sysfs, so the bar needs neither a daemon
  // nor a process heavier than sh in the background.
  property int percent: -1
  property string status: ""
  property string profile: ""
  // The popup's details come from `watt status --json`, only while it's open.
  property var info: null
  property bool missing: false

  // Whatever the laptop's control (threshold, charge mode, conservation
  // switch), Watt reports where charging stops.
  readonly property string method: info ? info.limitMethod || "" : ""
  readonly property int limit: info ? info.limitPercent : 100
  readonly property string mode: info ? info.chargeMode || "" : ""
  readonly property bool charging: status === "Charging"
  readonly property bool low: percent >= 0 && percent <= 15 && !charging
  readonly property var modes: (info && info.chargeModes ? info.chargeModes : [])
    .filter(function(m) { return m !== "Trickle" && m !== "Bypass" })
    .sort(function(a, b) {
      const order = ["Long_Life", "Custom", "Adaptive", "Standard", "Fast"]
      return order.indexOf(a) - order.indexOf(b)
    }).slice(0, 4)

  readonly property color fg: root.bar ? root.bar.foreground : Commons.Color.foreground
  readonly property color dim: Qt.darker(fg, 1.55)
  readonly property color urgent: Commons.Color.urgent
  readonly property color accent: Commons.Color.accent
  readonly property string fontFamily: root.bar ? root.bar.fontFamily : Style.font.family
  // Fixed colors, so a theme whose accent or urgent color is itself red or
  // green can't make two states look alike.
  readonly property color saverColor: "#4cd07d"
  readonly property color performanceColor: "#ff4d4d"
  readonly property color profileColor: profile === "power-saver" ? saverColor
                                      : profile === "performance" ? performanceColor : fg
  readonly property color ink: low ? urgent : profileColor

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  function num(v, d) { return Commons.I18n.formatNumber(v, d) }

  function statusText() {
    if (status === "Charging") return strings.t("charging")
    if (status === "Discharging") return strings.t("discharging")
    if (status === "Full") return strings.t("full")
    return limit < 100 ? strings.t("held") : strings.t("idle")
  }

  function duration(minutes) {
    const h = Math.floor(minutes / 60), m = Math.round(minutes % 60)
    return h > 0 ? strings.t("hours").arg(root.num(h, 0)).arg(root.num(m, 0))
                 : strings.t("minutes").arg(root.num(m, 0))
  }

  // "9,0 W · noch 3 h 55 min" or "bis voll 1 h 10 min".
  function metaText() {
    if (missing) return strings.t("missing")
    if (!info) return ""
    const parts = []
    if (info.powerW > 0.05) parts.push(root.num(info.powerW, 1) + " W")
    if (info.minutesRemaining > 0)
      parts.push((charging ? strings.t("untilFull") : strings.t("remaining")).arg(root.duration(info.minutesRemaining)))
    return parts.join(" · ")
  }

  function refresh() {
    if (!reader.running) reader.running = true
    if (root.opened && !details.running) details.running = true
  }

  // `watt limit` takes protect, full, a percentage, or a charge mode.
  function setLimit(arg) {
    if (runner.running) return
    runner.command = ["watt", "limit", String(arg)]
    runner.running = true
  }

  function setProfile(p) {
    if (runner.running || p === root.profile) return
    root.profile = p
    runner.command = ["watt", "profile", p]
    runner.running = true
  }

  function openApp() {
    root.close()
    // Detached, since the app outlives this click.
    Quickshell.execDetached(["omarchy-launch-or-focus", "^watt$", "uwsm-app -- watt open"])
  }

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  onOpenedChanged: if (opened) {
    refresh()
    Qt.callLater(function() { if (panel.loadedContent) panel.loadedContent.forceActiveFocus() })
  }

  Process {
    id: reader
    command: ["sh", "-c", "b=$(ls -d /sys/class/power_supply/BAT* | head -1); cat \"$b/capacity\" \"$b/status\" 2>/dev/null; busctl get-property org.freedesktop.UPower.PowerProfiles /org/freedesktop/UPower/PowerProfiles org.freedesktop.UPower.PowerProfiles ActiveProfile 2>/dev/null"]
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        const lines = String(text || "").split("\n")
        const p = parseInt(lines[0])
        root.percent = isNaN(p) ? -1 : Math.max(0, Math.min(100, p))
        root.status = (lines[1] || "").trim()
        const active = /"([^"]+)"/.exec(lines[2] || "")
        root.profile = active ? active[1] : ""
      }
    }
  }

  Process {
    id: details
    command: ["watt", "status", "--json"]
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        try {
          root.info = JSON.parse(String(text || "").trim().split("\n").pop())
          root.missing = false
        } catch (e) {
          root.info = null
        }
      }
    }
    onExited: function(code) { if (code === 127) root.missing = true }
  }

  Process {
    id: runner
    onExited: root.refresh()
  }

  // Every 5 s, and every 2 s while the overview is open.
  Timer {
    interval: root.opened ? 2000 : 5000
    running: true
    repeat: true
    triggeredOnStart: true
    onTriggered: root.refresh()
  }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    slotSize: Style.bar.statusSlot
    active: root.low
    // No tooltip: the overview on click shows more.
    tooltipText: ""

    iconComponent: Component {
      BoltGlyph {
        width: 16
        height: 16
        ink: root.ink
        dot: root.charging

        SequentialAnimation on opacity {
          running: root.low
          loops: Animation.Infinite
          alwaysRunToEnd: true
          NumberAnimation { to: 0.35; duration: 900; easing.type: Easing.InOutSine }
          NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
        }
      }
    }

    onPressed: function(b) {
      if (b === Qt.RightButton) root.openApp()
      else if (b === Qt.MiddleButton) root.refresh()
      else root.toggle()
    }
  }

  KeyboardPanel {
    id: panel
    anchorItem: button
    owner: root
    bar: root.bar
    open: root.opened
    focusTarget: panel.loadedContent
    contentWidth: panel.fittedContentWidth(Style.space(360))
    contentHeight: panel.fittedContentHeight(panel.loadedContentHeight)

    content: PanelKeyCatcher {
      implicitHeight: column.implicitHeight
      anchors.fill: parent
      onActivateRequested: root.openApp()
      onCloseRequested: root.close()
      onTabRequested: function(direction) { root.switchPanel(direction) }
      onTextKey: function(t) {
        if (t === "r" || t === "R") root.refresh()
        else if (t === "o" || t === "O") root.openApp()
      }

      Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        spacing: Style.space(12)

        PanelHero {
          id: hero
          width: parent.width
          title: root.percent >= 0 ? root.num(root.percent, 0) + " %" : "Watt"
          detail: root.statusText()
          meta: root.metaText()
          foreground: root.fg
          fontFamily: root.fontFamily
          iconComponent: Component {
            BoltGlyph {
              width: Style.font.display
              height: Style.font.display
              ink: root.ink
              dot: root.charging
            }
          }
          trailingControl: Component {
            PanelActionButton {
              visible: !root.missing
              iconText: "󰏌"
              tooltipText: strings.t("openApp")
              foreground: hero.foreground
              fontFamily: hero.fontFamily
              onClicked: root.openApp()
            }
          }
        }

        // The charge, with a tick where the limit holds it.
        Item {
          width: parent.width
          height: Style.space(6)
          Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: Qt.rgba(root.fg.r, root.fg.g, root.fg.b, 0.12)
          }
          Rectangle {
            width: parent.width * Math.max(0, root.percent) / 100
            height: parent.height
            radius: height / 2
            color: root.low ? root.urgent : root.charging ? root.accent : root.fg
            Behavior on width { NumberAnimation { duration: Style.duration(250); easing.type: Easing.OutCubic } }
          }
          Rectangle {
            visible: root.limit < 100
            x: parent.width * root.limit / 100 - width / 2
            y: -Style.space(3)
            width: Style.space(2)
            height: parent.height + Style.space(6)
            radius: width / 2
            color: root.fg
            opacity: 0.7
          }
        }

        Column {
          visible: !!root.info
          width: parent.width
          spacing: Style.space(6)
          InfoPair {
            label: strings.t("healthLabel")
            value: !root.info ? "" : (root.info.healthPercent !== null && root.info.healthPercent !== undefined
                                       ? root.num(root.info.healthPercent, 0) + " % · " : "")
                                     + strings.t("cycles").arg(root.num(root.info.cycles, 0))
          }
          InfoPair {
            label: strings.t("energyLabel")
            value: root.info ? root.num(root.info.energyNowWh, 1) + " / " + root.num(root.info.energyFullWh, 1) + " Wh" : ""
          }
        }

        PanelSeparator { foreground: root.fg }

        Column {
          width: parent.width
          spacing: Style.space(8)
          PanelSectionHeader {
            text: strings.t("limitHeader")
            foreground: root.fg
            fontFamily: root.fontFamily
          }
          // Any percentage: applied when the handle is let go.
          Item {
            visible: root.method === "threshold"
            width: parent.width
            implicitHeight: limitSlider.implicitHeight
            PanelSlider {
              id: limitSlider
              bar: root.bar
              anchors.left: parent.left
              anchors.right: limitValue.left
              anchors.rightMargin: Style.space(10)
              anchors.verticalCenter: parent.verticalCenter
              minimum: 50
              maximum: 100
              step: 5
              integer: true
              tickCount: 11
              value: root.limit
              onReleased: function(v) { root.setLimit(Math.round(v / 5) * 5) }
            }
            Text {
              id: limitValue
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              width: Style.space(44)
              horizontalAlignment: Text.AlignRight
              textFormat: Text.PlainText
              text: root.num(Math.round((limitSlider.dragging ? limitSlider.liveValue : root.limit) / 5) * 5, 0) + " %"
              color: root.fg
              font.family: root.fontFamily
              font.pixelSize: Style.font.bodySmall
            }
          }
          ButtonGroup {
            visible: root.modes.length > 0
            enabled: !root.missing
            focusable: false
            foreground: root.fg
            fontFamily: root.fontFamily
            fontSize: Style.font.bodySmall
            value: root.mode
            options: root.modes.map(function(m) {
              return { value: m, label: strings.t("mode." + m) !== "mode." + m ? strings.t("mode." + m) : m,
                       tooltip: strings.t("limitTip." + m) !== "limitTip." + m ? strings.t("limitTip." + m) : "" }
            })
            onChanged: function(v) { root.setLimit(v) }
          }
          ButtonGroup {
            visible: root.method === "switch"
            enabled: !root.missing
            focusable: false
            foreground: root.fg
            fontFamily: root.fontFamily
            fontSize: Style.font.bodySmall
            value: root.limit < 100 ? "protect" : "full"
            options: [
              { value: "protect", label: strings.t("mode.Long_Life"), tooltip: strings.t("limitTip.switch") },
              { value: "full", label: strings.t("mode.Standard") }
            ]
            onChanged: function(v) { root.setLimit(v) }
          }
          Caption {
            visible: !!root.info && root.method === ""
            text: strings.t("noLimit")
          }
        }

        Column {
          width: parent.width
          spacing: Style.space(8)
          PanelSectionHeader {
            text: strings.t("profileHeader")
            foreground: root.fg
            fontFamily: root.fontFamily
          }
          ButtonGroup {
            enabled: root.profile !== "" && !root.missing
            focusable: false
            foreground: root.fg
            fontFamily: root.fontFamily
            fontSize: Style.font.bodySmall
            value: root.profile
            options: [
              { value: "power-saver", label: strings.t("profileSaver") },
              { value: "balanced", label: strings.t("profileBalanced") },
              { value: "performance", label: strings.t("profilePerformance") }
            ]
            onChanged: function(v) { root.setProfile(v) }
          }
        }

        Caption { text: strings.t("popupHint") }
      }
    }
  }

  // The bolt, plus a dot in the corner it leaves free while charging.
  component BoltGlyph: Canvas {
    id: glyph
    property color ink: root.fg
    property bool dot: false
    onInkChanged: requestPaint()
    onDotChanged: requestPaint()
    onWidthChanged: requestPaint()
    onPaint: {
      const ctx = getContext("2d")
      ctx.reset()
      ctx.scale(width / 16, height / 16)
      ctx.fillStyle = glyph.ink
      ctx.beginPath()
      ctx.moveTo(11.2, 0); ctx.lineTo(1.2, 9.6); ctx.lineTo(7.0, 9.6)
      ctx.lineTo(4.8, 16); ctx.lineTo(14.8, 6.2); ctx.lineTo(9.0, 6.2)
      ctx.closePath()
      ctx.fill()
      if (glyph.dot) {
        ctx.fillStyle = root.accent
        ctx.beginPath()
        ctx.arc(13.4, 13.4, 2.4, 0, Math.PI * 2)
        ctx.fill()
      }
    }
  }

  component Caption: Text {
    width: parent ? parent.width : 0
    textFormat: Text.PlainText
    color: root.dim
    font.family: root.fontFamily
    font.pixelSize: Style.font.caption
    wrapMode: Text.WordWrap
  }

  component InfoPair: Item {
    property string label: ""
    property string value: ""
    width: parent ? parent.width : 0
    implicitHeight: Math.max(labelText.implicitHeight, valueText.implicitHeight)
    Text {
      id: labelText
      anchors.left: parent.left
      textFormat: Text.PlainText
      text: parent.label
      color: root.fg
      opacity: 0.6
      font.family: root.fontFamily
      font.pixelSize: Style.font.bodySmall
    }
    Text {
      id: valueText
      anchors.right: parent.right
      textFormat: Text.PlainText
      text: parent.value
      color: root.fg
      font.family: root.fontFamily
      font.pixelSize: Style.font.bodySmall
    }
  }
}
