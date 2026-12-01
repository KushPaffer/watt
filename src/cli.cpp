// Commands that need no display, so scripts and agents can read the battery
// and change the charge limit or power profile. Follows Hype's src/cli.cpp.
#include "cli.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

#include "backend.h"
#include "battery.h"

namespace {

const char *kUsage =
    "Usage: watt [open]                 open the window\n"
    "       watt status [--json]        battery, charge limit, power profile\n"
    "       watt limit <protect|full|50-100|MODE> [--json]\n"
    "                                   protect stops at about 80 %, full at 100 %;\n"
    "                                   a number where the laptop allows any limit,\n"
    "                                   a charge_types mode (Fast, Adaptive, ...) where it has them\n"
    "       watt profile <power-saver|balanced|performance> [--json]\n"
    "       watt skill install          install the agent skill for Claude Code\n";

QJsonObject statusObject(const Battery &battery, const PowerProfiles &profiles) {
    return QJsonObject{
        {"present", battery.present()},
        {"percent", battery.percent()},
        {"status", battery.status()},
        {"acOnline", battery.acOnline()},
        {"powerW", qRound(battery.powerW() * 100) / 100.0},
        {"energyNowWh", qRound(battery.energyNowWh() * 100) / 100.0},
        {"energyFullWh", qRound(battery.energyFullWh() * 100) / 100.0},
        {"healthPercent", battery.health() >= 0 ? QJsonValue(qRound(battery.health() * 10) / 10.0) : QJsonValue()},
        {"energyDesignWh", qRound(battery.energyDesignWh() * 100) / 100.0},
        {"cycles", battery.cycles()},
        {"limitMethod", battery.limit()->method()},
        {"limitPercent", battery.limitPercent()},
        {"limitEnd", battery.limit()->method() == "threshold" ? QJsonValue(battery.limit()->end()) : QJsonValue()},
        {"limitStart", battery.limit()->hasStart() ? QJsonValue(battery.limit()->start()) : QJsonValue()},
        {"limitPersistent", battery.limit()->persistent()},
        {"protecting", battery.limit()->protecting()},
        {"chargeMode", battery.limit()->mode()},
        {"chargeModes", QJsonValue::fromVariant(battery.limit()->modes())},
        {"minutesRemaining", battery.minutesRemaining()},
        {"powerProfile", profiles.active()},
    };
}

int fail(const QString &message, bool json) {
    QTextStream err(stderr);
    if (json)
        err << QJsonDocument(QJsonObject{{"error", message}}).toJson(QJsonDocument::Compact) << "\n";
    else
        err << "watt: " << message << "\n";
    return 1;
}

int printStatus(bool json) {
    Battery battery({}, {}, false);
    PowerProfiles profiles;
    QTextStream out(stdout);
    if (!battery.present())
        return fail("no battery found", json);
    if (json) {
        out << QJsonDocument(statusObject(battery, profiles)).toJson(QJsonDocument::Compact) << "\n";
        return 0;
    }
    out << "Battery   " << battery.percent() << " % (" << battery.status() << ")\n"
        << "Power     " << QString::number(battery.powerW(), 'f', 1) << " W\n"
        << "Limit     " << battery.limitPercent() << " %"
        << (battery.limit()->method().isEmpty() ? QString(" (not adjustable on this laptop)")
            : battery.limit()->mode().isEmpty() ? QString(" (%1)").arg(battery.limit()->method())
                                                : QString(" (%1, %2)").arg(battery.limit()->method(), battery.limit()->mode()))
        << "\n"
        << "Health    " << (battery.health() >= 0 ? QString::number(battery.health(), 'f', 1) + " %" : QString("not reported"))
        << ", " << battery.cycles() << " cycles\n"
        << "Profile   " << (profiles.active().isEmpty() ? "-" : profiles.active()) << "\n";
    return 0;
}

int setLimit(const QString &name, bool json) {
    Battery battery({}, {}, false);
    if (!battery.present())
        return fail("no battery found", json);
    ChargeLimit *limit = battery.limit();
    if (limit->method().isEmpty())
        return fail("this laptop doesn't let Linux limit charging (no charge threshold, charge_types, or conservation mode)", json);

    QString error;
    bool isNumber = false;
    const int percent = name.toInt(&isNumber);
    bool ok;
    if (name == "protect" || name == "full")
        ok = limit->protectBlocking(name == "protect", &error);
    else if (name == "fast")
        ok = limit->setModeBlocking("Fast", &error);
    else if (isNumber)
        ok = limit->setEndBlocking(percent, &error);
    else
        ok = limit->setModeBlocking(name, &error);
    if (!ok)
        return fail(error.isEmpty() ? QString("the charge limit was not changed") : error, json);
    return printStatus(json);
}

int setProfile(const QString &name, bool json) {
    PowerProfiles profiles;
    if (!profiles.available().contains(name))
        return fail("unknown profile \"" + name + "\", available: " + profiles.available().join(", "), json);
    QString error;
    if (!profiles.setBlocking(name, &error))
        return fail(error, json);
    return printStatus(json);
}

int installSkill() {
    QFile source(":/skill/SKILL.md");
    if (!source.open(QIODevice::ReadOnly))
        return fail("the bundled skill is missing", false);
    const QString dir = QDir::homePath() + "/.claude/skills/watt";
    QDir().mkpath(dir);
    QSaveFile target(dir + "/SKILL.md");
    if (!target.open(QIODevice::WriteOnly) || target.write(source.readAll()) < 0 || !target.commit())
        return fail("could not write " + target.fileName(), false);
    QTextStream(stdout) << "Installed " << target.fileName() << "\n";
    return 0;
}

} // namespace

bool isGuiCommand(const QStringList &args) {
    return args.isEmpty() || args.first() == "open";
}

int runCli(QStringList args) {
    const bool json = args.removeAll("--json") > 0;
    const QString command = args.value(0);
    if (command == "status" && args.size() == 1)
        return printStatus(json);
    if (command == "limit" && args.size() == 2)
        return setLimit(args[1], json);
    if (command == "profile" && args.size() == 2)
        return setProfile(args[1], json);
    if (command == "skill" && args.value(1) == "install" && args.size() == 2)
        return installSkill();
    if (command == "help" || command == "--help" || command == "-h") {
        QTextStream(stdout) << kUsage;
        return 0;
    }
    QTextStream(stderr) << kUsage;
    return 1;
}
