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
    "       watt limit <protect|full|fast> [--json]\n"
    "                                   protect stops at about 80 %, full at 100 %\n"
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
        {"healthPercent", qRound(battery.health() * 10) / 10.0},
        {"cycles", battery.cycles()},
        {"chargeMode", battery.chargeMode()},
        {"chargeModes", QJsonValue::fromVariant(battery.chargeModes())},
        {"limitPercent", battery.limitPercent()},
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
        << "Limit     " << battery.chargeMode() << " (" << battery.limitPercent() << " %)\n"
        << "Health    " << QString::number(battery.health(), 'f', 1) << " %, " << battery.cycles() << " cycles\n"
        << "Profile   " << (profiles.active().isEmpty() ? "-" : profiles.active()) << "\n";
    return 0;
}

int setLimit(const QString &name, bool json) {
    static const QHash<QString, QString> modes{
        {"protect", "Long_Life"}, {"full", "Standard"}, {"fast", "Fast"},
        {"Long_Life", "Long_Life"}, {"Standard", "Standard"}, {"Fast", "Fast"}};
    if (!modes.contains(name))
        return fail("unknown limit \"" + name + "\", use protect, full, or fast", json);
    Battery battery({}, {}, false);
    if (!battery.present())
        return fail("no battery found", json);
    if (battery.chargeModes().isEmpty())
        return fail("this battery has no charge modes (no charge_types in sysfs)", json);
    QString error;
    if (!battery.setChargeModeBlocking(modes.value(name), &error))
        return fail(error, json);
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
