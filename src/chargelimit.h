#pragma once

#include <QObject>
#include <QPair>
#include <QProcess>
#include <QStringList>

// How far the battery charges, through whichever control the laptop offers.
// Linux has three kinds, and a laptop has one of them (Dell has two):
//
//   threshold  charge_control_end_threshold (and often a start threshold)
//              on the battery: ThinkPad, ASUS, Framework, Dell, Huawei, LG,
//              MSI, Samsung Galaxy Book, System76, Toshiba. Any percentage,
//              though some firmware only takes a few values.
//   modes      charge_types on the battery: newer Lenovo IdeaPad/Yoga/Legion
//              (Long_Life holds ~80 %), Dell (Adaptive, Custom, …).
//   switch     an on/off conservation mode on a platform device: older
//              Lenovo IdeaPads (ideapad_acpi conservation_mode) and Samsung
//              laptops (battery_life_extender).
//
// The files belong to root. Watt's udev rule hands them to the wheel group so
// no password is needed; without it, writes go through pkexec. The kernel
// forgets the setting on many laptops at a reboot, so every change is also
// saved to a state file that the same udev rule applies again at boot.
class ChargeLimit : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString method READ method NOTIFY changed)
    Q_PROPERTY(QStringList modes READ modes NOTIFY changed)
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(int end READ end NOTIFY changed)
    Q_PROPERTY(int start READ start NOTIFY changed)
    Q_PROPERTY(bool hasStart READ hasStart NOTIFY changed)
    Q_PROPERTY(bool thresholdActive READ thresholdActive NOTIFY changed)
    Q_PROPERTY(bool switchOn READ switchOn NOTIFY changed)
    Q_PROPERTY(int limitPercent READ limitPercent NOTIFY changed)
    Q_PROPERTY(bool protecting READ protecting NOTIFY changed)
    Q_PROPERTY(bool persistent READ persistent NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    // The slider's range in the window; the command line takes the same.
    static constexpr int kMinEnd = 50;
    static constexpr int kProtectPercent = 80;

    // Empty arguments find the system battery, the known switch files, and
    // Watt's state file. Tests pass temp directories laid out like sysfs.
    explicit ChargeLimit(const QString &batteryDir = {}, const QStringList &switchFiles = {},
                         const QString &stateFile = {}, QObject *parent = nullptr);

    QString method() const { return m_method; }
    QStringList modes() const { return m_modes; }
    QString mode() const { return m_mode; }
    int end() const { return m_end; }
    int start() const { return m_start; }
    bool hasStart() const { return m_hasStart; }
    // On Dell the thresholds only count while charge_types is Custom.
    bool thresholdActive() const { return m_method == "threshold" && (m_modes.isEmpty() || m_mode == "Custom"); }
    bool switchOn() const { return m_switchOn; }
    int limitPercent() const;
    bool protecting() const { return limitPercent() < 100; }
    bool persistent() const;
    bool busy() const { return m_writer.state() != QProcess::NotRunning; }
    QString error() const { return m_error; }

    void refresh();

    // Charge up to `percent` (thresholds only).
    Q_INVOKABLE void setEnd(int percent);
    Q_INVOKABLE void setMode(const QString &mode);
    Q_INVOKABLE void setSwitch(bool on);
    // The same choice on every laptop: about 80 % or a full charge.
    Q_INVOKABLE void protect(bool on);
    Q_INVOKABLE void toggle() { protect(!protecting()); }

    // For the command line: waits for the polkit prompt, and says what failed.
    bool setEndBlocking(int percent, QString *error);
    bool setModeBlocking(const QString &mode, QString *error);
    bool setSwitchBlocking(bool on, QString *error);
    bool protectBlocking(bool on, QString *error);

    // "Fast Standard [Long_Life]" → ({Fast, Standard, Long_Life}, Long_Life)
    static QPair<QStringList, QString> parseChargeTypes(const QString &text);
    // Where a charge mode stops charging: Lenovo's Long_Life holds ~80 %.
    static int limitForMode(const QString &mode) { return mode == "Long_Life" ? kProtectPercent : 100; }
    // The start threshold that goes with an end: charging resumes five
    // points below the limit, so the battery isn't topped up for every
    // percent it loses on the charger. 0 (the kernel default) for a full charge.
    static int startFor(int end) { return end >= 100 ? 0 : qMax(0, end - 5); }
    // "end=80\nstart=75\n" ↔ the keys the restore script understands.
    static QString formatState(const QList<QPair<QString, QString>> &values);
    static QList<QPair<QString, QString>> parseState(const QString &text);

    static QStringList defaultSwitchFiles();
    static QString defaultStateFile() { return "/var/lib/watt/charge-limit"; }

signals:
    void changed();

private:
    using Writes = QList<QPair<QString, QString>>;   // sysfs path → value, in order

    QString read(const QString &path) const;
    QStringList batteriesWith(const QString &attribute) const;
    Writes endWrites(int percent) const;
    Writes modeWrites(const QString &mode) const;
    Writes switchWrites(bool on) const;
    // Empty when the laptop has no way to hold the battery lower.
    Writes protectWrites(bool on) const;
    // Tries each write directly; false with an empty error means "not allowed,
    // ask polkit", false with an error means the value was refused.
    bool writeDirect(const Writes &writes, QString *error) const;
    bool apply(const Writes &writes, bool blocking, QString *error);
    bool verify(const Writes &writes, QString *error);
    void saveState();

    QString m_dir, m_switchFile, m_stateFile;
    QString m_method, m_mode;
    QStringList m_modes;
    int m_end = 100, m_start = 0;
    bool m_hasStart = false, m_switchOn = false;
    QString m_error;
    QProcess m_writer;
    Writes m_pending;
};
