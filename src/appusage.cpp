#include "appusage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>
#include <QVariantMap>
#include <algorithm>
#include <unistd.h>

namespace {

QByteArray readAll(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Smooths the per-app watts so the list doesn't jump on every sample.
constexpr double kSmoothing = 0.35;
constexpr int kMaxApps = 8;

} // namespace

AppUsage::AppUsage(const QString &procDir, QObject *parent)
    : QObject(parent), m_proc(procDir), m_ticksPerSecond(sysconf(_SC_CLK_TCK)) {
    if (m_ticksPerSecond <= 0)
        m_ticksPerSecond = 100;
}

bool AppUsage::parseStat(const QByteArray &content, ProcStat *stat) {
    // The name sits in parentheses and may itself hold spaces or ")".
    const int open = content.indexOf('('), close = content.lastIndexOf(')');
    if (open < 0 || close < open)
        return false;
    stat->comm = QString::fromUtf8(content.mid(open + 1, close - open - 1));
    const auto fields = content.mid(close + 2).split(' ');
    // After the name: state(0) ppid(1) … flags(6) … utime(11) stime(12).
    if (fields.size() < 13)
        return false;
    stat->ppid = fields[1].toLongLong();
    stat->kernel = fields[6].toULongLong() & 0x00200000; // PF_KTHREAD
    stat->ticks = fields[11].toULongLong() + fields[12].toULongLong();
    return true;
}

bool AppUsage::parseFdinfo(const QByteArray &content, qint64 *clientId, quint64 *busyNs) {
    bool client = false;
    *busyNs = 0;
    for (const auto &line : content.split('\n')) {
        if (line.startsWith("drm-client-id:")) {
            *clientId = line.mid(14).trimmed().toLongLong();
            client = true;
        } else if (line.startsWith("drm-engine-gfx:") || line.startsWith("drm-engine-render:")) {
            *busyNs += line.mid(line.indexOf(':') + 1).trimmed().split(' ').first().toULongLong();
        }
    }
    return client;
}

QHash<QString, double> AppUsage::attribute(const QHash<QString, double> &weights, double watts) {
    double total = 0;
    for (double w : weights)
        total += qMax(0.0, w);
    QHash<QString, double> result;
    if (total <= 0 || watts <= 0)
        return result;
    for (auto it = weights.begin(); it != weights.end(); ++it)
        if (it.value() > 0)
            result.insert(it.key(), watts * it.value() / total);
    return result;
}

void AppUsage::sample(double chipW, double restW) {
    const double seconds = m_clock.isValid() ? m_clock.restart() / 1000.0 : 0;
    if (!m_clock.isValid())
        m_clock.start();
    const int cores = qMax(1, QThread::idealThreadCount());

    struct Process {
        ProcStat stat;
        QString exe;
    };
    QHash<qint64, Process> processes;
    QHash<qint64, quint64> ticks;
    QHash<qint64, quint64> gpuNs;
    QHash<qint64, qint64> gpuOwner; // DRM client → pid

    for (const auto &entry : QDir(m_proc).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool isPid = false;
        const qint64 pid = entry.toLongLong(&isPid);
        if (!isPid)
            continue;
        const QString dir = m_proc + "/" + entry;
        Process process;
        if (!parseStat(readAll(dir + "/stat"), &process.stat))
            continue;
        process.exe = QFileInfo(dir + "/exe").symLinkTarget();
        processes.insert(pid, process);
        ticks.insert(pid, process.stat.ticks);

        // GPU time per DRM client, from the fdinfo of every open render
        // node; only the user's own processes are readable, which covers
        // their apps and games. One client can be open on several fds.
        const QString fdDir = dir + "/fd";
        for (const auto &fd : QDir(fdDir).entryList(QDir::Files | QDir::System | QDir::NoDotAndDotDot)) {
            if (!QFileInfo(fdDir + "/" + fd).symLinkTarget().startsWith("/dev/dri/"))
                continue;
            qint64 client = 0;
            quint64 ns = 0;
            if (parseFdinfo(readAll(dir + "/fdinfo/" + fd), &client, &ns) && !gpuNs.contains(client)) {
                gpuNs.insert(client, ns);
                gpuOwner.insert(client, pid);
            }
        }
    }

    // An app is the topmost ancestor running the same binary, so browser
    // tabs and Electron helpers count toward their app while a game started
    // from Steam, or a tool started from a terminal, stays its own line.
    auto appName = [&](qint64 pid) {
        const Process *process = &processes[pid];
        if (process->stat.kernel)
            return QStringLiteral("\x01kernel");
        for (int depth = 0; depth < 32 && !process->exe.isEmpty(); ++depth) {
            auto parent = processes.constFind(process->stat.ppid);
            if (parent == processes.constEnd() || parent->exe != process->exe)
                break;
            process = &parent.value();
        }
        QString name = process->stat.comm;
        if (name.endsWith(".exe", Qt::CaseInsensitive))
            name.chop(4);
        return name;
    };

    QHash<QString, double> cpuShare, gpuShare, weights;
    if (seconds > 0.2) {
        for (auto it = ticks.begin(); it != ticks.end(); ++it) {
            // A process born since the last sample counts all its time.
            const quint64 before = m_lastTicks.value(it.key(), 0);
            if (it.value() <= before)
                continue;
            const double share = double(it.value() - before) / m_ticksPerSecond / seconds / cores;
            cpuShare[appName(it.key())] += share;
        }
        for (auto it = gpuNs.begin(); it != gpuNs.end(); ++it) {
            const auto before = m_lastGpuNs.constFind(it.key());
            if (before == m_lastGpuNs.constEnd() || it.value() <= before.value())
                continue;
            const double share = double(it.value() - before.value()) / 1e9 / seconds;
            gpuShare[appName(gpuOwner.value(it.key()))] += qMin(1.0, share);
        }
        // A fully busy iGPU draws about as much as all CPU cores at full load.
        for (auto it = cpuShare.begin(); it != cpuShare.end(); ++it)
            weights[it.key()] += it.value();
        for (auto it = gpuShare.begin(); it != gpuShare.end(); ++it)
            weights[it.key()] += it.value();
    }
    m_lastTicks = ticks;
    m_lastGpuNs = gpuNs;

    if (seconds > 0.2) {
        const auto watts = attribute(weights, qMax(0.0, chipW));
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
            it->watts *= 1.0 - kSmoothing;
        for (auto it = watts.begin(); it != watts.end(); ++it) {
            Entry &entry = m_entries[it.key()];
            entry.watts += kSmoothing * it.value();
            entry.wattHours += it.value() * seconds / 3600.0;
        }
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
            it->cpu = cpuShare.value(it.key()) * 100.0;
            it->gpu = gpuShare.value(it.key()) * 100.0;
        }
        Entry &rest = m_entries[QStringLiteral("\x01rest")];
        rest.watts = rest.watts * (1.0 - kSmoothing) + kSmoothing * qMax(0.0, restW);
        rest.wattHours += qMax(0.0, restW) * seconds / 3600.0;
        m_sampled = true;
    }

    // Faded-out apps that are gone drop off the list.
    for (auto it = m_entries.begin(); it != m_entries.end();)
        it = it->watts < 0.01 && it->wattHours < 0.01 ? m_entries.erase(it) : std::next(it);

    QList<QPair<QString, Entry>> sorted;
    double total = 0;
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        sorted.append({it.key(), it.value()});
        total += it->watts;
    }
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second.watts > b.second.watts; });

    m_apps.clear();
    for (const auto &[key, entry] : sorted) {
        if (m_apps.size() >= kMaxApps || entry.watts < 0.02)
            break;
        const bool special = key.startsWith('\x01');
        m_apps << QVariantMap{{"name", special ? QString() : key},
                              {"kind", special ? key.mid(1) : QStringLiteral("app")},
                              {"watts", entry.watts},
                              {"share", total > 0 ? 100.0 * entry.watts / total : 0},
                              {"cpu", entry.cpu},
                              {"gpu", entry.gpu},
                              {"wattHours", entry.wattHours}};
    }
    emit changed();
}
