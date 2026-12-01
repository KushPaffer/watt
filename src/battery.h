#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include "chargelimit.h"

// The laptop battery as the kernel reports it under /sys/class/power_supply,
// the charge limit set on it, and the charge and power history UPower keeps.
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
    Q_PROPERTY(ChargeLimit *limit READ limit CONSTANT)
    Q_PROPERTY(int limitPercent READ limitPercent NOTIFY changed)
    Q_PROPERTY(int minutesRemaining READ minutesRemaining NOTIFY changed)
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
    // How much the battery holds today compared with new, like AlDente's
    // battery health: energy_full over energy_full_design (or the charge_*
    // pair). -1 when the battery doesn't report its design capacity.
    double health() const { return m_energyDesign > 0 && m_energyFull > 0 ? 100.0 * m_energyFull / m_energyDesign : -1; }
    int cycles() const { return m_cycles; }
    double voltage() const { return m_voltage; }
    ChargeLimit *limit() { return &m_limit; }
    const ChargeLimit *limit() const { return &m_limit; }
    int limitPercent() const { return m_limit.limitPercent(); }
    int minutesRemaining() const;
    QVariantList powerSamples() const { return m_powerSamples; }
    QVariantList chargeHistory() const { return m_chargeHistory; }
    QVariantList rateHistory() const { return m_rateHistory; }
    int historySpan() const { return m_historySpan; }
    void setHistorySpan(int seconds);

    void refresh();
    Q_INVOKABLE void reloadHistory();
    static int estimateMinutes(const QString &status, double energyNow, double energyFull, double powerW, int limit);
    // /sys/class/power_supply, or WATT_POWER_SUPPLY to try the window against
    // a made-up battery (screenshots, other laptops' controls).
    static QString powerSupplyRoot();
    static QString findBattery(const QString &root = powerSupplyRoot());
    static QString findAdapter(const QString &root = powerSupplyRoot());

signals:
    void changed();
    void historyChanged();

private:
    QString read(const QString &name) const;
    double readNumber(const QString &name, double fallback = -1) const;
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
    ChargeLimit m_limit;
    QVariantList m_powerSamples;
    QVariantList m_chargeHistory, m_rateHistory;
    int m_historySpan = 86400;
};
