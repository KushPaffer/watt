#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>

// The NAS behind the network shares in /etc/fstab (NFS or SMB). Shares that
// live on the same storage pool report the same size, so the pool is
// counted once. Sizes are read off the UI thread: an unreachable NAS makes
// statfs wait for the mount timeout, and the window must not freeze.
class NasMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool configured READ configured NOTIFY changed)
    Q_PROPERTY(QString host READ host NOTIFY changed)
    Q_PROPERTY(int shares READ shares NOTIFY changed)
    Q_PROPERTY(bool checked READ checked NOTIFY changed)
    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(double usedTB READ usedTB NOTIFY changed)
    Q_PROPERTY(double totalTB READ totalTB NOTIFY changed)

public:
    struct Share {
        QString host;
        QString target;
    };
    struct Pool {
        bool online = false;
        double usedBytes = 0, totalBytes = 0;
    };

    explicit NasMonitor(const QString &fstab = "/etc/fstab", QObject *parent = nullptr);
    ~NasMonitor() override;

    bool configured() const { return !m_shares.isEmpty(); }
    QString host() const { return m_shares.isEmpty() ? QString() : m_shares.first().host; }
    int shares() const { return m_shares.size(); }
    bool checked() const { return m_checked; }
    bool online() const { return m_pool.online; }
    // Binary terabytes (TiB), the unit df and NAS dashboards show as "TB".
    double usedTB() const { return m_pool.usedBytes / 1099511627776.0; }
    double totalTB() const { return m_pool.totalBytes / 1099511627776.0; }

    Q_INVOKABLE void refresh();

    // The network shares of the first NAS listed in an fstab.
    static QList<Share> parseFstab(const QString &text);
    // Statfs every share and add up the distinct pools; blocks.
    static Pool measure(const QStringList &targets);

signals:
    void changed();

private:
    QList<Share> m_shares;
    Pool m_pool;
    bool m_checked = false;
    QTimer m_timer;
    QFutureWatcher<Pool> m_watcher;
};
