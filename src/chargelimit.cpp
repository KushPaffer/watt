#include "chargelimit.h"

#include "battery.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

namespace {

const char *kEnd = "charge_control_end_threshold";
const char *kStart = "charge_control_start_threshold";
const char *kTypes = "charge_types";

// Writes path/value pairs as root, in order, stopping at the first refusal.
const char *kRootWriter = "while [ $# -gt 1 ]; do printf '%s\\n' \"$2\" > \"$1\" || exit 1; shift 2; done";

} // namespace

ChargeLimit::ChargeLimit(const QString &batteryDir, const QStringList &switchFiles, const QString &stateFile,
                         QObject *parent)
    : QObject(parent), m_dir(batteryDir),
      // Tests that give a battery but no state file must not touch the real one.
      m_stateFile(stateFile.isEmpty() && batteryDir.isEmpty() ? defaultStateFile() : stateFile) {
    if (m_dir.isEmpty())
        m_dir = Battery::findBattery();
    for (const auto &file : switchFiles.isEmpty() && batteryDir.isEmpty() ? defaultSwitchFiles() : switchFiles) {
        if (QFileInfo::exists(file)) {
            m_switchFile = file;
            break;
        }
    }

    connect(&m_writer, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (status != QProcess::NormalExit || code != 0) {
            // pkexec exits 126 when the prompt is dismissed, 127 when not authorized.
            m_error = code == 126 || code == 127 ? tr("Cancelled – the charge limit was not changed.")
                                                 : tr("Your laptop refused this charge limit.");
            refresh();
            return;
        }
        QString error;
        if (verify(m_pending, &error))
            saveState();
        m_error = error;
        refresh();
    });
    connect(&m_writer, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_error = tr("pkexec is missing, so the charge limit can't be changed.");
            emit changed();
        }
    });
    refresh();
}

QStringList ChargeLimit::defaultSwitchFiles() {
    if (qEnvironmentVariableIsSet("WATT_POWER_SUPPLY"))
        return {qEnvironmentVariable("WATT_POWER_SUPPLY") + "/conservation_mode"};
    QStringList files;
    const QString ideapad = "/sys/bus/platform/drivers/ideapad_acpi";
    for (const auto &device : QDir(ideapad).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        files << ideapad + "/" + device + "/conservation_mode";
    files << "/sys/devices/platform/samsung/battery_life_extender";
    return files;
}

QString ChargeLimit::read(const QString &path) const {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

QPair<QStringList, QString> ChargeLimit::parseChargeTypes(const QString &text) {
    QStringList modes;
    QString current;
    for (QString word : text.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
        if (word.startsWith('[') && word.endsWith(']')) {
            word = word.mid(1, word.size() - 2);
            current = word;
        }
        modes << word;
    }
    return {modes, current};
}

void ChargeLimit::refresh() {
    m_modes.clear();
    m_mode.clear();
    if (!m_dir.isEmpty()) {
        const auto types = parseChargeTypes(read(m_dir + "/" + kTypes));
        m_modes = types.first;
        m_mode = types.second;
    }
    bool ok = false;
    const int end = m_dir.isEmpty() ? -1 : read(m_dir + "/" + kEnd).toInt(&ok);
    if (ok) {
        m_method = "threshold";
        m_end = qBound(0, end, 100);
        m_hasStart = QFileInfo::exists(m_dir + "/" + kStart);
        m_start = m_hasStart ? read(m_dir + "/" + kStart).toInt() : 0;
    } else if (!m_modes.isEmpty()) {
        m_method = "modes";
    } else if (!m_switchFile.isEmpty()) {
        m_method = "switch";
        m_switchOn = read(m_switchFile) == "1";
    } else {
        m_method.clear();
    }
    emit changed();
}

int ChargeLimit::limitPercent() const {
    if (m_method == "threshold")
        return thresholdActive() ? m_end : limitForMode(m_mode);
    if (m_method == "modes")
        return limitForMode(m_mode);
    if (m_method == "switch")
        return m_switchOn ? kProtectPercent : 100;
    return 100;
}

bool ChargeLimit::persistent() const {
    if (m_stateFile.isEmpty())
        return false;
    const QFileInfo dir(QFileInfo(m_stateFile).path());
    return dir.isDir() && dir.isWritable();
}

QStringList ChargeLimit::batteriesWith(const QString &attribute) const {
    // ThinkPads with a second battery take the limit on each of them.
    QStringList dirs;
    if (m_dir.isEmpty())
        return dirs;
    if (QFileInfo::exists(m_dir + "/" + attribute))
        dirs << m_dir;
    const QString root = QFileInfo(m_dir).path();
    for (const auto &name : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = root + "/" + name;
        if (dir != m_dir && read(dir + "/type") == "Battery" && read(dir + "/scope") != "Device"
            && QFileInfo::exists(dir + "/" + attribute))
            dirs << dir;
    }
    return dirs;
}

ChargeLimit::Writes ChargeLimit::endWrites(int percent) const {
    Writes writes;
    const int start = startFor(percent);
    for (const auto &dir : batteriesWith(kEnd)) {
        const bool hasStart = QFileInfo::exists(dir + "/" + kStart);
        const QPair<QString, QString> endWrite{dir + "/" + kEnd, QString::number(percent)};
        if (!hasStart) {
            writes << endWrite;
            continue;
        }
        // Firmware insists on start < end at every moment, so the lower
        // start goes first when it drops, the higher end first when it rises.
        const QPair<QString, QString> startWrite{dir + "/" + kStart, QString::number(start)};
        if (start < read(dir + "/" + kStart).toInt())
            writes << startWrite << endWrite;
        else
            writes << endWrite << startWrite;
    }
    // Dell applies the thresholds only in its Custom mode.
    if (m_modes.contains("Custom") && m_mode != "Custom")
        writes << modeWrites("Custom");
    return writes;
}

ChargeLimit::Writes ChargeLimit::modeWrites(const QString &mode) const {
    Writes writes;
    for (const auto &dir : batteriesWith(kTypes))
        writes << QPair<QString, QString>{dir + "/" + kTypes, mode};
    return writes;
}

ChargeLimit::Writes ChargeLimit::switchWrites(bool on) const {
    return {{m_switchFile, on ? "1" : "0"}};
}

bool ChargeLimit::writeDirect(const Writes &writes, QString *error) const {
    error->clear();
    for (const auto &write : writes) {
        QFile file(write.first);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Unbuffered)) {
            if (file.error() != QFileDevice::PermissionsError && file.error() != QFileDevice::OpenError)
                *error = file.errorString();
            return false;
        }
        // The kernel rejects a value it doesn't support with EINVAL here.
        if (file.write(write.second.toUtf8() + "\n") < 0) {
            *error = tr("Your laptop refused %1.").arg(write.second);
            return false;
        }
    }
    return true;
}

bool ChargeLimit::verify(const Writes &writes, QString *error) {
    error->clear();
    for (const auto &write : writes) {
        QString now = read(write.first);
        // The kernel marks the active mode in brackets.
        if (write.first.endsWith(kTypes) && now.contains('['))
            now = parseChargeTypes(now).second;
        if (now != write.second) {
            *error = tr("Your laptop kept %1 instead of %2: its firmware only takes certain values.")
                         .arg(now, write.second);
            return false;
        }
    }
    return true;
}

bool ChargeLimit::apply(const Writes &writes, bool blocking, QString *error) {
    if (busy())
        return false;
    m_error.clear();
    if (writes.isEmpty()) {
        m_error = tr("This laptop doesn't let Linux limit charging.");
        if (error)
            *error = m_error;
        emit changed();
        return false;
    }

    QString directError;
    if (writeDirect(writes, &directError)) {
        const bool ok = verify(writes, &m_error);
        if (ok)
            saveState();
        if (error)
            *error = m_error;
        refresh();
        return ok;
    }
    if (!directError.isEmpty()) {
        m_error = directError;
        if (error)
            *error = m_error;
        refresh();
        return false;
    }

    // Not writable for this user (Watt's udev rule isn't installed): polkit
    // asks for the password instead.
    QStringList args{"sh", "-c", kRootWriter, "sh"};
    for (const auto &write : writes)
        args << write.first << write.second;

    if (!blocking) {
        m_pending = writes;
        m_writer.start("pkexec", args);
        emit changed();
        return true;
    }
    QProcess process;
    process.start("pkexec", args);
    if (!process.waitForFinished(120000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        m_error = process.exitCode() == 126 || process.exitCode() == 127
                      ? tr("Cancelled – the charge limit was not changed.")
                      : tr("Your laptop refused this charge limit.");
    } else if (verify(writes, &m_error)) {
        saveState();
    }
    if (error)
        *error = m_error;
    refresh();
    return m_error.isEmpty();
}

QString ChargeLimit::formatState(const QList<QPair<QString, QString>> &values) {
    QString text = "# Written by Watt; applied again at boot by /usr/lib/watt/watt-restore.\n";
    for (const auto &value : values)
        text += value.first + "=" + value.second + "\n";
    return text;
}

QList<QPair<QString, QString>> ChargeLimit::parseState(const QString &text) {
    QList<QPair<QString, QString>> values;
    for (const auto &line : text.split('\n')) {
        const int eq = line.indexOf('=');
        if (line.startsWith('#') || eq <= 0)
            continue;
        values << QPair<QString, QString>{line.left(eq).trimmed(), line.mid(eq + 1).trimmed()};
    }
    return values;
}

void ChargeLimit::saveState() {
    if (!persistent())
        return;
    refresh();
    QList<QPair<QString, QString>> values;
    if (m_method == "threshold") {
        if (m_hasStart)
            values << QPair<QString, QString>{"start", QString::number(m_start)};
        values << QPair<QString, QString>{"end", QString::number(m_end)};
    } else if (m_method == "switch") {
        values << QPair<QString, QString>{"switch", m_switchOn ? "1" : "0"};
    }
    if (!m_mode.isEmpty())
        values << QPair<QString, QString>{"mode", m_mode};
    QSaveFile file(m_stateFile);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(formatState(values).toUtf8());
        file.commit();
    }
}

void ChargeLimit::setEnd(int percent) {
    if (m_method != "threshold" || (percent == m_end && thresholdActive()))
        return;
    apply(endWrites(qBound(kMinEnd, percent, 100)), false, nullptr);
}

void ChargeLimit::setMode(const QString &mode) {
    if (!m_modes.contains(mode) || mode == m_mode)
        return;
    apply(modeWrites(mode), false, nullptr);
}

void ChargeLimit::setSwitch(bool on) {
    if (m_method != "switch" || on == m_switchOn)
        return;
    apply(switchWrites(on), false, nullptr);
}

void ChargeLimit::protect(bool on) {
    apply(protectWrites(on), false, nullptr);
}

bool ChargeLimit::setEndBlocking(int percent, QString *error) {
    if (m_method != "threshold") {
        *error = tr("This laptop has no free charge limit, only fixed modes.");
        return false;
    }
    if (percent < kMinEnd || percent > 100) {
        *error = tr("The limit must be between %1 and %2 %.").arg(kMinEnd).arg(100);
        return false;
    }
    return apply(endWrites(percent), true, error);
}

bool ChargeLimit::setModeBlocking(const QString &mode, QString *error) {
    if (!m_modes.contains(mode)) {
        *error = tr("This battery has no charge mode “%1”.").arg(mode);
        return false;
    }
    return apply(modeWrites(mode), true, error);
}

bool ChargeLimit::setSwitchBlocking(bool on, QString *error) {
    if (m_method != "switch") {
        *error = tr("This laptop has no conservation mode switch.");
        return false;
    }
    return apply(switchWrites(on), true, error);
}

ChargeLimit::Writes ChargeLimit::protectWrites(bool on) const {
    if (m_method == "threshold") {
        // Dell: a full charge is its Standard mode rather than Custom at 100 %.
        if (!on && m_modes.contains("Custom") && m_modes.contains("Standard"))
            return modeWrites("Standard");
        return endWrites(on ? kProtectPercent : 100);
    }
    if (m_method == "modes") {
        const QString target = on ? (m_modes.contains("Long_Life") ? "Long_Life" : "Adaptive") : "Standard";
        return m_modes.contains(target) ? modeWrites(target) : Writes{};
    }
    if (m_method == "switch")
        return switchWrites(on);
    return {};
}

bool ChargeLimit::protectBlocking(bool on, QString *error) {
    return apply(protectWrites(on), true, error);
}
