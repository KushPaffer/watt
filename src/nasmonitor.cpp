#include "nasmonitor.h"

#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QtConcurrent>

NasMonitor::NasMonitor(const QString &fstab, QObject *parent) : QObject(parent) {
    QFile file(fstab);
    if (file.open(QIODevice::ReadOnly))
        m_shares = parseFstab(QString::fromUtf8(file.readAll()));

    connect(&m_watcher, &QFutureWatcher<Pool>::finished, this, [this] {
        m_pool = m_watcher.result();
        m_checked = true;
        emit changed();
    });
    // Reading the size every minute also keeps an automounted share mounted
    // while Watt is open; closed, it unmounts after its idle timeout.
    m_timer.setInterval(60000);
    connect(&m_timer, &QTimer::timeout, this, &NasMonitor::refresh);
    if (configured()) {
        m_timer.start();
        refresh();
    }
}

NasMonitor::~NasMonitor() {
    // A statfs against a vanished NAS ends with the mount's own timeout.
    m_watcher.waitForFinished();
}

QList<NasMonitor::Share> NasMonitor::parseFstab(const QString &text) {
    static const QSet<QString> networkTypes{"nfs", "nfs4", "cifs", "smb3"};
    QList<Share> shares;
    for (const QString &raw : text.split('\n')) {
        const QString line = raw.section('#', 0, 0).trimmed();
        const QStringList fields = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (fields.size() < 3 || !networkTypes.contains(fields[2]))
            continue;
        // host:/export for NFS, //host/share for SMB.
        QString host = fields[0].startsWith("//") ? fields[0].mid(2).section('/', 0, 0) : fields[0].section(':', 0, 0);
        if (host.startsWith('[') && host.endsWith(']'))
            host = host.mid(1, host.size() - 2);
        if (host.isEmpty() || (!shares.isEmpty() && shares.first().host != host))
            continue;
        // fstab writes spaces in paths as \040.
        shares.append({host, QString(fields[1]).replace("\\040", " ")});
    }
    return shares;
}

NasMonitor::Pool NasMonitor::measure(const QStringList &targets) {
    Pool pool;
    QSet<QString> seen;
    for (const QString &target : targets) {
        // Opening the path mounts an automounted share first.
        const QStorageInfo storage(target);
        if (!storage.isValid() || !storage.isReady() || storage.bytesTotal() <= 0)
            continue;
        if (storage.rootPath() != target)
            continue; // the share isn't mounted; this is the local disk under it
        pool.online = true;
        const QString key = QString::number(storage.bytesTotal());
        if (seen.contains(key))
            continue;
        seen.insert(key);
        pool.totalBytes += storage.bytesTotal();
        pool.usedBytes += storage.bytesTotal() - storage.bytesFree();
    }
    return pool;
}

void NasMonitor::refresh() {
    if (!configured() || m_watcher.isRunning())
        return;
    QStringList targets;
    for (const auto &share : m_shares)
        targets << share.target;
    m_watcher.setFuture(QtConcurrent::run(&NasMonitor::measure, targets));
}
