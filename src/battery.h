#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QVariantList>

// The laptop battery as the kernel reports it under /sys/class/power_supply,
// plus the charge mode (charge_types) that caps charging, and the charge and
// power history UPower keeps for it.
class Battery : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool present READ present NOTIFY changed)
    Q_PROPERTY(QString model READ model NOTIFY changed)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool acOnline READ acOnline NOTIFY changed)
    Q_PROPERTY(double powerW READ powerW NOTIFY changed)
    Q_PROPERTY(double energyNowWh READ energyNowWh NOTIFY changed)
    Q_PROPERTY(double energyFullWh READ energyFullWh NOTIFY changed)
    Q_PROPERTY(double energyDesignWh READ energyDesignWh NOTIFY changed)
    Q_PROPERTY(double health READ health NOTIFY changed)
    Q_PROPERTY(int cycles READ cycles NOTIFY changed)
    Q_PROPERTY(double voltage READ voltage NOTIFY changed)
    Q_PROPERTY(QString chargeMode READ chargeMode NOTIFY changed)
    Q_PROPERTY(QStringList chargeModes READ chargeModes NOTIFY changed)
    Q_PROPERTY(int limitPercent READ limitPercent NOTIFY changed)
    Q_PROPERTY(int minutesRemaining READ minutesRemaining NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList powerSamples READ powerSamples NOTIFY changed)
    Q_PROPERTY(QVariantList chargeHistory READ chargeHistory NOTIFY historyChanged)
    Q_PROPERTY(QVariantList rateHistory READ rateHistory NOTIFY historyChanged)
    Q_PROPERTY(int historySpan READ historySpan WRITE setHistorySpan NOTIFY historyChanged)

public:
    // Empty paths pick the first system battery and mains adapter. Tests pass
    // temp directories laid out like sysfs and turn the UPower history off.
    explicit Battery(const QString &batteryDir = {}, const QString &adapterDir = {}, bool useUpower = true,
                     QObject *parent = nullptr);

    bool present() const { return m_present; }
    QString model() const { return m_model; }
    int percent() const { return m_percent; }
    QString status() const { return m_status; }
    bool acOnline() const { return m_acOnline; }
    double powerW() const { return m_powerW; }
    double energyNowWh() const { return m_energyNow; }
    double energyFullWh() const { return m_energyFull; }
    double energyDesignWh() const { return m_energyDesign; }
    double health() const { return m_energyDesign > 0 ? 100.0 * m_energyFull / m_energyDesign : 0; }
    int cycles() const { return m_cycles; }
    double voltage() const { return m_voltage; }
    QString chargeMode() const { return m_chargeMode; }
    QStringList chargeModes() const { return m_chargeModes; }
    int limitPercent() const { return limitFor(m_chargeMode); }
    int minutesRemaining() const;
    bool busy() const { return m_writer.state() != QProcess::NotRunning; }
    QString error() const { return m_error; }
    QVariantList powerSamples() const { return m_powerSamples; }
    QVariantList chargeHistory() const { return m_chargeHistory; }
    QVariantList rateHistory() const { return m_rateHistory; }
    int historySpan() const { return m_historySpan; }
    void setHistorySpan(int seconds);

    void refresh();
    Q_INVOKABLE void setChargeMode(const QString &mode);
    Q_INVOKABLE void reloadHistory();
    // For the command line: waits for the polkit prompt instead of returning.
    bool setChargeModeBlocking(const QString &mode, QString *error);

    // "Fast Standard [Long_Life]" → ({Fast, Standard, Long_Life}, Long_Life)
    static QPair<QStringList, QString> parseChargeTypes(const QString &text);
    // Where a charge mode stops charging. Lenovo's Long_Life (conservation
    // mode) holds the battery at about 80 %.
    static int limitFor(const QString &mode) { return mode == "Long_Life" ? 80 : 100; }
    static int estimateMinutes(const QString &status, double energyNow, double energyFull, double powerW, int limit);
    static QString findBattery(const QString &root = "/sys/class/power_supply");
    static QString findAdapter(const QString &root = "/sys/class/power_supply");

signals:
    void changed();
    void historyChanged();

private:
    QString read(const QString &name) const;
    double readNumber(const QString &name, double fallback = -1) const;
    bool writeDirect(const QString &mode, QString *error);
    void loadHistory(const QString &type);

    QString m_dir, m_adapterDir;
    bool m_useUpower;
    bool m_present = false;
    QString m_model;
    int m_percent = 0;
    QString m_status;
    bool m_acOnline = false;
    double m_powerW = 0, m_energyNow = 0, m_energyFull = 0, m_energyDesign = 0, m_voltage = 0;
    int m_cycles = 0;
    QString m_chargeMode;
    QStringList m_chargeModes;
    QString m_error;
    QString m_pendingMode;
    QProcess m_writer;
    QVariantList m_powerSamples;
    QVariantList m_chargeHistory, m_rateHistory;
    int m_historySpan = 86400;
};
