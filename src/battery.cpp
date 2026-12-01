#include "battery.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QVariantMap>
#include <algorithm>

namespace {

// One entry of UPower's Device.GetHistory reply, a(udu): when, the value,
// and the state then (1 charging, 2 discharging, 0 unknown).
struct HistoryItem {
    uint time = 0;
    double value = 0;
    uint state = 0;
};

const QDBusArgument &operator>>(const QDBusArgument &argument, HistoryItem &item) {
    argument.beginStructure();
    argument >> item.time >> item.value >> item.state;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const HistoryItem &item) {
    argument.beginStructure();
    argument << item.time << item.value << item.state;
    argument.endStructure();
    return argument;
}

// Keeps five minutes of live samples at one every two seconds.
constexpr int kMaxSamples = 150;

} // namespace

Q_DECLARE_METATYPE(HistoryItem)

Battery::Battery(const QString &batteryDir, const QString &adapterDir, bool useUpower, QObject *parent)
    : QObject(parent),
      m_dir(batteryDir.isEmpty() ? findBattery() : batteryDir),
      m_adapterDir(adapterDir.isEmpty() && batteryDir.isEmpty() ? findAdapter() : adapterDir),
      m_useUpower(useUpower),
      m_limit(batteryDir) {
    qDBusRegisterMetaType<HistoryItem>();
    qDBusRegisterMetaType<QList<HistoryItem>>();

    // The window's estimates and ring follow the limit as soon as it changes.
    connect(&m_limit, &ChargeLimit::changed, this, &Battery::changed);
    refresh();
}

QString Battery::powerSupplyRoot() {
    return qEnvironmentVariable("WATT_POWER_SUPPLY", "/sys/class/power_supply");
}

QString Battery::findBattery(const QString &root) {
    for (const auto &name : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = root + "/" + name;
        QFile type(dir + "/type"), scope(dir + "/scope");
        if (!type.open(QIODevice::ReadOnly) || type.readAll().trimmed() != "Battery")
            continue;
        // Mice, controllers, and headsets report as batteries with scope Device.
        if (scope.open(QIODevice::ReadOnly) && scope.readAll().trimmed() == "Device")
            continue;
        return dir;
    }
    return {};
}

QString Battery::findAdapter(const QString &root) {
    for (const auto &name : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile type(root + "/" + name + "/type");
        if (type.open(QIODevice::ReadOnly) && type.readAll().trimmed() == "Mains")
            return root + "/" + name;
    }
    return {};
}

QString Battery::read(const QString &name) const {
    QFile file(m_dir + "/" + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

double Battery::readNumber(const QString &name, double fallback) const {
    bool ok = false;
    const double value = read(name).toDouble(&ok);
    return ok ? value : fallback;
}

int Battery::estimateMinutes(const QString &status, double energyNow, double energyFull, double powerW, int limit) {
    if (powerW < 0.5)
        return -1;
    if (status == "Discharging")
        return int(60.0 * energyNow / powerW);
    if (status == "Charging") {
        const double target = energyFull * limit / 100.0 - energyNow;
        return target > 0 ? int(60.0 * target / powerW) : -1;
    }
    return -1;
}

int Battery::minutesRemaining() const {
    return estimateMinutes(m_status, m_energyNow, m_energyFull, m_powerW, limitPercent());
}

void Battery::refresh() {
    m_present = !m_dir.isEmpty() && read("present") != "0" && QFileInfo::exists(m_dir + "/capacity");
    if (m_present) {
        m_model = QString("%1 %2").arg(read("manufacturer"), read("model_name")).trimmed();
        m_percent = int(readNumber("capacity", 0));
        m_status = read("status");
        m_voltage = readNumber("voltage_now", 0) / 1e6;
        m_cycles = int(readNumber("cycle_count", 0));

        // Batteries report either energy (µWh) or charge (µAh); charge is
        // turned into energy with the design voltage.
        if (QFileInfo::exists(m_dir + "/energy_now")) {
            m_energyNow = readNumber("energy_now", 0) / 1e6;
            m_energyFull = readNumber("energy_full", 0) / 1e6;
            m_energyDesign = readNumber("energy_full_design", 0) / 1e6;
        } else {
            const double volts = readNumber("voltage_min_design", readNumber("voltage_now", 0)) / 1e6;
            m_energyNow = readNumber("charge_now", 0) / 1e6 * volts;
            m_energyFull = readNumber("charge_full", 0) / 1e6 * volts;
            m_energyDesign = readNumber("charge_full_design", 0) / 1e6 * volts;
        }
        const double power = readNumber("power_now", -1);
        m_powerW = power >= 0 ? power / 1e6 : qAbs(readNumber("current_now", 0) * readNumber("voltage_now", 0)) / 1e12;
        if (m_status != "Charging" && m_status != "Discharging")
            m_powerW = 0;
    }

    if (!m_adapterDir.isEmpty()) {
        QFile online(m_adapterDir + "/online");
        m_acOnline = online.open(QIODevice::ReadOnly) && online.readAll().trimmed() == "1";
    } else {
        m_acOnline = m_status != "Discharging";
    }

    m_limit.refresh();
    const double signedPower = m_status == "Discharging" ? -m_powerW : m_powerW;
    m_powerSamples.append(signedPower);
    while (m_powerSamples.size() > kMaxSamples)
        m_powerSamples.removeFirst();
    emit changed();
}

void Battery::setHistorySpan(int seconds) {
    if (seconds == m_historySpan || seconds <= 0)
        return;
    m_historySpan = seconds;
    emit historyChanged();
    reloadHistory();
}

void Battery::reloadHistory() {
    if (!m_useUpower || m_dir.isEmpty())
        return;
    loadHistory("charge");
    loadHistory("rate");
}

void Battery::loadHistory(const QString &type) {
    const QString path = "/org/freedesktop/UPower/devices/battery_" + QFileInfo(m_dir).fileName();
    auto message = QDBusMessage::createMethodCall("org.freedesktop.UPower", path, "org.freedesktop.UPower.Device",
                                                  "GetHistory");
    message << type << uint(m_historySpan) << uint(240);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message), this);
    const int span = m_historySpan;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, type, span] {
        watcher->deleteLater();
        QDBusPendingReply<QList<HistoryItem>> reply = *watcher;
        if (reply.isError() || span != m_historySpan)
            return;
        auto items = reply.value();
        std::sort(items.begin(), items.end(), [](const HistoryItem &a, const HistoryItem &b) { return a.time < b.time; });
        QVariantList points;
        for (const auto &item : items) {
            // UPower writes an unknown-state zero when it starts; it is not a reading.
            if (item.state == 0)
                continue;
            points << QVariantMap{{"t", double(item.time) * 1000.0}, {"v", item.value}, {"s", item.state}};
        }
        (type == "charge" ? m_chargeHistory : m_rateHistory) = points;
        emit historyChanged();
    });
}
