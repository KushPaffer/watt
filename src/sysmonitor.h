#pragma once

#include <QHash>
#include <QObject>
#include <QVariantList>

// CPU, GPU, memory, chip power, and fan, read from /proc and /sys the way
// the sysmon bar widget does, with a short history for the sparklines.
class SystemMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(double cpu READ cpu NOTIFY changed)
    Q_PROPERTY(double cpuTemp READ cpuTemp NOTIFY changed)
    Q_PROPERTY(double cpuGHz READ cpuGHz NOTIFY changed)
    Q_PROPERTY(int cores READ cores NOTIFY changed)
    Q_PROPERTY(double gpu READ gpu NOTIFY changed)
    Q_PROPERTY(double gpuTemp READ gpuTemp NOTIFY changed)
    Q_PROPERTY(double memUsedGB READ memUsedGB NOTIFY changed)
    Q_PROPERTY(double memTotalGB READ memTotalGB NOTIFY changed)
    Q_PROPERTY(double chipW READ chipW NOTIFY changed)
    Q_PROPERTY(int fanRpm READ fanRpm NOTIFY changed)
    Q_PROPERTY(double diskUsedGB READ diskUsedGB NOTIFY changed)
    Q_PROPERTY(double diskTotalGB READ diskTotalGB NOTIFY changed)
    Q_PROPERTY(double diskTemp READ diskTemp NOTIFY changed)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY changed)
    Q_PROPERTY(QVariantList gpuHistory READ gpuHistory NOTIFY changed)
    Q_PROPERTY(QVariantList memHistory READ memHistory NOTIFY changed)
    Q_PROPERTY(QVariantList chipHistory READ chipHistory NOTIFY changed)

public:
    // Tests pass temp directories laid out like /proc and /sys.
    explicit SystemMonitor(const QString &procDir = "/proc", const QString &sysDir = "/sys", const QString &rootPath = "/",
                           QObject *parent = nullptr);

    double cpu() const { return m_cpu; }
    double cpuTemp() const { return m_cpuTemp; }
    double cpuGHz() const { return m_cpuGHz; }
    int cores() const { return m_cores; }
    double gpu() const { return m_gpu; }
    double gpuTemp() const { return m_gpuTemp; }
    double memUsedGB() const { return m_memUsed; }
    double memTotalGB() const { return m_memTotal; }
    // The SoC package power (amdgpu's PPT sensor on AMD APUs), or -1.
    double chipW() const { return m_chipW; }
    int fanRpm() const { return m_fanRpm; }
    // The filesystem holding / and the temperature of the NVMe drive, or -1.
    double diskUsedGB() const { return m_diskUsed; }
    double diskTotalGB() const { return m_diskTotal; }
    double diskTemp() const { return m_diskTemp; }
    QVariantList cpuHistory() const { return m_cpuHistory; }
    QVariantList gpuHistory() const { return m_gpuHistory; }
    QVariantList memHistory() const { return m_memHistory; }
    QVariantList chipHistory() const { return m_chipHistory; }

    void refresh();

    // The busy share in percent between two "cpu" lines of /proc/stat.
    static double cpuLoad(const QByteArray &previous, const QByteArray &current);

signals:
    void changed();

private:
    void findSensors();
    QByteArray readFile(const QString &path) const;
    double readNumber(const QString &path, double fallback = -1) const;

    QString m_proc, m_sys;
    QString m_root;
    QString m_cpuHwmon, m_gpuDevice, m_gpuHwmon, m_fanHwmon, m_diskHwmon;
    QByteArray m_lastStat;
    double m_cpu = 0, m_cpuTemp = -1, m_cpuGHz = 0, m_gpu = -1, m_gpuTemp = -1;
    double m_memUsed = 0, m_memTotal = 0, m_chipW = -1;
    double m_diskUsed = 0, m_diskTotal = 0, m_diskTemp = -1;
    int m_cores = 0, m_fanRpm = -1;
    QVariantList m_cpuHistory, m_gpuHistory, m_memHistory, m_chipHistory;
};
