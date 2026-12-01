#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QVariantList>

// Estimates how much power each app draws. Linux has no per-process energy
// counter, so the chip's measured power is split by the CPU time and GPU
// time each app used since the last sample; whatever the battery delivers
// beyond the chip (display, Wi-Fi, SSD) is reported as its own line.
class AppUsage : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList apps READ apps NOTIFY changed)
    Q_PROPERTY(bool measuring READ measuring NOTIFY changed)

public:
    struct ProcStat {
        QString comm;
        qint64 ppid = 0;
        quint64 ticks = 0;
        bool kernel = false;
    };

    explicit AppUsage(const QString &procDir = "/proc", QObject *parent = nullptr);

    QVariantList apps() const { return m_apps; }
    bool measuring() const { return !m_sampled; }

    // chipW is the SoC power to split, restW the rest of the battery draw.
    void sample(double chipW, double restW);

    static bool parseStat(const QByteArray &content, ProcStat *stat);
    // Returns the DRM client id and the ns its gfx engine was busy, or false
    // when the fdinfo is not a DRM client.
    static bool parseFdinfo(const QByteArray &content, qint64 *clientId, quint64 *busyNs);
    // Splits watts by weight; zero weights get nothing.
    static QHash<QString, double> attribute(const QHash<QString, double> &weights, double watts);

signals:
    void changed();

private:
    struct Entry {
        double watts = 0, cpu = 0, gpu = 0, wattHours = 0;
    };

    QString m_proc;
    QElapsedTimer m_clock;
    bool m_sampled = false;
    QHash<qint64, quint64> m_lastTicks;   // pid → CPU ticks
    QHash<qint64, quint64> m_lastGpuNs;   // DRM client → gfx ns
    QHash<QString, Entry> m_entries;
    QVariantList m_apps;
    long m_ticksPerSecond;
};
