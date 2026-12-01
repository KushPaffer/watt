#include "backend.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDBusArgument>
#include <QVariantMap>
#include <QStandardPaths>

namespace {

// power-profiles-daemon answers on its new name and its old one.
QDBusInterface *profilesInterface() {
    static const QList<QStringList> names{
        {"org.freedesktop.UPower.PowerProfiles", "/org/freedesktop/UPower/PowerProfiles"},
        {"net.hadess.PowerProfiles", "/net/hadess/PowerProfiles"}};
    for (const auto &name : names) {
        auto *iface = new QDBusInterface(name[0], name[1], name[0], QDBusConnection::systemBus());
        if (iface->isValid())
            return iface;
        delete iface;
    }
    return nullptr;
}

// UPower's view of the power source, the same signal Omarchy saves under.
bool onBattery() {
    QDBusInterface upower("org.freedesktop.UPower", "/org/freedesktop/UPower", "org.freedesktop.UPower",
                          QDBusConnection::systemBus());
    return upower.isValid() && upower.property("OnBattery").toBool();
}

} // namespace

QStringList PowerProfiles::setCommand(const QString &profile, bool onBattery, bool omarchy) {
    if (!omarchy)
        return {"powerprofilesctl", "set", profile};
    // Omarchy remembers one profile for battery and one for the charger and
    // puts it back at boot and whenever the charger is plugged or pulled.
    // Saving the choice under both makes the last one picked the one that
    // stays; the current source goes last, so its switch is the one in effect.
    const QString current = onBattery ? "battery" : "ac";
    const QString other = onBattery ? "ac" : "battery";
    return {"sh", "-c", "omarchy-powerprofiles-set \"$1\" \"$3\" >/dev/null && omarchy-powerprofiles-set \"$2\" \"$3\"",
            "sh", other, current, profile};
}

static QStringList commandFor(const QString &profile) {
    return PowerProfiles::setCommand(profile, onBattery(),
                                     !QStandardPaths::findExecutable("omarchy-powerprofiles-set").isEmpty());
}

PowerProfiles::PowerProfiles(QObject *parent) : QObject(parent) {
    connect(&m_setter, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code != 0)
            m_error = tr("Could not switch the power profile: %1")
                          .arg(QString::fromUtf8(m_setter.readAllStandardError()).trimmed());
        refresh();
    });
    connect(&m_setter, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_error = tr("powerprofilesctl is missing, so the power profile can't be switched.");
            emit changed();
        }
    });
    refresh();
}

PowerProfiles::~PowerProfiles() = default;

void PowerProfiles::refresh() {
    // The interface is kept between refreshes, since creating one
    // introspects the daemon; it is made again if the daemon restarts.
    if (!m_iface || !m_iface->isValid())
        m_iface.reset(profilesInterface());
    QDBusInterface *iface = m_iface.get();
    if (!iface) {
        m_active.clear();
        m_available.clear();
        m_error = tr("power-profiles-daemon isn't running.");
        emit changed();
        return;
    }
    m_active = iface->property("ActiveProfile").toString();
    // Profiles is aa{sv}, which QDBusInterface::property can't hand over, so
    // it is read with a plain Properties.Get and demarshalled here.
    QStringList available;
    auto message = QDBusMessage::createMethodCall(iface->service(), iface->path(),
                                                  "org.freedesktop.DBus.Properties", "Get");
    message << iface->interface() << QStringLiteral("Profiles");
    const QDBusMessage reply = QDBusConnection::systemBus().call(message, QDBus::Block, 2000);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        const QDBusArgument argument = reply.arguments().first().value<QDBusVariant>().variant().value<QDBusArgument>();
        argument.beginArray();
        while (!argument.atEnd()) {
            QVariantMap map;
            argument >> map;
            available << map.value("Profile").toString();
        }
        argument.endArray();
    }
    // Keep the order from quiet to fast, whatever order the daemon uses.
    QStringList ordered;
    for (const char *name : {"power-saver", "balanced", "performance"})
        if (available.contains(name))
            ordered << name;
    m_available = ordered.isEmpty() ? available : ordered;
    if (m_setter.state() == QProcess::NotRunning && m_error == tr("power-profiles-daemon isn't running."))
        m_error.clear();
    emit changed();
}

void PowerProfiles::set(const QString &profile) {
    // Picking the active profile again still saves it for both sources.
    if (m_setter.state() != QProcess::NotRunning)
        return;
    m_error.clear();
    const QStringList command = commandFor(profile);
    m_setter.start(command.first(), command.mid(1));
}

void PowerProfiles::cycle() {
    if (m_available.isEmpty())
        return;
    set(m_available.at((m_available.indexOf(m_active) + 1) % m_available.size()));
}

bool PowerProfiles::setBlocking(const QString &profile, QString *error) {
    QProcess process;
    const QStringList command = commandFor(profile);
    process.start(command.first(), command.mid(1));
    if (!process.waitForFinished(30000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error)
            *error = QString::fromUtf8(process.readAllStandardError()).trimmed();
        if (error && error->isEmpty())
            *error = "switching the power profile failed";
        return false;
    }
    refresh();
    return true;
}

Backend::Backend(QObject *parent) : QObject(parent) {
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &Backend::tick);
    m_timer.start();
    // UPower adds a history point every few minutes at most.
    m_historyTimer.setInterval(60000);
    connect(&m_historyTimer, &QTimer::timeout, &m_battery, &Battery::reloadHistory);
    m_historyTimer.start();
    m_battery.reloadHistory();
    tick();
}

void Backend::tick() {
    m_battery.refresh();
    m_system.refresh();
    m_profiles.refresh();
    // On battery, what the battery delivers beyond the chip goes to the
    // display, Wi-Fi, and the rest of the laptop.
    const bool discharging = m_battery.status() == "Discharging";
    if (m_system.chipW() >= 0) {
        const double chip = m_system.chipW();
        m_apps.sample(chip, discharging ? qMax(0.0, m_battery.powerW() - chip) : 0);
    } else {
        // No readable chip power (Intel keeps RAPL root-only, most discrete
        // GPUs report none): on battery the whole draw is split by CPU time,
        // on the charger there is nothing to measure against.
        m_apps.sample(discharging ? m_battery.powerW() : 0, 0);
    }
}

void Backend::toggleLimit() {
    m_battery.limit()->toggle();
}
