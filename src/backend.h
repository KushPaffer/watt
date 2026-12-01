#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <memory>

class QDBusInterface;

#include "appusage.h"
#include "battery.h"
#include "sysmonitor.h"

// power-profiles-daemon's active profile (power-saver, balanced, performance).
class PowerProfiles : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString active READ active NOTIFY changed)
    Q_PROPERTY(QStringList available READ available NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit PowerProfiles(QObject *parent = nullptr);
    ~PowerProfiles() override;

    QString active() const { return m_active; }
    QStringList available() const { return m_available; }
    QString error() const { return m_error; }

    void refresh();
    Q_INVOKABLE void set(const QString &profile);
    Q_INVOKABLE void cycle();
    bool setBlocking(const QString &profile, QString *error);
    // The command that switches to a profile: Omarchy's own, saved for both
    // battery and charger, where Omarchy is installed; powerprofilesctl elsewhere.
    static QStringList setCommand(const QString &profile, bool onBattery, bool omarchy);

signals:
    void changed();

private:
    QString m_active, m_error;
    QStringList m_available;
    QProcess m_setter;
    std::unique_ptr<QDBusInterface> m_iface;
};

// Everything the window shows, refreshed together every two seconds.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(Battery *battery READ battery CONSTANT)
    Q_PROPERTY(SystemMonitor *system READ system CONSTANT)
    Q_PROPERTY(AppUsage *apps READ apps CONSTANT)
    Q_PROPERTY(PowerProfiles *profiles READ profiles CONSTANT)

public:
    explicit Backend(QObject *parent = nullptr);

    Battery *battery() { return &m_battery; }
    SystemMonitor *system() { return &m_system; }
    AppUsage *apps() { return &m_apps; }
    PowerProfiles *profiles() { return &m_profiles; }

    // Space in the window: switches between protecting the battery (~80 %) and a full charge.
    Q_INVOKABLE void toggleLimit();

private:
    void tick();

    Battery m_battery;
    SystemMonitor m_system;
    AppUsage m_apps;
    PowerProfiles m_profiles;
    QTimer m_timer, m_historyTimer;
};
