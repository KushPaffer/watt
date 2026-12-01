#include "sysmonitor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>
#include <QThread>

namespace {

// Two minutes of samples at one every two seconds.
constexpr int kMaxSamples = 60;

void push(QVariantList &list, double value) {
    list.append(value);
    while (list.size() > kMaxSamples)
        list.removeFirst();
}

} // namespace

SystemMonitor::SystemMonitor(const QString &procDir, const QString &sysDir, const QString &rootPath, QObject *parent)
    : QObject(parent), m_proc(procDir), m_sys(sysDir), m_root(rootPath) {
    findSensors();
    refresh();
}

QByteArray SystemMonitor::readFile(const QString &path) const {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}

double SystemMonitor::readNumber(const QString &path, double fallback) const {
    bool ok = false;
    const double value = readFile(path).toDouble(&ok);
    return ok ? value : fallback;
}

void SystemMonitor::findSensors() {
    const QString hwmonRoot = m_sys + "/class/hwmon";
    for (const auto &entry : QDir(hwmonRoot).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = hwmonRoot + "/" + entry;
        const QByteArray name = readFile(dir + "/name");
        if (m_cpuHwmon.isEmpty() && (name == "k10temp" || name == "coretemp" || name == "zenpower"))
            m_cpuHwmon = dir;
        if (m_diskHwmon.isEmpty() && name == "nvme")
            m_diskHwmon = dir;
        if (m_fanHwmon.isEmpty() && QFileInfo::exists(dir + "/fan1_input"))
            m_fanHwmon = dir;
    }

    // The first card that reports its load; on an APU that is the iGPU.
    const QString drm = m_sys + "/class/drm";
    for (const auto &entry : QDir(drm).entryList({"card*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString device = drm + "/" + entry + "/device";
        if (!QFileInfo::exists(device + "/gpu_busy_percent"))
            continue;
        m_gpuDevice = device;
        const auto hwmons = QDir(device + "/hwmon").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (!hwmons.isEmpty())
            m_gpuHwmon = device + "/hwmon/" + hwmons.first();
        break;
    }
}

double SystemMonitor::cpuLoad(const QByteArray &previous, const QByteArray &current) {
    auto parse = [](const QByteArray &line, quint64 *total, quint64 *idle) {
        const auto fields = line.simplified().split(' ');
        if (fields.size() < 8 || !fields[0].startsWith("cpu"))
            return false;
        *total = 0;
        for (int i = 1; i < fields.size() && i <= 8; ++i)
            *total += fields[i].toULongLong();
        *idle = fields[4].toULongLong() + fields[5].toULongLong();
        return true;
    };
    quint64 t0, i0, t1, i1;
    if (!parse(previous, &t0, &i0) || !parse(current, &t1, &i1) || t1 <= t0)
        return 0;
    const double busy = double((t1 - t0) - (i1 - i0)) / double(t1 - t0);
    return qBound(0.0, busy * 100.0, 100.0);
}

void SystemMonitor::refresh() {
    const QByteArray stat = readFile(m_proc + "/stat");
    const QByteArray cpuLine = stat.left(stat.indexOf('\n'));
    if (!m_lastStat.isEmpty())
        m_cpu = cpuLoad(m_lastStat, cpuLine);
    m_lastStat = cpuLine;
    m_cores = QThread::idealThreadCount();

    if (!m_cpuHwmon.isEmpty())
        m_cpuTemp = readNumber(m_cpuHwmon + "/temp1_input") / 1000.0;

    // The average current clock across cores, from cpufreq.
    double sum = 0;
    int count = 0;
    const QString cpus = m_sys + "/devices/system/cpu";
    for (const auto &entry : QDir(cpus).entryList({"cpu[0-9]*"}, QDir::Dirs)) {
        const double khz = readNumber(cpus + "/" + entry + "/cpufreq/scaling_cur_freq");
        if (khz > 0) {
            sum += khz;
            ++count;
        }
    }
    m_cpuGHz = count ? sum / count / 1e6 : 0;

    double total = 0, available = 0;
    for (const auto &line : readFile(m_proc + "/meminfo").split('\n')) {
        const auto fields = line.simplified().split(' ');
        if (fields.size() < 2)
            continue;
        if (fields[0] == "MemTotal:")
            total = fields[1].toDouble();
        else if (fields[0] == "MemAvailable:")
            available = fields[1].toDouble();
    }
    m_memTotal = total / 1024.0 / 1024.0;
    m_memUsed = (total - available) / 1024.0 / 1024.0;

    if (!m_gpuDevice.isEmpty())
        m_gpu = readNumber(m_gpuDevice + "/gpu_busy_percent");
    if (!m_gpuHwmon.isEmpty()) {
        m_gpuTemp = readNumber(m_gpuHwmon + "/temp1_input") / 1000.0;
        double micro = readNumber(m_gpuHwmon + "/power1_input");
        if (micro < 0)
            micro = readNumber(m_gpuHwmon + "/power1_average");
        m_chipW = micro >= 0 ? micro / 1e6 : -1;
    }
    if (!m_fanHwmon.isEmpty())
        m_fanRpm = int(readNumber(m_fanHwmon + "/fan1_input"));

    // Free space counts what an ordinary user can still write, like df.
    const QStorageInfo storage(m_root);
    if (storage.isValid() && storage.bytesTotal() > 0) {
        m_diskTotal = storage.bytesTotal() / 1e9;
        m_diskUsed = (storage.bytesTotal() - storage.bytesFree()) / 1e9;
    }
    if (!m_diskHwmon.isEmpty())
        m_diskTemp = readNumber(m_diskHwmon + "/temp1_input") / 1000.0;

    push(m_cpuHistory, m_cpu);
    push(m_gpuHistory, qMax(0.0, m_gpu));
    push(m_memHistory, m_memTotal > 0 ? 100.0 * m_memUsed / m_memTotal : 0);
    push(m_chipHistory, qMax(0.0, m_chipW));
    emit changed();
}
